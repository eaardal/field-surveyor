#include "Survey/FSSurveySubsystem.h"

#include "Domain/TilePrice.h"

#include "Survey/FSModConfiguration.h"
#include "Infrastructure/FSFieldArchitectLink.h"

#include "FieldSurveyor.h"
#include "Infrastructure/FSText.h"
#include "Infrastructure/FSWorldReader.h"
#include "Subsystem/SubsystemActorManager.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#include <algorithm>

using namespace FieldSurveyor;

namespace
{
	constexpr float HousekeepingSeconds = 5.f;
}

AFSSurveySubsystem::AFSSurveySubsystem()
{
	// Spawned on the server and replicated to every client, wherever the player is.
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(5.f);
}

AFSSurveySubsystem* AFSSurveySubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	USubsystemActorManager* Manager = World ? World->GetSubsystem<USubsystemActorManager>() : nullptr;
	if (AFSSurveySubsystem* Registered = Manager ? Manager->GetSubsystemActor<AFSSurveySubsystem>() : nullptr)
	{
		return Registered;
	}
	// One spawned without SML (in a spec's world), or replicated to a client before SML knew it.
	if (World)
	{
		for (TActorIterator<AFSSurveySubsystem> It(const_cast<UWorld*>(World)); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void AFSSurveySubsystem::Init()
{
	Super::Init();
	// Records loaded from the save are already set when SML adopts the loaded actor.
	LoadPins();
	if (HasAuthority() && GetWorld())
	{
		ReadSettings();
		GetWorld()->GetTimerManager().SetTimer(Timer, this, &AFSSurveySubsystem::Tick5s, HousekeepingSeconds, true);
	}
}

void AFSSurveySubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(Timer);
	}
	Super::EndPlay(Reason);
}

void AFSSurveySubsystem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFSSurveySubsystem, mChartedTiles);
	DOREPLIFETIME(AFSSurveySubsystem, mPins);
	DOREPLIFETIME(AFSSurveySubsystem, mPinRevision);
	DOREPLIFETIME(AFSSurveySubsystem, mSweeps);
	DOREPLIFETIME(AFSSurveySubsystem, mClaimedBits);
	DOREPLIFETIME(AFSSurveySubsystem, mClaimedNodeCount);
	DOREPLIFETIME(AFSSurveySubsystem, mTilePrice);
}

void AFSSurveySubsystem::PostLoadGame_Implementation(int32 SaveVersion, int32 GameVersion)
{
	LoadPins();
	Changed();
}

Domain::ChartedTiles AFSSurveySubsystem::Charted() const
{
	return Domain::ChartedTiles::FromMask(static_cast<uint64>(mChartedTiles));
}

const std::vector<Domain::Node>& AFSSurveySubsystem::Nodes()
{
	if (!bNodesRead)
	{
		RefreshNodes();
	}
	return NodeCache;
}

void AFSSurveySubsystem::RefreshNodes()
{
	NodeCache = FFSWorldReader::Nodes(GetWorld());
	bNodesRead = true;
	if (!HasAuthority())
	{
		ApplyClaimed();
	}
}

Domain::SurveyGrid AFSSurveySubsystem::Grid()
{
	const std::optional<Domain::SurveyGrid> Grid = Domain::SurveyGrid::Over(FFSWorldReader::MapBounds(GetWorld()));
	return Grid ? *Grid : *Domain::SurveyGrid::Over(FFSWorldReader::DefaultMapBounds);
}

std::optional<Domain::WorldPoint> AFSSurveySubsystem::Uplink() const
{
	return FFSWorldReader::Uplink(GetWorld());
}

Domain::ResourceSet AFSSurveySubsystem::Scannable()
{
	if (ScannableOverride)
	{
		return *ScannableOverride;
	}
	return FFSWorldReader::Scannable(GetWorld(), Nodes());
}

std::vector<Domain::Sweep> AFSSurveySubsystem::Sweeps() const
{
	std::vector<Domain::Sweep> Sweeps;
	Sweeps.reserve(mSweeps.Num());
	for (const FFSSweepRecord& Record : mSweeps)
	{
		Domain::Sweep& Sweep = Sweeps.emplace_back();
		for (const FString& Resource : Record.Resources)
		{
			Sweep.Resources.insert(Domain::ResourceId{FSText::ToStd(Resource)});
		}
		Sweep.Origin = {Record.Origin.X, Record.Origin.Y};
		Sweep.StartSeconds = Record.StartSeconds;
	}
	return Sweeps;
}

double AFSSurveySubsystem::NowSeconds() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* State = World->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

int32 AFSSurveySubsystem::TilePrice() const
{
	return Domain::NextTilePrice(Charted(), mTilePrice);
}

void AFSSurveySubsystem::ReadSettings()
{
	const int32 Price = UFSModConfiguration::TilePrice(this);
	if (Price != mTilePrice)
	{
		FlushNetDormancy();
		mTilePrice = Price;
		Changed();
	}
}

Application::ChartResult AFSSurveySubsystem::ChartTile(Domain::Tile Tile, Application::Purse& Credit)
{
	Domain::ChartedTiles Tiles = Charted();
	const Application::ChartResult Result = Application::ChartTile(Tiles, Tile, Credit, TilePrice());
	if (Result == Application::ChartResult::Charted)
	{
		mChartedTiles = static_cast<int64>(Tiles.Mask());
		UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor: tile %d charted (%d of %d)"), Tile.Index(), Tiles.Count(),
		       Domain::TileCount);
		Changed();
	}
	return Result;
}

Application::SweepOutcome AFSSurveySubsystem::StartSweep(const Domain::ResourceSet& Chosen,
                                                         const Application::SweepConditions& Conditions,
                                                         Application::Purse& Credit)
{
	Application::SweepOutcome Outcome = Application::StartSweep(Chosen, Scannable(), Conditions, Credit, NowSeconds());
	if (Outcome.Started)
	{
		const double Now = NowSeconds();
		mSweeps.RemoveAll([Now](const FFSSweepRecord& Record)
		{
			return Record.StartSeconds + Domain::Sweep::ArmTurnSeconds + Domain::Sweep::BlipSeconds <= Now;
		});
		FFSSweepRecord& Record = mSweeps.AddDefaulted_GetRef();
		for (const Domain::ResourceId& Resource : Outcome.Started->Resources)
		{
			Record.Resources.Add(FSText::From(Resource.Value()));
		}
		Record.Origin = FVector2D(Outcome.Started->Origin.X, Outcome.Started->Origin.Y);
		Record.StartSeconds = Outcome.Started->StartSeconds;
		Changed();
	}
	return Outcome;
}

Domain::PinResult AFSSurveySubsystem::PinNode(const Domain::NodeId& Node, const Domain::PinTarget& Target)
{
	const Domain::PinResult Result = PinBoard.PinNode(Node, Target);
	if (Result == Domain::PinResult::Pinned || Result == Domain::PinResult::Moved)
	{
		WritePins();
	}
	return Result;
}

bool AFSSurveySubsystem::Unpin(const Domain::NodeId& Node)
{
	const bool bUnpinned = PinBoard.Unpin(Node);
	if (bUnpinned)
	{
		WritePins();
	}
	return bUnpinned;
}

Application::PinToSourceResult AFSSurveySubsystem::PinToSource(const Domain::NodeId& Node, const Domain::FlowsheetId& Flowsheet,
                                                               const Domain::SourceNodeId& Source)
{
	const FFSFieldArchitectLink::FDescribed Described = FFSFieldArchitectLink::Describe(GetWorld(), Flowsheet);
	const Domain::Node* Found = nullptr;
	for (const Domain::Node& Candidate : Nodes())
	{
		if (Candidate.Id == Node)
		{
			Found = &Candidate;
			break;
		}
	}
	if (!Found || !Described.Description)
	{
		return Application::PinToSourceResult::NoSuchSource;
	}
	const Application::PinToSourceResult Result = Application::PinToSource(PinBoard, *Found, *Described.Description, Source);
	if (Result == Application::PinToSourceResult::Pinned || Result == Application::PinToSourceResult::Moved)
	{
		WritePins();
	}
	return Result;
}

bool AFSSurveySubsystem::ReconcileWithFieldArchitect()
{
	if (!FFSFieldArchitectLink::FindSubsystem(GetWorld()))
	{
		return false;
	}
	std::set<Domain::FlowsheetId> Flowsheets;
	for (const Domain::Pin& Pin : PinBoard.All())
	{
		Flowsheets.insert(Pin.Target.Flowsheet);
	}
	bool bDropped = false;
	for (const Domain::FlowsheetId& Flowsheet : Flowsheets)
	{
		const FFSFieldArchitectLink::FDescribed Described = FFSFieldArchitectLink::Describe(GetWorld(), Flowsheet);
		if (Application::ReconcilePins(PinBoard, Flowsheet, Described.Status,
		                               Described.Description ? &*Described.Description : nullptr))
		{
			UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor: dropped pins of Flowsheet %s, gone from Field Architect"),
			       *FSText::From(Flowsheet.Value()));
			bDropped = true;
		}
	}
	if (bDropped)
	{
		WritePins();
	}
	return bDropped;
}

FString AFSSurveySubsystem::PinsForFlowsheet(const FString& Request)
{
	const std::optional<Domain::FlowsheetId> Flowsheet = FFSFieldArchitectLink::ParseFlowsheetRequest(Request);
	if (!Flowsheet)
	{
		return FFSFieldArchitectLink::ErrorResponse(TEXT("expected {\"version\":1,\"flowsheet\":\"<id>\"}"));
	}
	return FFSFieldArchitectLink::PinsResponse(*Flowsheet, PinBoard, Nodes(), mPinRevision);
}

int32 AFSSurveySubsystem::DropFlowsheet(const Domain::FlowsheetId& Flowsheet)
{
	const int32 Dropped = PinBoard.DropFlowsheet(Flowsheet);
	if (Dropped > 0)
	{
		WritePins();
	}
	return Dropped;
}

int32 AFSSurveySubsystem::KeepSourceNodes(const Domain::FlowsheetId& Flowsheet, const std::set<Domain::SourceNodeId>& Existing)
{
	const int32 Dropped = PinBoard.KeepSourceNodes(Flowsheet, Existing);
	if (Dropped > 0)
	{
		WritePins();
	}
	return Dropped;
}

void AFSSurveySubsystem::WritePins()
{
	mPins.Reset();
	for (const Domain::Pin& Pin : PinBoard.All())
	{
		mPins.Add(FFSPinRecord{FSText::From(Pin.Node.Value()), FSText::From(Pin.Target.Flowsheet.Value()),
		                       FSText::From(Pin.Target.Source.Value())});
	}
	// Counts on from the last revision, across loads too.
	++mPinRevision;
	Changed();
}

void AFSSurveySubsystem::LoadPins()
{
	std::vector<Domain::Pin> Pins;
	Pins.reserve(mPins.Num());
	for (const FFSPinRecord& Record : mPins)
	{
		Pins.push_back(Domain::Pin{Domain::NodeId{FSText::ToStd(Record.Node)},
		                           Domain::PinTarget{Domain::FlowsheetId{FSText::ToStd(Record.Flowsheet)},
		                                             Domain::SourceNodeId{FSText::ToStd(Record.SourceNode)}}});
	}
	PinBoard = Domain::PinBoard::FromPins(Pins);
}

void AFSSurveySubsystem::Changed()
{
	if (HasAuthority())
	{
		FlushNetDormancy();
		ForceNetUpdate();
	}
	OnChanged.Broadcast();
}

void AFSSurveySubsystem::OnRep_Charted()
{
	OnChanged.Broadcast();
}

void AFSSurveySubsystem::OnRep_Pins()
{
	LoadPins();
	OnChanged.Broadcast();
}

void AFSSurveySubsystem::OnRep_Sweeps()
{
	OnChanged.Broadcast();
}

void AFSSurveySubsystem::OnRep_Claimed()
{
	ApplyClaimed();
}

void AFSSurveySubsystem::Tick5s()
{
	// Settings changed in the Mods menu take effect within a few seconds.
	ReadSettings();
	(void)ReconcileWithFieldArchitect();
	const double Now = NowSeconds();
	const int32 Removed = mSweeps.RemoveAll([Now](const FFSSweepRecord& Record)
	{
		return Record.StartSeconds + Domain::Sweep::ArmTurnSeconds + Domain::Sweep::BlipSeconds <= Now;
	});
	if (Removed > 0)
	{
		Changed();
	}
	PublishClaimed();
}

void AFSSurveySubsystem::PublishClaimed()
{
	RefreshNodes();
	TArray<uint8> Bits;
	Bits.SetNumZeroed((static_cast<int32>(NodeCache.size()) + 7) / 8);
	for (int32 Index = 0; Index < static_cast<int32>(NodeCache.size()); ++Index)
	{
		if (NodeCache[Index].Claimed)
		{
			Bits[Index / 8] |= static_cast<uint8>(1u << (Index % 8));
		}
	}
	if (Bits != mClaimedBits || mClaimedNodeCount != static_cast<int32>(NodeCache.size()))
	{
		mClaimedBits = MoveTemp(Bits);
		mClaimedNodeCount = static_cast<int32>(NodeCache.size());
		Changed();
	}
}

void AFSSurveySubsystem::ApplyClaimed()
{
	if (!bNodesRead || mClaimedNodeCount != static_cast<int32>(NodeCache.size()) ||
	    mClaimedBits.Num() * 8 < mClaimedNodeCount)
	{
		return;
	}
	for (int32 Index = 0; Index < mClaimedNodeCount; ++Index)
	{
		NodeCache[Index].Claimed = (mClaimedBits[Index / 8] & (1u << (Index % 8))) != 0;
	}
	OnChanged.Broadcast();
}

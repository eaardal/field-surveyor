#include "Survey/FSSurveySubsystem.h"

#include "Domain/Sighting.h"
#include "Domain/TilePrice.h"

#include "Survey/FSModConfiguration.h"

#include "FGSchematicManager.h"
#include "FieldSurveyor.h"
#include "GameObjects/FSResearch.h"
#include "Infrastructure/FSText.h"
#include "Infrastructure/FSWorldReader.h"
#include "Subsystem/SubsystemActorManager.h"
#include "Survey/FSSurveyRemote.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#include <algorithm>

using namespace FieldSurveyor;

namespace
{
	constexpr float HousekeepingSeconds = 5.f;
	// How often it looks for nodes players see: often enough for a player in a vehicle.
	constexpr float SightSeconds = 1.f;
	constexpr double ResearchReadSeconds = 0.5;

	TArray<uint8> BitsOf(const std::vector<Domain::Node>& Nodes, bool (*Flag)(const Domain::Node&))
	{
		TArray<uint8> Bits;
		Bits.SetNumZeroed((static_cast<int32>(Nodes.size()) + 7) / 8);
		for (int32 Index = 0; Index < static_cast<int32>(Nodes.size()); ++Index)
		{
			if (Flag(Nodes[Index]))
			{
				Bits[Index / 8] |= static_cast<uint8>(1u << (Index % 8));
			}
		}
		return Bits;
	}

	bool BitOf(const TArray<uint8>& Bits, int32 Index)
	{
		return Index / 8 < Bits.Num() && (Bits[Index / 8] & (1u << (Index % 8))) != 0;
	}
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
	if (HasAuthority())
	{
		LoadSeen();
	}
	if (HasAuthority() && GetWorld())
	{
		ReadSettings();
		GetWorld()->GetTimerManager().SetTimer(Timer, this, &AFSSurveySubsystem::Tick5s, HousekeepingSeconds, true);
	}
	// On the server, for every player; on a client, for its own scanner's pings.
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(SightTimer, this, &AFSSurveySubsystem::LookAround, SightSeconds, true);
	}
}

void AFSSurveySubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(Timer);
		GetWorld()->GetTimerManager().ClearTimer(SightTimer);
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
	DOREPLIFETIME(AFSSurveySubsystem, mSeenBits);
	DOREPLIFETIME(AFSSurveySubsystem, mNodeCount);
	DOREPLIFETIME(AFSSurveySubsystem, mTakenBits);
	DOREPLIFETIME(AFSSurveySubsystem, mFindCount);
	DOREPLIFETIME(AFSSurveySubsystem, mExtractors);
	DOREPLIFETIME(AFSSurveySubsystem, mTilePrice);
}

void AFSSurveySubsystem::PostLoadGame_Implementation(int32 SaveVersion, int32 GameVersion)
{
	LoadPins();
	LoadSeen();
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
	bReadingsStale = true;
	if (HasAuthority())
	{
		for (Domain::Node& Node : NodeCache)
		{
			Node.Seen = SeenLookup.Contains(FSText::From(Node.Id.Value()));
		}
	}
	else
	{
		ApplyNodeStates();
	}
}

const std::vector<Domain::Node>& AFSSurveySubsystem::Finds()
{
	ReadFinds();
	return FindCache;
}

void AFSSurveySubsystem::ReadFinds()
{
	if (bFindsRead)
	{
		return;
	}
	// The game fills its lists in the map's BeginPlay, and a screen (the tablet's, in hand as the
	// save loads) may ask during it: read again until they are filled. They are cooked with the
	// map, so after that only what is taken changes.
	const int32 Listed = FindsOverride ? 0 : FFSWorldReader::ScannableCount(GetWorld());
	bFindsRead = FindsOverride.has_value() || Listed > 0;
	FindSources = FindsOverride ? *FindsOverride : FFSWorldReader::Finds(GetWorld());
	FindCache.clear();
	FindCache.reserve(FindSources.size());
	for (const FFSFind& Find : FindSources)
	{
		FindCache.push_back(Find.Node);
	}
	if (!HasAuthority())
	{
		ApplyFindStates();
	}
	if (Listed > 0)
	{
		auto Of = [this](Domain::NodeKind Kind)
		{
			return static_cast<int32>(std::ranges::count(FindCache, Kind, &Domain::Node::Kind));
		};
		const auto Taken = std::ranges::count(FindCache, true, &Domain::Node::Claimed);
		UE_LOG(LogFieldSurveyor, Log,
		       TEXT("Field Surveyor: %d finds of the game's %d pickups and drop pods: %d Power Slugs, %d Somersloops, "
		            "%d Mercer Spheres, %d crash sites; %d taken"),
		       static_cast<int32>(FindCache.size()), Listed, Of(Domain::NodeKind::PowerSlug), Of(Domain::NodeKind::Somersloop),
		       Of(Domain::NodeKind::MercerSphere), Of(Domain::NodeKind::CrashSite), static_cast<int32>(Taken));
		if (FindSources.empty())
		{
			UE_LOG(LogFieldSurveyor, Warning, TEXT("Field Surveyor: no pickup is a find; the pickups' classes: %s"),
			       *FFSWorldReader::PickupClassesText(GetWorld(), 12));
		}
	}
}

void AFSSurveySubsystem::UseFinds(std::optional<std::vector<FFSFind>> Finds)
{
	FindsOverride = std::move(Finds);
	bFindsRead = false;
	ReadFinds();
}

void AFSSurveySubsystem::RefreshFinds()
{
	ReadFinds();
	bool bChanged = false;
	// A spec's finds say themselves whether they are taken.
	const std::vector<bool> Gone = FindsOverride ? std::vector<bool>() : FFSWorldReader::Taken(GetWorld(), FindSources);
	for (size_t Index = 0; Index < FindSources.size(); ++Index)
	{
		const bool bTaken = FindsOverride ? FindSources[Index].Node.Claimed : Gone[Index];
		bChanged = bChanged || FindCache[Index].Claimed != bTaken;
		FindCache[Index].Claimed = bTaken;
	}
	TArray<uint8> Taken = BitsOf(FindCache, [](const Domain::Node& Find) { return Find.Claimed; });
	if (Taken != mTakenBits || mFindCount != static_cast<int32>(FindCache.size()))
	{
		mTakenBits = MoveTemp(Taken);
		mFindCount = static_cast<int32>(FindCache.size());
		bChanged = true;
	}
	if (bChanged)
	{
		Changed();
	}
}

void AFSSurveySubsystem::ApplyFindStates()
{
	if (!bFindsRead || mFindCount != static_cast<int32>(FindCache.size()) || mTakenBits.Num() * 8 < mFindCount)
	{
		return;
	}
	for (int32 Index = 0; Index < mFindCount; ++Index)
	{
		FindCache[Index].Claimed = BitOf(mTakenBits, Index);
	}
	OnChanged.Broadcast();
}

void AFSSurveySubsystem::OnRep_FindStates()
{
	ApplyFindStates();
}

void AFSSurveySubsystem::RefreshExtractors()
{
	TArray<FFSExtractorRecord> Records;
	if (Research().Has(Domain::Research::ExtractorTelemetry))
	{
		(void)Nodes();
		const std::vector<FFSExtractorRead> Built = ExtractorsOverride ? *ExtractorsOverride : FFSWorldReader::ExtractorsBuilt(GetWorld());
		// Both in node id order: walk them together.
		size_t NodeIndex = 0;
		for (const FFSExtractorRead& Each : Built)
		{
			while (NodeIndex < NodeCache.size() && NodeCache[NodeIndex].Id < Each.Node)
			{
				++NodeIndex;
			}
			if (NodeIndex == NodeCache.size() || NodeCache[NodeIndex].Id != Each.Node)
			{
				continue;
			}
			const Domain::ExtractorReading& Reading = Each.Reading;
			FFSExtractorRecord Record;
			Record.Node = static_cast<int32>(NodeIndex);
			Record.Building = const_cast<UClass*>(Each.Building);
			Record.Clock = static_cast<float>(Reading.Clock);
			Record.PowerShards = static_cast<uint8>(FMath::Clamp(Reading.PowerShards, 0, 255));
			Record.Somersloops = static_cast<uint8>(FMath::Clamp(Reading.Somersloops, 0, 255));
			Record.bTakesSomersloops = Reading.TakesSomersloops;
			Record.ProductionBoost = static_cast<float>(Reading.ProductionBoost);
			Record.SatelliteExtractors = static_cast<uint8>(FMath::Clamp(Reading.SatelliteExtractors, 0, 255));
			Records.Add(Record);
		}
	}
	if (Records != mExtractors)
	{
		mExtractors = MoveTemp(Records);
		bReadingsStale = true;
		Changed();
	}
}

const std::map<Domain::NodeId, Domain::ExtractorReading>& AFSSurveySubsystem::ExtractorReadings()
{
	(void)Nodes();
	if (!bReadingsStale)
	{
		return ReadingCache;
	}
	bReadingsStale = false;
	ReadingCache.clear();
	// A client whose node list is not the server's cannot tell which node a record is of.
	if (!HasAuthority() && mNodeCount != static_cast<int32>(NodeCache.size()))
	{
		bReadingsStale = true;
		return ReadingCache;
	}
	for (const FFSExtractorRecord& Record : mExtractors)
	{
		if (Record.Node < 0 || Record.Node >= static_cast<int32>(NodeCache.size()))
		{
			continue;
		}
		ReadingCache.emplace(NodeCache[Record.Node].Id, Domain::ExtractorReading{
			.Building = FFSWorldReader::BuildingName(Record.Building),
			.Clock = Record.Clock,
			.PowerShards = Record.PowerShards,
			.Somersloops = Record.Somersloops,
			.TakesSomersloops = Record.bTakesSomersloops,
			.ProductionBoost = Record.ProductionBoost,
			.SatelliteExtractors = Record.SatelliteExtractors,
		});
	}
	return ReadingCache;
}

void AFSSurveySubsystem::OnRep_Extractors()
{
	bReadingsStale = true;
	OnChanged.Broadcast();
}

void AFSSurveySubsystem::LoadSeen()
{
	SeenLookup = TSet<FString>(mSeenNodes);
	for (Domain::Node& Node : NodeCache)
	{
		Node.Seen = SeenLookup.Contains(FSText::From(Node.Id.Value()));
	}
}

bool AFSSurveySubsystem::HasSeen(const Domain::NodeId& Node) const
{
	return SeenLookup.Contains(FSText::From(Node.Value()));
}

bool AFSSurveySubsystem::MarkSeen(size_t Index)
{
	Domain::Node& Node = NodeCache[Index];
	if (Node.Seen)
	{
		return false;
	}
	Node.Seen = true;
	const FString Path = FSText::From(Node.Id.Value());
	SeenLookup.Add(Path);
	mSeenNodes.Add(Path);
	return true;
}

bool AFSSurveySubsystem::SeeNear(Domain::WorldPoint Player)
{
	(void)Nodes();
	bool bNew = false;
	for (size_t Index = 0; Index < NodeCache.size(); ++Index)
	{
		if (!NodeCache[Index].Seen && Domain::IsInSight(NodeCache[Index], Player))
		{
			bNew = MarkSeen(Index) || bNew;
		}
	}
	if (bNew)
	{
		PublishNodeStates();
	}
	return bNew;
}

bool AFSSurveySubsystem::SeeNodes(const std::vector<Domain::NodeId>& Seen)
{
	(void)Nodes();
	bool bNew = false;
	for (const Domain::NodeId& Id : Seen)
	{
		// The nodes are in id order.
		const auto Found = std::ranges::lower_bound(NodeCache, Id, {}, &Domain::Node::Id);
		if (Found != NodeCache.end() && Found->Id == Id)
		{
			bNew = MarkSeen(static_cast<size_t>(Found - NodeCache.begin())) || bNew;
		}
	}
	if (bNew)
	{
		PublishNodeStates();
	}
	return bNew;
}

void AFSSurveySubsystem::LookAround()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const std::vector<Domain::NodeId> OnGameMap = FFSWorldReader::ShownOnGameMap(World);
	if (!HasAuthority())
	{
		// This player's scanner pings show only here: ask the server to keep them.
		TArray<FString> Ask;
		for (const Domain::NodeId& Id : OnGameMap)
		{
			const FString Path = FSText::From(Id.Value());
			const auto Found = std::ranges::lower_bound(Nodes(), Id, {}, &Domain::Node::Id);
			const bool bSeen = Found != NodeCache.end() && Found->Id == Id && Found->Seen;
			if (!bSeen && !AskedToSee.Contains(Path))
			{
				AskedToSee.Add(Path);
				Ask.Add(Path);
			}
		}
		if (UFSSurveyRemote* Remote = Ask.Num() > 0 ? UFSSurveyRemote::OfLocalPlayer(this) : nullptr)
		{
			Remote->ServerSeeNodes(Ask);
		}
		return;
	}
	(void)SeeNodes(OnGameMap);
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr)
		{
			(void)SeeNear(FFSWorldReader::PointOf(Pawn->GetActorLocation()));
		}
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
	(void)Nodes();
	return FFSWorldReader::Scannable(GetWorld(), NodeCache, Finds(), Research());
}

Domain::ResearchDone AFSSurveySubsystem::Research() const
{
	if (ResearchOverride)
	{
		return *ResearchOverride;
	}
	// Asked every frame by the screens: read again twice a second.
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetRealTimeSeconds() : 0.0;
	if (bResearchRead && Now - ResearchReadAt < ResearchReadSeconds)
	{
		return ResearchCache;
	}
	ResearchCache = Domain::ResearchDone();
	// The schematic manager replicates what is bought, so a client reads it too.
	if (AFGSchematicManager* Schematics = World ? AFGSchematicManager::Get(const_cast<UWorld*>(World)) : nullptr)
	{
		for (const Domain::Research Each : Domain::AllResearch)
		{
			if (Schematics->IsSchematicPurchased(UFSResearch::ClassOf(Each)))
			{
				ResearchCache.Add(Each);
			}
		}
	}
	bResearchRead = true;
	ResearchReadAt = Now;
	if (ResearchCache != ResearchLogged)
	{
		ResearchLogged = ResearchCache;
		TArray<FString> Names;
		for (const Domain::Research Each : Domain::AllResearch)
		{
			if (ResearchCache.Has(Each))
			{
				Names.Add(UFSResearch::NameOf(Each).ToString());
			}
		}
		UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor: research bought: %s"), *FString::Join(Names, TEXT(", ")));
	}
	return ResearchCache;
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
		Sweep.BlipSeconds = Record.BlipSeconds;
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
		mSweeps.RemoveAll([Now](const FFSSweepRecord& Record) { return Record.EndSeconds() <= Now; });
		FFSSweepRecord& Record = mSweeps.AddDefaulted_GetRef();
		for (const Domain::ResourceId& Resource : Outcome.Started->Resources)
		{
			Record.Resources.Add(FSText::From(Resource.Value()));
		}
		Record.Origin = FVector2D(Outcome.Started->Origin.X, Outcome.Started->Origin.Y);
		Record.StartSeconds = Outcome.Started->StartSeconds;
		Record.BlipSeconds = Outcome.Started->BlipSeconds;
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

void AFSSurveySubsystem::OnRep_NodeStates()
{
	ApplyNodeStates();
}

void AFSSurveySubsystem::Tick5s()
{
	// Settings changed in the Mods menu take effect within a few seconds.
	ReadSettings();
	const double Now = NowSeconds();
	const int32 Removed = mSweeps.RemoveAll([Now](const FFSSweepRecord& Record) { return Record.EndSeconds() <= Now; });
	if (Removed > 0)
	{
		Changed();
	}
	RefreshNodes();
	PublishNodeStates();
	RefreshFinds();
	RefreshExtractors();
}

void AFSSurveySubsystem::PublishNodeStates()
{
	(void)Nodes();
	TArray<uint8> Claimed = BitsOf(NodeCache, [](const Domain::Node& Node) { return Node.Claimed; });
	TArray<uint8> Seen = BitsOf(NodeCache, [](const Domain::Node& Node) { return Node.Seen; });
	if (Claimed != mClaimedBits || Seen != mSeenBits || mNodeCount != static_cast<int32>(NodeCache.size()))
	{
		mClaimedBits = MoveTemp(Claimed);
		mSeenBits = MoveTemp(Seen);
		mNodeCount = static_cast<int32>(NodeCache.size());
		Changed();
	}
}

void AFSSurveySubsystem::ApplyNodeStates()
{
	if (!bNodesRead || mNodeCount != static_cast<int32>(NodeCache.size()) || mClaimedBits.Num() * 8 < mNodeCount)
	{
		return;
	}
	for (int32 Index = 0; Index < mNodeCount; ++Index)
	{
		NodeCache[Index].Claimed = BitOf(mClaimedBits, Index);
		NodeCache[Index].Seen = BitOf(mSeenBits, Index);
	}
	OnChanged.Broadcast();
}

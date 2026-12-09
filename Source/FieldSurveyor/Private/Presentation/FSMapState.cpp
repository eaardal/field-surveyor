#include "Presentation/FSMapState.h"

#include "Domain/Bearing.h"

#include "Infrastructure/FSWorldReader.h"

#include "FieldSurveyor.h"
#include "Misc/Crc.h"

#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameObjects/FSSurveyStation.h"
#include "Infrastructure/FSFieldArchitectLink.h"
#include "Infrastructure/FSText.h"
#include "Kismet/GameplayStatics.h"
#include "Survey/FSSurveySubsystem.h"

#include <set>

using namespace FieldSurveyor;

namespace
{
	constexpr double SlowReadSeconds = 0.5;
	// Field Architect works a Flowsheet out to describe it: asked less often.
	constexpr double DescribeSeconds = 2.0;
	// The fog of war changes as the player walks; a megabyte to look over, so not every frame.
	constexpr double RevealedReadSeconds = 2.0;

	// Which of the fog of war's bytes hold what is not yet settled from the game's code: say
	// once what each channel holds, for the game's log.
	void LogFogChannels(const TArray<uint8>& Raw)
	{
		static bool bLogged = false;
		if (bLogged || Raw.Num() % 4 != 0)
		{
			return;
		}
		bLogged = true;
		for (int32 Channel = 0; Channel < 4; ++Channel)
		{
			uint8 Lowest = 255;
			uint8 Highest = 0;
			uint64 Sum = 0;
			for (int32 Index = Channel; Index < Raw.Num(); Index += 4)
			{
				Lowest = FMath::Min(Lowest, Raw[Index]);
				Highest = FMath::Max(Highest, Raw[Index]);
				Sum += Raw[Index];
			}
			UE_LOG(LogFieldSurveyor, Log, TEXT("Fog of war: %d bytes, channel %d from %d to %d, mean %.1f"), Raw.Num(),
			       Channel, Lowest, Highest, static_cast<double>(Sum) / (Raw.Num() / 4));
		}
	}
}

void FFSMapState::Refresh(const UObject* WorldContext, float DeltaSeconds)
{
	AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(WorldContext);
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!Survey || !World)
	{
		Grid.reset();
		return;
	}

	SinceSlowRead += DeltaSeconds;
	SinceDescribed += DeltaSeconds;
	if (!bRead)
	{
		Extractors = FFSWorldReader::Extractors();
		Multipliers = FFSWorldReader::PurityMultipliers();
	}
	if (!bRead || SinceSlowRead >= SlowReadSeconds)
	{
		bRead = true;
		SinceSlowRead = 0.0;
		Grid = Survey->Grid();
		Nodes = Survey->Nodes();
		Scannable = Survey->Scannable();
		Pins = Survey->Pins();
		Uplink = Survey->Uplink();
		bFieldArchitect = FFSFieldArchitectLink::FindSubsystem(World) != nullptr;
		bFieldArchitectDescribes = bFieldArchitect && FFSFieldArchitectLink::CanDescribe(World);
		Stations.Reset();
		for (TActorIterator<AFSSurveyStation> It(World); It; ++It)
		{
			Stations.Add(FVector2D(It->GetActorLocation()));
		}
	}

	// A print just put in the tray is described at once; asked of again only every 2 s after.
	const bool bPrintUnasked = !PrintFlowsheet.IsEmpty()
		&& !DescribeStatuses.contains(Domain::FlowsheetId{FSText::ToStd(PrintFlowsheet)});
	if (bFieldArchitectDescribes && (SinceDescribed >= DescribeSeconds || bPrintUnasked))
	{
		SinceDescribed = 0.0;
		DescribeFlowsheets(World);
	}

	SinceRevealedRead += DeltaSeconds;
	if (!bRevealedOverride && (!bHasRevealed || SinceRevealedRead >= RevealedReadSeconds))
	{
		SinceRevealedRead = 0.0;
		ReadRevealedMap(World);
	}

	NowSeconds = Survey->NowSeconds();
	Charted = Survey->Charted();
	Sweeps = bShowSweeps ? Survey->Sweeps() : std::vector<Domain::Sweep>{};

	Player.reset();
	const APlayerController* Controller = Cast<APlayerController>(WorldContext);
	if (!Controller)
	{
		Controller = UGameplayStatics::GetPlayerController(World, 0);
	}
	if (!bCarriedOverride && bFieldArchitect)
	{
		CarriedPrints = FSCarriedPrints::Of(Controller);
	}
	if (const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr)
	{
		Player = Domain::WorldPoint{Pawn->GetActorLocation().X, Pawn->GetActorLocation().Y};
		PlayerYaw = Controller->GetControlRotation().Yaw;
	}

	Visibility.resize(Nodes.size());
	for (size_t i = 0; i < Nodes.size(); ++i)
	{
		Visibility[i] = Domain::VisibilityOf(Nodes[i], *Grid, Charted, Scannable, Sweeps, NowSeconds);
	}
	Counts = Domain::CountShown(Nodes, Visibility, Filter, Pins);
}

void FFSMapState::CentreOnPlayer(double Zoom, bool bHeadingUp)
{
	if (Player && Grid)
	{
		View.Zoom = FMath::Clamp(Zoom, FFSMapView::MinZoom, FFSMapView::MaxZoom);
		View.Centre = MapPointOf(*Player);
		View.Heading = bHeadingUp ? Domain::BearingOfYaw(PlayerYaw) : 0.0;
	}
}

FVector2D FFSMapState::MapPointOf(Domain::WorldPoint Point) const
{
	if (!Grid)
	{
		return FVector2D::ZeroVector;
	}
	const Domain::WorldBounds& Bounds = Grid->Bounds();
	return FVector2D((Point.X - Bounds.Min.X) / (Bounds.Max.X - Bounds.Min.X),
	                 (Point.Y - Bounds.Min.Y) / (Bounds.Max.Y - Bounds.Min.Y));
}

Domain::WorldPoint FFSMapState::WorldPointOf(const FVector2D& MapPoint) const
{
	if (!Grid)
	{
		return {};
	}
	const Domain::WorldBounds& Bounds = Grid->Bounds();
	return {Bounds.Min.X + MapPoint.X * (Bounds.Max.X - Bounds.Min.X),
	        Bounds.Min.Y + MapPoint.Y * (Bounds.Max.Y - Bounds.Min.Y)};
}

const Domain::Node* FFSMapState::FindNode(const Domain::NodeId& Id) const
{
	for (const Domain::Node& Node : Nodes)
	{
		if (Node.Id == Id)
		{
			return &Node;
		}
	}
	return nullptr;
}

void FFSMapState::DescribeFlowsheets(const UWorld* World)
{
	std::set<Domain::FlowsheetId> Wanted;
	if (!PrintFlowsheet.IsEmpty())
	{
		Wanted.insert(Domain::FlowsheetId{FSText::ToStd(PrintFlowsheet)});
	}
	for (const Domain::Pin& Pin : Pins.All())
	{
		Wanted.insert(Pin.Target.Flowsheet);
	}
	for (const FFSCarriedPrint& Print : CarriedPrints)
	{
		Wanted.insert(Domain::FlowsheetId{FSText::ToStd(Print.Flowsheet)});
	}
	Flowsheets.clear();
	DescribeStatuses.clear();
	for (const Domain::FlowsheetId& Flowsheet : Wanted)
	{
		FFSFieldArchitectLink::FDescribed Answer = FFSFieldArchitectLink::Describe(World, Flowsheet);
		DescribeStatuses.emplace(Flowsheet, Answer.Status);
		if (Answer.Description)
		{
			Flowsheets.emplace(Flowsheet, std::move(*Answer.Description));
		}
	}
}

const Domain::FlowsheetDescription* FFSMapState::Described(const Domain::FlowsheetId& Flowsheet) const
{
	const auto Found = Flowsheets.find(Flowsheet);
	return Found == Flowsheets.end() ? nullptr : &Found->second;
}

const Domain::FlowsheetDescription* FFSMapState::PrintDescription() const
{
	return PrintFlowsheet.IsEmpty() ? nullptr : Described(Domain::FlowsheetId{FSText::ToStd(PrintFlowsheet)});
}

FString FFSMapState::FlowsheetName(const Domain::FlowsheetId& Flowsheet) const
{
	const Domain::FlowsheetDescription* Description = Described(Flowsheet);
	if (Description && !Description->Name.empty())
	{
		return FSText::From(Description->Name);
	}
	// A Flowsheet id is a GUID: its first part tells prints apart.
	return FString::Printf(TEXT("Flowsheet %s"), *FSText::From(Flowsheet.Value()).Left(8));
}

Domain::DescribeStatus FFSMapState::PrintStatus() const
{
	const auto Found = PrintFlowsheet.IsEmpty() ? DescribeStatuses.end()
	                                            : DescribeStatuses.find(Domain::FlowsheetId{FSText::ToStd(PrintFlowsheet)});
	return Found == DescribeStatuses.end() ? Domain::DescribeStatus::Unavailable : Found->second;
}

void FFSMapState::UseCarriedPrints(const TArray<FFSCarriedPrint>& Prints)
{
	bCarriedOverride = true;
	CarriedPrints = Prints;
}

bool FFSMapState::IsWantedByPrint(const Domain::Node& Node) const
{
	const Domain::FlowsheetDescription* Print = PrintDescription();
	if (!Print)
	{
		return false;
	}
	for (const Domain::SourceNode& Source : Print->Sources)
	{
		if (Source.Resource == Node.Resource)
		{
			return true;
		}
	}
	return false;
}

bool FFSMapState::Shows(size_t NodeIndex) const
{
	return NodeIndex < Nodes.size() && NodeIndex < Visibility.size() && Visibility[NodeIndex].IsVisible()
		&& Filter.Shows(Nodes[NodeIndex], IsPinned(Nodes[NodeIndex]));
}

std::vector<Domain::ExtractionRow> FFSMapState::ExtractionFor(const Domain::Node& Node) const
{
	auto Known = FluidResources.find(Node.Resource);
	if (Known == FluidResources.end())
	{
		Known = FluidResources.emplace(Node.Resource, FFSWorldReader::IsFluid(Node.Resource)).first;
	}
	return Domain::ExtractionTable(Node, Known->second, Extractors, Multipliers);
}

void FFSMapState::ReadRevealedMap(UWorld* World)
{
	const TArray<uint8>* Raw = FFSWorldReader::FogOfWar(World);
	if (!Raw)
	{
		return;
	}
	const uint32 Crc = FCrc::MemCrc32(Raw->GetData(), Raw->Num());
	if (bHasRevealed && Crc == RevealedCrc)
	{
		return;
	}
	LogFogChannels(*Raw);
	const std::optional<Domain::RevealedMap> Map =
		Domain::RevealedMapFromFogOfWar(std::span<const std::uint8_t>(Raw->GetData(), static_cast<size_t>(Raw->Num())));
	if (!Map)
	{
		UE_LOG(LogFieldSurveyor, Warning, TEXT("Fog of war: %d bytes are no square image; the map shows no terrain on uncharted tiles"),
		       Raw->Num());
		return;
	}
	RevealedCrc = Crc;
	Revealed.Update(*Map);
	bHasRevealed = true;
}

void FFSMapState::UseRevealedMap(const Domain::RevealedMap& Map)
{
	bRevealedOverride = true;
	Revealed.Update(Map);
	bHasRevealed = true;
}

const FSlateBrush* FFSMapState::RevealedFog(Domain::Tile Tile) const
{
	return bHasRevealed ? Revealed.TileBrush(Tile) : nullptr;
}

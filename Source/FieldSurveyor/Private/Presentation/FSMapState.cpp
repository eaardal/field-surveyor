#include "Presentation/FSMapState.h"

#include "Domain/Bearing.h"

#include "Infrastructure/FSWorldReader.h"

#include "FieldSurveyor.h"
#include "Misc/Crc.h"

#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameObjects/FSSurveyStation.h"
#include "Kismet/GameplayStatics.h"
#include "Survey/FSSurveySubsystem.h"

using namespace FieldSurveyor;

namespace
{
	constexpr double SlowReadSeconds = 0.5;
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
		const std::vector<Domain::Node>& Finds = Survey->Finds();
		Nodes.insert(Nodes.end(), Finds.begin(), Finds.end());
		FindResources.clear();
		for (const Domain::Node& Find : Finds)
		{
			FindResources.insert(Find.Resource);
		}
		Scannable = Survey->Scannable();
		Readings = Survey->ExtractorReadings();
		Uplink = Survey->Uplink();
		Stations.Reset();
		for (TActorIterator<AFSSurveyStation> It(World); It; ++It)
		{
			Stations.Add(FVector2D(It->GetActorLocation()));
		}
	}

	SinceRevealedRead += DeltaSeconds;
	if (!bRevealedOverride && (!bHasRevealed || SinceRevealedRead >= RevealedReadSeconds))
	{
		SinceRevealedRead = 0.0;
		ReadRevealedMap(World);
	}

	NowSeconds = Survey->NowSeconds();
	Charted = Survey->Charted();
	ScreenSeconds += DeltaSeconds;
	Reveals.Update(Charted, ScreenSeconds);
	bRemoteSweep = Survey->Research().Has(Domain::Research::RemoteSweep);
	bSweepsShown = bShowSweeps || bRemoteSweep;
	Sweeps = bSweepsShown ? Survey->Sweeps() : std::vector<Domain::Sweep>{};

	Player.reset();
	const APlayerController* Controller = Cast<APlayerController>(WorldContext);
	if (!Controller)
	{
		Controller = UGameplayStatics::GetPlayerController(World, 0);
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
	// The map shows no pins: nothing makes them now (AFSSurveySubsystem).
	Counts = Domain::CountShown(Nodes, Visibility, Filter, Domain::PinBoard());
}

Domain::ResourceSet FFSMapState::ScannableOf(bool bCollectibles) const
{
	Domain::ResourceSet Group;
	for (const Domain::ResourceId& Resource : Scannable)
	{
		if (IsFind(Resource) == bCollectibles)
		{
			Group.insert(Resource);
		}
	}
	return Group;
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

bool FFSMapState::Shows(size_t NodeIndex) const
{
	return NodeIndex < Nodes.size() && NodeIndex < Visibility.size() && Visibility[NodeIndex].IsVisible()
		&& Filter.Shows(Nodes[NodeIndex], false);
}

std::vector<Domain::ExtractionRow> FFSMapState::ExtractionFor(const Domain::Node& Node) const
{
	return Domain::ExtractionTable(Node, IsFluid(Node.Resource), Extractors, Multipliers);
}

bool FFSMapState::IsFluid(const Domain::ResourceId& Resource) const
{
	auto Known = FluidResources.find(Resource);
	if (Known == FluidResources.end())
	{
		Known = FluidResources.emplace(Resource, FFSWorldReader::IsFluid(Resource)).first;
	}
	return Known->second;
}

const Domain::ExtractorReading* FFSMapState::ReadingOf(const Domain::Node& Node) const
{
	const auto Found = Readings.find(Node.Id);
	return Found == Readings.end() ? nullptr : &Found->second;
}

std::optional<Domain::Output> FFSMapState::OutputOf(const Domain::Node& Node) const
{
	const Domain::ExtractorReading* Reading = ReadingOf(Node);
	return Reading ? Domain::OutputNow(Node, IsFluid(Node.Resource), *Reading, Extractors, Multipliers) : std::nullopt;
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

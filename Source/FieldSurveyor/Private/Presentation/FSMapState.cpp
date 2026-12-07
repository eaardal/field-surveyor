#include "Presentation/FSMapState.h"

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
	if (!bRead || SinceSlowRead >= SlowReadSeconds)
	{
		bRead = true;
		SinceSlowRead = 0.0;
		Grid = Survey->Grid();
		Nodes = Survey->Nodes();
		Scannable = Survey->Scannable();
		Pins = Survey->Pins();
		Uplink = Survey->Uplink();
		Stations.Reset();
		for (TActorIterator<AFSSurveyStation> It(World); It; ++It)
		{
			Stations.Add(FVector2D(It->GetActorLocation()));
		}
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
		&& Filter.Shows(Nodes[NodeIndex], IsPinned(Nodes[NodeIndex]));
}

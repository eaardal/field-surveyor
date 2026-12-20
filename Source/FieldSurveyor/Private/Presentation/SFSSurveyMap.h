#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

#include "Domain/ChartReveal.h"
#include "Domain/Node.h"
#include "Domain/Route.h"

#include <optional>

class FFSMapState;

// The Survey Map: the world map under the 6 x 6 grid, charted tiles showing the game's map image
// and uncharted ones a dark grid (a tile charted while it looks drawn in by a CRT's beam), node markers, the sweep arms, the Space Elevator, the stations,
// the player, and a Survey Tablet's route. The wheel zooms, a drag pans, a click selects a marker
// or a tile; a marker under the cursor shows its tooltip (SFSNodeTooltip). On a tablet a click
// places a waypoint instead, and a right-click on one removes it.
class SFSSurveyMap : public SLeafWidget
{
public:
	DECLARE_DELEGATE_OneParam(FOnPlaceWaypoint, const FieldSurveyor::Domain::Waypoint&);
	DECLARE_DELEGATE_OneParam(FOnRemoveWaypoint, int32);

	SLATE_BEGIN_ARGS(SFSSurveyMap) : _TerrainBrightness(1.f), _TerrainGreen(1.f) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
		// What finds the survey and the local player: the player controller.
		SLATE_ARGUMENT(TWeakObjectPtr<const UObject>, WorldContext)
		// How bright the game's map image shows under the grid and markers: 1 on the station's
		// screen, less on the tablet's glowing glass (FFSTabletLiveScreen).
		SLATE_ARGUMENT(float, TerrainBrightness)
		// How far the game's map image is tinted to the tube's green: 1 on the station's screen, 0
		// in its own colours.
		SLATE_ARGUMENT(float, TerrainGreen)
		// Bound, a click places a waypoint, at the node marker under the cursor or else the spot,
		// instead of selecting.
		SLATE_EVENT(FOnPlaceWaypoint, OnPlaceWaypoint)
		// A right-click on a waypoint of the route: its place in the route.
		SLATE_EVENT(FOnRemoveWaypoint, OnRemoveWaypoint)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetTerrainGreen(float Green) { TerrainGreen = FMath::Clamp(Green, 0.f, 1.f); }

	// Selects the marker under the local point, else the tile under it.
	void SelectAt(const FVector2D& Local, const FVector2D& Size);
	// A click at the local point: a waypoint where OnPlaceWaypoint is bound, else a selection.
	void ClickAt(const FVector2D& Local, const FVector2D& Size);
	// A right-click: removes the waypoint under the local point, where OnRemoveWaypoint is bound.
	void RightClickAt(const FVector2D& Local, const FVector2D& Size);
	// The route's waypoint under the local point, within a marker's reach.
	std::optional<int32> WaypointAt(const FVector2D& Local, const FVector2D& Size) const;
	// Marks the marker under the local point as hovered (its tooltip), or none.
	void HoverAt(const FVector2D& Local, const FVector2D& Size);
	// Reads the survey again (the map does this as it ticks).
	void Refresh(float DeltaSeconds);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(480.0, 480.0); }
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	                      FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
	                      bool bParentEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;

	// A marker's size in pixels at the view's zoom.
	static float MarkerSize(double Zoom);
	// The ring round a waypoint of the route, in pixels across: round a node's marker, or a spot's.
	static float WaypointRing(bool bNode, double Zoom);

private:
	void PaintTiles(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	// A tile charted while the screen looks, over the tile as it was: the outline flickering, the
	// beam drawing the charted map in, the fresh picture's glow (Domain::ChartReveal).
	void PaintReveal(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer, FieldSurveyor::Domain::Tile Tile,
	                 const FieldSurveyor::Domain::ChartReveal& Reveal, const FLinearColor& ChartedTint) const;
	void PaintSweeps(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintMarkers(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintRoute(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintOrientation(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	// The shown marker nearest the local point, within reach of it.
	const FieldSurveyor::Domain::Node* NodeAt(const FVector2D& Local, const FVector2D& Size) const;

	TSharedPtr<FFSMapState> State;
	TWeakObjectPtr<const UObject> WorldContext;
	float TerrainBrightness = 1.f;
	float TerrainGreen = 1.f;
	FOnPlaceWaypoint OnPlaceWaypoint;
	FOnRemoveWaypoint OnRemoveWaypoint;

	FVector2D PressedAt = FVector2D::ZeroVector;
	FVector2D LastAt = FVector2D::ZeroVector;
	bool bDragging = false;
};

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

#include "Domain/Node.h"

class FFSMapState;

// The Survey Map: the world map under the 6 x 6 grid, charted tiles showing the game's map image
// and uncharted ones a dark grid, node markers, the sweep arms, the Space Elevator, the stations
// and the player. The wheel zooms, a drag pans, a click selects a marker or a tile; a marker under
// the cursor shows its tooltip (SFSNodeTooltip).
class SFSSurveyMap : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFSSurveyMap) : _TerrainBrightness(1.f) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
		// What finds the survey and the local player: the player controller.
		SLATE_ARGUMENT(TWeakObjectPtr<const UObject>, WorldContext)
		// How bright the game's map image shows under the grid and markers: 1 on the station's
		// screen, less on the tablet's glowing glass (FFSTabletLiveScreen).
		SLATE_ARGUMENT(float, TerrainBrightness)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	// Selects the marker under the local point, else the tile under it.
	void SelectAt(const FVector2D& Local, const FVector2D& Size);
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

private:
	void PaintTiles(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintSweeps(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintMarkers(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintOrientation(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	// The shown marker nearest the local point, within reach of it.
	const FieldSurveyor::Domain::Node* NodeAt(const FVector2D& Local, const FVector2D& Size) const;

	TSharedPtr<FFSMapState> State;
	TWeakObjectPtr<const UObject> WorldContext;
	float TerrainBrightness = 1.f;

	FVector2D PressedAt = FVector2D::ZeroVector;
	FVector2D LastAt = FVector2D::ZeroVector;
	bool bDragging = false;
};

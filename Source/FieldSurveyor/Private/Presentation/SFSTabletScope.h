#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class FFSMapState;

// The Survey Tablet's round glass over its live map (FFSTabletLiveScreen), a scope: range rings at
// a third and two thirds out, and round the edge bearing ticks and the compass points N, E, S and
// W, which turn with the map. A mark at the top shows the way the player faces, and a dark rim
// surrounds the circle. Below the middle, the heading and, with a route, the next waypoint and how
// far it is. When that waypoint lies beyond the glass, a mark on the rim points to it. No
// scanlines, which would shimmer drawn that small. Draws only; it takes no input.
class SFSTabletScope : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFSTabletScope) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	// The way the player faces, as the glass reads it: "045° NE".
	FString HeadingText() const;
	// The next waypoint and how far it is: "1 · 340 m"; empty without a route.
	FString NextWaypointText() const;
	// Where on the glass the compass point lies, in the widget's pixels.
	static FVector2D BearingOnGlass(double BearingDegrees, double Heading, const FVector2D& Size, double Share);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	                      FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
	                      bool bParentEnabled) const override;

private:
	TSharedPtr<FFSMapState> State;
};

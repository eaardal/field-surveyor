#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

// The tube over a survey screen: scanlines, and a dark rounded edge where the glass curves away.
// Draws only; it takes no input. The tablet's small glass (FFSTabletLiveScreen) has neither
// scanlines, which would shimmer drawn that small, nor corners, which its model's frame covers.
class SFSCrtOverlay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFSCrtOverlay) : _Scanlines(true), _EdgeShade(90.f), _TubeCorners(true) {}
		SLATE_ARGUMENT(bool, Scanlines)
		// How far the dark edge reaches in, in screen pixels.
		SLATE_ARGUMENT(float, EdgeShade)
		SLATE_ARGUMENT(bool, TubeCorners)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	                      FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
	                      bool bParentEnabled) const override;

private:
	bool bScanlines = true;
	float EdgeShade = 90.f;
	bool bTubeCorners = true;
};

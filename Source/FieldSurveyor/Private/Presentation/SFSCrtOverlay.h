#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

// The tube over a survey screen: scanlines, and a dark rounded edge where the glass curves away.
// Draws only; it takes no input. The tablet's small round glass (FFSTabletLiveScreen) is a scope
// instead: no scanlines, which would shimmer drawn that small, and no square edge, but range rings,
// bearing ticks and a dark rim round the circle in the middle, as on the station's scope.
class SFSCrtOverlay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFSCrtOverlay) : _Scope(false) {}
		SLATE_ARGUMENT(bool, Scope)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	                      FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
	                      bool bParentEnabled) const override;

private:
	int32 PaintScope(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId) const;

	bool bScope = false;
};

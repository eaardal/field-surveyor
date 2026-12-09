#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

// The tube over a survey screen: scanlines, and a dark rounded edge where the glass curves away.
// Draws only; it takes no input. The tablet's small round glass has a scope instead (SFSTabletScope).
class SFSCrtOverlay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFSCrtOverlay) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	                      FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
	                      bool bParentEnabled) const override;
};

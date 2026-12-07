#include "Presentation/SFSCrtOverlay.h"

#include "Presentation/FSUiStyle.h"
#include "Rendering/DrawElements.h"

namespace
{
	constexpr float ScanlineEvery = 3.f;   // screen pixels
	constexpr float TubeCorner = 28.f;     // the glass's rounded corners
}

void SFSCrtOverlay::Construct(const FArguments& InArgs)
{
	SetVisibility(EVisibility::HitTestInvisible);
	bScanlines = InArgs._Scanlines;
	EdgeShade = InArgs._EdgeShade;
	bTubeCorners = InArgs._TubeCorners;
}

int32 SFSCrtOverlay::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
                             FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
                             bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FSlateBrush* White = FSUiStyle::Fill();

	// Scanlines: thin dark rows across the whole screen, one box per row.
	for (float Y = 0.f; bScanlines && Y < Size.Y; Y += ScanlineEvery)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
		                           AllottedGeometry.ToPaintGeometry(FVector2f(Size.X, 1.f), FSlateLayoutTransform(FVector2f(0.f, Y))),
		                           White, ESlateDrawEffect::None, FSUiStyle::Scanline);
	}

	// The curved edge: dark gradients from each side inwards.
	const FLinearColor Clear(0.f, 0.f, 0.f, 0.f);
	const TArray<FSlateGradientStop> Inwards = {FSlateGradientStop(FVector2D(0.f, 0.f), FSUiStyle::Vignette),
	                                            FSlateGradientStop(FVector2D(EdgeShade, EdgeShade), Clear)};
	const TArray<FSlateGradientStop> Outwards = {FSlateGradientStop(FVector2D(0.f, 0.f), Clear),
	                                             FSlateGradientStop(FVector2D(EdgeShade, EdgeShade), FSUiStyle::Vignette)};
	const float Edge = FMath::Min(EdgeShade, static_cast<float>(FMath::Min(Size.X, Size.Y)) / 2.f);
	auto Band = [&](FVector2f At, FVector2f BandSize, const TArray<FSlateGradientStop>& Stops, EOrientation Orientation)
	{
		FSlateDrawElement::MakeGradient(OutDrawElements, LayerId + 1,
		                                AllottedGeometry.ToPaintGeometry(BandSize, FSlateLayoutTransform(At)), Stops, Orientation);
	};
	Band(FVector2f(0.f, 0.f), FVector2f(Edge, Size.Y), Inwards, Orient_Vertical);
	Band(FVector2f(Size.X - Edge, 0.f), FVector2f(Edge, Size.Y), Outwards, Orient_Vertical);
	Band(FVector2f(0.f, 0.f), FVector2f(Size.X, Edge), Inwards, Orient_Horizontal);
	Band(FVector2f(0.f, Size.Y - Edge), FVector2f(Size.X, Edge), Outwards, Orient_Horizontal);

	if (!bTubeCorners)
	{
		return LayerId + 1;
	}
	// The glass's rounded corners: a thick dark rounded outline around the screen. Slate fills a
	// rounded box with the draw's tint, not the brush's (white unless given), so the fill is clear.
	FSlateBrush Glass;
	Glass.DrawAs = ESlateBrushDrawType::RoundedBox;
	Glass.OutlineSettings = FSlateBrushOutlineSettings(FVector4(TubeCorner, TubeCorner, TubeCorner, TubeCorner),
	                                                   FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.9f)), 10.f);
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(), &Glass,
	                           ESlateDrawEffect::None, FLinearColor::Transparent);
	return LayerId + 2;
}

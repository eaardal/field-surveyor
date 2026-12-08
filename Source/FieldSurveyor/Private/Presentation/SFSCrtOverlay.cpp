#include "Presentation/SFSCrtOverlay.h"

#include "Presentation/FSUiStyle.h"
#include "Rendering/DrawElements.h"

namespace
{
	constexpr float ScanlineEvery = 3.f;   // screen pixels
	constexpr float EdgeShade = 90.f;      // how far the dark edge reaches in, in screen pixels
	constexpr float TubeCorner = 28.f;     // the glass's rounded corners

	// A circle's outline, `Width` thick inside its radius. Slate fills a rounded box with the
	// draw's tint, so the fill is clear.
	void Ring(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& Centre, float Radius,
	          float Width, const FLinearColor& Color)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Color), Width);
		FSlateDrawElement::MakeBox(Out, Layer,
		                           Geometry.ToPaintGeometry(FVector2f(2.f * Radius, 2.f * Radius),
		                                                    FSlateLayoutTransform(FVector2f(Centre) - FVector2f(Radius, Radius))),
		                           &Brush, ESlateDrawEffect::None, FLinearColor::Transparent);
	}
}

void SFSCrtOverlay::Construct(const FArguments& InArgs)
{
	SetVisibility(EVisibility::HitTestInvisible);
	bScope = InArgs._Scope;
}

int32 SFSCrtOverlay::PaintScope(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	const FVector2D Centre = Size / 2.0;
	const float Radius = static_cast<float>(FMath::Min(Size.X, Size.Y)) / 2.f;
	// Range rings at a third and two thirds out.
	for (const float Share : {1.f / 3.f, 2.f / 3.f})
	{
		Ring(Out, LayerId, Geometry, Centre, Radius * Share, 1.5f, FSUiStyle::Phosphor.CopyWithNewOpacity(0.22f));
	}
	// Bearing ticks round the edge, long every 30 degrees.
	for (int32 Degree = 0; Degree < 360; Degree += 10)
	{
		const bool bLong = Degree % 30 == 0;
		const FVector2D Direction(FMath::Cos(FMath::DegreesToRadians(Degree)), FMath::Sin(FMath::DegreesToRadians(Degree)));
		TArray<FVector2f> Points{FVector2f(Centre + Direction * Radius * (bLong ? 0.86 : 0.9)),
		                         FVector2f(Centre + Direction * Radius * 0.94)};
		FSlateDrawElement::MakeLines(Out, LayerId, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
		                             FSUiStyle::Phosphor.CopyWithNewOpacity(bLong ? 0.6f : 0.3f), true, bLong ? 2.5f : 1.5f);
	}
	// The tube's rim: darker the nearer the edge, then dark outside the circle.
	constexpr int32 Bands = 20;
	for (int32 Band = 0; Band < Bands; ++Band)
	{
		const float Inner = Radius * (0.8f + 0.2f * Band / Bands);
		Ring(Out, LayerId + 1, Geometry, Centre, Radius, Radius - Inner, FLinearColor(0.f, 0.f, 0.f, 0.036f));
	}
	const float Corner = Radius * 1.5f;
	Ring(Out, LayerId + 1, Geometry, Centre, Corner, Corner - Radius, FLinearColor(0.f, 0.f, 0.f, 0.95f));
	return LayerId + 1;
}

int32 SFSCrtOverlay::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
                             FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
                             bool bParentEnabled) const
{
	if (bScope)
	{
		return PaintScope(AllottedGeometry, OutDrawElements, LayerId);
	}
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FSlateBrush* White = FSUiStyle::Fill();

	// Scanlines: thin dark rows across the whole screen, one box per row.
	for (float Y = 0.f; Y < Size.Y; Y += ScanlineEvery)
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

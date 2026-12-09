#include "Presentation/SFSTabletScope.h"

#include "Domain/Bearing.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Infrastructure/FSText.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSResourceInfo.h"
#include "Presentation/FSUiStyle.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"

using namespace FieldSurveyor;

namespace
{
	// Shares of the glass's radius.
	constexpr double TickOuter = 0.94;
	constexpr double LongTickInner = 0.86;
	constexpr double ShortTickInner = 0.9;
	constexpr double CompassLetters = 0.78;
	constexpr double RimPointer = 0.93;
	constexpr double WaypointReadout = 0.5;
	constexpr double HeadingReadout = 0.64;
	// The next waypoint counts as beyond the glass past this share of its radius.
	constexpr double BeyondGlass = 0.86;

	// A circle's outline, `Width` thick inside its radius. Slate fills a rounded box with the
	// draw's tint, so the fill is clear.
	void ScopeRing(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& Centre, float Radius,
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

	FVector2D TextSize(const FString& Text, const FSlateFontInfo& Font)
	{
		if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
		{
			return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
		}
		return FVector2D(Text.Len() * Font.Size * 0.75, Font.Size * 1.4);
	}

	// Text centred on the point, over a dark backing so that it reads over the map.
	void CentredText(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& At, const FString& Text,
	                 const FSlateFontInfo& Font, const FLinearColor& Color, bool bBacking)
	{
		const FVector2D Size = TextSize(Text, Font);
		const FVector2D TopLeft = At - Size / 2.0;
		if (bBacking)
		{
			const FVector2D Pad(6.0, 1.0);
			FSlateDrawElement::MakeBox(Out, Layer,
			                           Geometry.ToPaintGeometry(FVector2f(Size + Pad * 2.0), FSlateLayoutTransform(FVector2f(TopLeft - Pad))),
			                           FSUiStyle::Fill(), ESlateDrawEffect::None, FSUiStyle::Screen.CopyWithNewOpacity(0.85f));
		}
		FSlateDrawElement::MakeText(Out, Layer + 1, Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(TopLeft))),
		                            Text, Font, ESlateDrawEffect::None, Color);
	}
}

void SFSTabletScope::Construct(const FArguments& InArgs)
{
	SetVisibility(EVisibility::HitTestInvisible);
	State = InArgs._State;
}

FVector2D SFSTabletScope::BearingOnGlass(double BearingDegrees, double Heading, const FVector2D& Size, double Share)
{
	const double Radius = FMath::Min(Size.X, Size.Y) / 2.0;
	const double Turned = FMath::DegreesToRadians(BearingDegrees - Heading);
	return Size / 2.0 + FVector2D(FMath::Sin(Turned), -FMath::Cos(Turned)) * Radius * Share;
}

FString SFSTabletScope::HeadingText() const
{
	const double Heading = State ? Domain::WrapDegrees(State->View.Heading) : 0.0;
	const int32 Whole = FMath::RoundToInt32(Heading) % 360;
	return FString::Printf(TEXT("%03d° %s"), Whole, *FSText::From(std::string(Domain::CompassPoint(Heading))));
}

FString SFSTabletScope::NextWaypointText() const
{
	const Domain::Waypoint* Next = State ? State->Route.Next() : nullptr;
	if (!Next || !State->Player)
	{
		return FString();
	}
	return FString::Printf(TEXT("%d · %s"), 1, *FSResourceInfo::DistanceText(Domain::DistanceCm(*State->Player, Next->At)).ToString());
}

int32 SFSTabletScope::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
                              FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
                              bool bParentEnabled) const
{
	FSlateWindowElementList& Out = OutDrawElements;
	const FGeometry& Geometry = AllottedGeometry;
	const FVector2D Size = Geometry.GetLocalSize();
	const FVector2D Centre = Size / 2.0;
	const float Radius = static_cast<float>(FMath::Min(Size.X, Size.Y)) / 2.f;
	const double Heading = State ? State->View.Heading : 0.0;

	// Range rings at a third and two thirds out.
	for (const float Share : {1.f / 3.f, 2.f / 3.f})
	{
		ScopeRing(Out, LayerId, Geometry, Centre, Radius * Share, 1.5f, FSUiStyle::Phosphor.CopyWithNewOpacity(0.22f));
	}
	// Bearing ticks round the edge, long every 30 degrees, turning with the map.
	for (int32 Degree = 0; Degree < 360; Degree += 10)
	{
		const bool bLong = Degree % 30 == 0;
		TArray<FVector2f> Points{FVector2f(BearingOnGlass(Degree, Heading, Size, bLong ? LongTickInner : ShortTickInner)),
		                         FVector2f(BearingOnGlass(Degree, Heading, Size, TickOuter))};
		FSlateDrawElement::MakeLines(Out, LayerId, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
		                             FSUiStyle::Phosphor.CopyWithNewOpacity(bLong ? 0.6f : 0.3f), true, bLong ? 2.5f : 1.5f);
	}
	// The tube's rim: darker the nearer the edge, then dark outside the circle.
	constexpr int32 Bands = 20;
	for (int32 Band = 0; Band < Bands; ++Band)
	{
		const float Inner = Radius * (0.8f + 0.2f * Band / Bands);
		ScopeRing(Out, LayerId + 1, Geometry, Centre, Radius, Radius - Inner, FLinearColor(0.f, 0.f, 0.f, 0.036f));
	}
	const float Corner = Radius * 1.5f;
	ScopeRing(Out, LayerId + 1, Geometry, Centre, Corner, Corner - Radius, FLinearColor(0.f, 0.f, 0.f, 0.95f));

	const int32 Top = LayerId + 2;
	// The compass points, north brightest.
	struct FPoint
	{
		double Bearing;
		const TCHAR* Letter;
	};
	for (const FPoint& Point : {FPoint{0.0, TEXT("N")}, FPoint{90.0, TEXT("E")}, FPoint{180.0, TEXT("S")}, FPoint{270.0, TEXT("W")}})
	{
		const bool bNorth = Point.Bearing == 0.0;
		CentredText(Out, Top, Geometry, BearingOnGlass(Point.Bearing, Heading, Size, CompassLetters), Point.Letter,
		            FSUiStyle::Font(bNorth ? 17 : 14, true), bNorth ? FSUiStyle::Selection : FSUiStyle::Phosphor, false);
	}
	// The way the player faces: a mark at the top of the rim, pointing in.
	const float Mark = Radius * 0.05f;
	TArray<FVector2f> Lubber{FVector2f(Centre.X - Mark, Centre.Y - Radius * 0.985f), FVector2f(Centre.X, Centre.Y - Radius * 0.915f),
	                         FVector2f(Centre.X + Mark, Centre.Y - Radius * 0.985f)};
	FSlateDrawElement::MakeLines(Out, Top, Geometry.ToPaintGeometry(), Lubber, ESlateDrawEffect::None, FSUiStyle::Selection, true, 3.f);

	// The next waypoint: a mark on the rim when it lies beyond the glass, and how far it is.
	if (State && State->Player && State->Route.Next())
	{
		const Domain::Waypoint& Next = *State->Route.Next();
		const FVector2D On = State->View.ToLocal(State->MapPointOf(Next.At), Size);
		if (FVector2D::Distance(On, Centre) > Radius * BeyondGlass)
		{
			const double Bearing = Domain::BearingDegrees(*State->Player, Next.At);
			const FVector2D Tip = BearingOnGlass(Bearing, Heading, Size, RimPointer + 0.04);
			const FVector2D Across = BearingOnGlass(Bearing + 90.0, Heading, Size, 1.0) - Centre;
			const FVector2D Base = BearingOnGlass(Bearing, Heading, Size, RimPointer - 0.05);
			const FVector2D Half = Across.GetSafeNormal() * Radius * 0.045;
			TArray<FVector2f> Pointer{FVector2f(Base - Half), FVector2f(Tip), FVector2f(Base + Half)};
			FSlateDrawElement::MakeLines(Out, Top, Geometry.ToPaintGeometry(), Pointer, ESlateDrawEffect::None, FSUiStyle::Selection, true, 3.f);
		}
		CentredText(Out, Top, Geometry, Centre + FVector2D(0.0, Radius * WaypointReadout), NextWaypointText(), FSUiStyle::Font(12, true),
		            FSUiStyle::Selection, true);
	}
	CentredText(Out, Top, Geometry, Centre + FVector2D(0.0, Radius * HeadingReadout), HeadingText(), FSUiStyle::Font(11, true),
	            FSUiStyle::Phosphor, true);
	return Top + 1;
}

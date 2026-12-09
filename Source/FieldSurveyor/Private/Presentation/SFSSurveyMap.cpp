#include "Presentation/SFSSurveyMap.h"

#include "Presentation/FSMapImage.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSResourceInfo.h"
#include "Presentation/FSUiStyle.h"
#include "Rendering/DrawElements.h"

using namespace FieldSurveyor;

namespace
{
	// The game's map image, tinted to the tube's green.
	const FLinearColor TerrainTint(0.42f, 1.f, 0.62f, 1.f);
	// Uncovered in the game but not charted: the same map, dimmer.
	const FLinearColor RevealedTerrainTint(0.17f, 0.4f, 0.25f, 1.f);
	constexpr int32 UnchartedLinesPerTile = 4;
	constexpr float DragThreshold = 4.f; // pixels
	constexpr int32 ArmTrailLines = 14;
	constexpr double ArmTrailRadians = 0.6;
	constexpr double ArmLength = 1.5; // map units: past every corner from anywhere on the map
	// A claimed node is taken: its marker shows muted, with a check.
	constexpr float ClaimedOpacity = 0.45f;
	constexpr float CheckBadgeShare = 0.55f; // of the marker's size

	void Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& At,
	         const FVector2D& Size, const FSlateBrush* Brush, const FLinearColor& Tint)
	{
		FSlateDrawElement::MakeBox(Out, Layer,
		                           Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(At))),
		                           Brush, ESlateDrawEffect::None, Tint);
	}

	// A marker's square or disc, a ring, a selection outline. Slate fills a rounded box with the
	// draw's tint and outlines it in the brush's outline colour: FSlateDrawElement::MakeBox ignores
	// the brush's own TintColor. So the colour goes on both, and a hollow shape is drawn with a
	// clear tint.
	void Shape(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& At,
	           const FVector2D& Size, bool bFilled, bool bRound, const FLinearColor& Color)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.OutlineSettings.Color = FSlateColor(Color);
		Brush.OutlineSettings.Width = 2.f;
		Brush.OutlineSettings.RoundingType =
			bRound ? ESlateBrushRoundingType::HalfHeightRadius : ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.CornerRadii = FVector4(3.f, 3.f, 3.f, 3.f);
		Box(Out, Layer, Geometry, At, Size, &Brush, bFilled ? Color : FLinearColor::Transparent);
	}

	void Line(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& From,
	          const FVector2D& To, const FLinearColor& Color, float Thickness = 1.f)
	{
		TArray<FVector2f> Points{FVector2f(From), FVector2f(To)};
		FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true,
		                             Thickness);
	}

	// A check mark in a disc, its top-left corner at the point.
	void CheckBadge(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& At, float Side,
	                float Opacity)
	{
		const FVector2D Size(Side, Side);
		Shape(Out, Layer, Geometry, At, Size, true, true, FSUiStyle::Phosphor.CopyWithNewOpacity(Opacity));
		TArray<FVector2f> Tick{FVector2f(At + Size * FVector2D(0.26, 0.52)), FVector2f(At + Size * FVector2D(0.44, 0.72)),
		                       FVector2f(At + Size * FVector2D(0.76, 0.3))};
		FSlateDrawElement::MakeLines(Out, Layer + 1, Geometry.ToPaintGeometry(), Tick, ESlateDrawEffect::None,
		                             FSUiStyle::Screen.CopyWithNewOpacity(Opacity), true, FMath::Max(1.5f, Side * 0.16f));
	}

	void Label(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& At,
	           const FString& Text, const FLinearColor& Color, int32 Size = 8)
	{
		FSlateDrawElement::MakeText(Out, Layer,
		                            Geometry.ToPaintGeometry(FVector2f(200.f, 20.f), FSlateLayoutTransform(FVector2f(At))),
		                            Text, FSUiStyle::Font(Size, true), ESlateDrawEffect::None, Color);
	}
}

void SFSSurveyMap::Construct(const FArguments& InArgs)
{
	State = InArgs._State;
	WorldContext = InArgs._WorldContext;
	TerrainBrightness = FMath::Max(0.f, InArgs._TerrainBrightness);
	SetClipping(EWidgetClipping::ClipToBounds);
	Refresh(0.f);
}

float SFSSurveyMap::MarkerSize(double Zoom)
{
	return FMath::Clamp(21.f * FMath::Sqrt(static_cast<float>(Zoom)), 21.f, 45.f);
}

void SFSSurveyMap::Refresh(float DeltaSeconds)
{
	if (State)
	{
		State->Refresh(WorldContext.Get(), DeltaSeconds);
	}
}

void SFSSurveyMap::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	Refresh(InDeltaTime);
}

int32 SFSSurveyMap::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
                            FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
                            bool bParentEnabled) const
{
	Box(OutDrawElements, LayerId, AllottedGeometry, FVector2D::ZeroVector, AllottedGeometry.GetLocalSize(), FSUiStyle::Fill(),
	    FSUiStyle::Screen);
	if (!State || !State->HasSurvey())
	{
		Label(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2D(16.0, 16.0), TEXT("NO SURVEY DATA"), FSUiStyle::Warning, 12);
		return LayerId + 1;
	}
	PaintTiles(AllottedGeometry, OutDrawElements, LayerId + 1);
	PaintSweeps(AllottedGeometry, OutDrawElements, LayerId + 5);
	PaintMarkers(AllottedGeometry, OutDrawElements, LayerId + 6);
	PaintOrientation(AllottedGeometry, OutDrawElements, LayerId + 10);
	return LayerId + 12;
}

void SFSSurveyMap::PaintTiles(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	const FFSMapView& View = State->View;
	const double Step = 1.0 / Domain::GridSize;
	const FLinearColor Shade(TerrainBrightness, TerrainBrightness, TerrainBrightness, 1.f);
	for (int32 Index = 0; Index < Domain::TileCount; ++Index)
	{
		const Domain::Tile Tile = *Domain::Tile::FromIndex(Index);
		const FVector2D TopLeft = View.ToLocal(FVector2D(Tile.Column() * Step, Tile.Row() * Step), Size);
		const FVector2D BottomRight = View.ToLocal(FVector2D((Tile.Column() + 1) * Step, (Tile.Row() + 1) * Step), Size);
		const FVector2D TileSize = BottomRight - TopLeft;
		const bool bCharted = State->Charted.IsCharted(Tile);
		const FSlateBrush* Terrain = FSMapImage::TileBrush(Tile);
		if (bCharted)
		{
			Box(Out, Layer, Geometry, TopLeft, TileSize, Terrain ? Terrain : FSUiStyle::Fill(),
			    Terrain ? TerrainTint * Shade : FSUiStyle::Panel);
		}
		else
		{
			// The game's own map, dimmer, as far as the player has uncovered it; the fog of war
			// over the rest. Without the game's fog of war, the dark of an uncharted tile.
			const FSlateBrush* Fog = State->RevealedFog(Tile);
			if (Terrain && Fog)
			{
				Box(Out, Layer, Geometry, TopLeft, TileSize, Terrain, RevealedTerrainTint * Shade);
				Box(Out, Layer + 1, Geometry, TopLeft, TileSize, Fog, FLinearColor::White);
			}
			else
			{
				Box(Out, Layer, Geometry, TopLeft, TileSize, FSUiStyle::Fill(), FSUiStyle::Uncharted);
			}
			// The CRT grid: finer lines inside the tile.
			for (int32 Rule = 1; Rule < UnchartedLinesPerTile; ++Rule)
			{
				const double Along = static_cast<double>(Rule) / UnchartedLinesPerTile;
				const FLinearColor Fine = FSUiStyle::Faint * FLinearColor(1.f, 1.f, 1.f, 0.4f);
				Line(Out, Layer + 2, Geometry, FVector2D(TopLeft.X + TileSize.X * Along, TopLeft.Y),
				     FVector2D(TopLeft.X + TileSize.X * Along, BottomRight.Y), Fine);
				Line(Out, Layer + 2, Geometry, FVector2D(TopLeft.X, TopLeft.Y + TileSize.Y * Along),
				     FVector2D(BottomRight.X, TopLeft.Y + TileSize.Y * Along), Fine);
			}
		}
		Label(Out, Layer + 3, Geometry, TopLeft + FVector2D(4.0, 3.0), FSResourceInfo::TileName(Tile),
		      bCharted ? FSUiStyle::Selection : FSUiStyle::Dim);
	}
	// The grid between tiles.
	for (int32 Rule = 0; Rule <= Domain::GridSize; ++Rule)
	{
		const double Along = Rule * Step;
		Line(Out, Layer + 3, Geometry, View.ToLocal(FVector2D(Along, 0.0), Size), View.ToLocal(FVector2D(Along, 1.0), Size),
		     FSUiStyle::Faint * FLinearColor(1.f, 1.f, 1.f, 2.f));
		Line(Out, Layer + 3, Geometry, View.ToLocal(FVector2D(0.0, Along), Size), View.ToLocal(FVector2D(1.0, Along), Size),
		     FSUiStyle::Faint * FLinearColor(1.f, 1.f, 1.f, 2.f));
	}
	if (State->SelectedTile)
	{
		const Domain::Tile Tile = *State->SelectedTile;
		const FVector2D TopLeft = View.ToLocal(FVector2D(Tile.Column() * Step, Tile.Row() * Step), Size);
		const FVector2D BottomRight = View.ToLocal(FVector2D((Tile.Column() + 1) * Step, (Tile.Row() + 1) * Step), Size);
		Shape(Out, Layer + 3, Geometry, TopLeft, BottomRight - TopLeft, false, false, FSUiStyle::Selection);
	}
}

void SFSSurveyMap::PaintSweeps(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	for (const Domain::Sweep& Sweep : State->Sweeps)
	{
		const std::optional<double> Arm = Sweep.ArmRadians(State->NowSeconds);
		if (!Arm)
		{
			continue;
		}
		const FVector2D Origin = State->MapPointOf(Sweep.Origin);
		const FVector2D From = State->View.ToLocal(Origin, Size);
		// Clockwise from north, with north up the map.
		for (int32 Trail = ArmTrailLines; Trail >= 0; --Trail)
		{
			const double Angle = *Arm - ArmTrailRadians * Trail / ArmTrailLines;
			const FVector2D Direction(FMath::Sin(Angle), -FMath::Cos(Angle));
			const float Fade = 1.f - static_cast<float>(Trail) / (ArmTrailLines + 1);
			FLinearColor Color = FSUiStyle::Phosphor;
			Color.A = Trail == 0 ? 0.95f : 0.35f * Fade * Fade;
			Line(Out, Layer, Geometry, From, State->View.ToLocal(Origin + Direction * ArmLength, Size), Color,
			     Trail == 0 ? 2.f : 3.f);
		}
	}
}

void SFSSurveyMap::PaintMarkers(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	const float Marker = MarkerSize(State->View.Zoom);
	const FVector2D MarkerBox(Marker, Marker);
	for (size_t Index = 0; Index < State->Nodes.size(); ++Index)
	{
		if (!State->Shows(Index))
		{
			continue;
		}
		const Domain::Node& Node = State->Nodes[Index];
		const float Brightness = static_cast<float>(State->Visibility[Index].Brightness);
		const FVector2D At = State->View.ToLocal(State->MapPointOf(Node.Location), Size) - MarkerBox / 2.0;
		const bool bRound = Node.Kind != Domain::NodeKind::ResourceWell;
		// A claimed node is muted, and carries a check.
		const float Opacity = Brightness * (Node.Claimed ? ClaimedOpacity : 1.f);
		FLinearColor Color = FSResourceInfo::PurityColor(Node.Purity);
		Color.A *= Opacity;
		FLinearColor Backing = FSUiStyle::Screen;
		Backing.A *= Brightness;

		// Wells square, the rest round.
		Shape(Out, Layer, Geometry, At, MarkerBox, true, bRound, Backing);
		Shape(Out, Layer + 1, Geometry, At, MarkerBox, false, bRound, Color);
		if (const FSlateBrush* Icon = FSResourceInfo::Icon(Node.Resource))
		{
			const FVector2D IconBox = MarkerBox * 0.7;
			Box(Out, Layer + 2, Geometry, At + (MarkerBox - IconBox) / 2.0, IconBox, Icon, FLinearColor(1.f, 1.f, 1.f, Opacity));
		}
		if (Node.Claimed)
		{
			const float Badge = Marker * CheckBadgeShare;
			CheckBadge(Out, Layer + 3, Geometry, At + MarkerBox - FVector2D(Badge * 0.8, Badge * 0.8), Badge, Brightness);
		}
		// Nodes of the resources the print's Flowsheet takes stand out with an amber ring.
		if (State->IsWantedByPrint(Node))
		{
			const FVector2D Wanted = MarkerBox + FVector2D(6.0, 6.0);
			Shape(Out, Layer + 1, Geometry, At - FVector2D(3.0, 3.0), Wanted, false, bRound,
			    FSUiStyle::Warning * FLinearColor(1.f, 1.f, 1.f, Brightness));
		}
		// A pinned node carries a dot and its Flowsheet's name.
		if (const std::optional<Domain::PinTarget> Pinned = State->Pins.TargetOf(Node.Id))
		{
			const FVector2D Pin(Marker * 0.4f, Marker * 0.4f);
			const FLinearColor PinColor = FSUiStyle::Selection * FLinearColor(1.f, 1.f, 1.f, Brightness);
			Shape(Out, Layer + 3, Geometry, At + FVector2D(Marker - Pin.X * 0.6, -Pin.Y * 0.4), Pin, true, true, PinColor);
			Label(Out, Layer + 3, Geometry, At + FVector2D(Marker + 4.0, -2.0), State->FlowsheetName(Pinned->Flowsheet), PinColor);
		}
		if (State->SelectedNode && *State->SelectedNode == Node.Id)
		{
			const FVector2D Ring = MarkerBox + FVector2D(8.0, 8.0);
			Shape(Out, Layer + 3, Geometry, At - FVector2D(4.0, 4.0), Ring, false, bRound, FSUiStyle::Selection);
		}
	}
}

void SFSSurveyMap::PaintOrientation(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	auto Mark = [&](const FVector2D& MapPoint, float Side, bool bRound, const FLinearColor& Color, const FString& Text)
	{
		const FVector2D At = State->View.ToLocal(MapPoint, Size);
		const FVector2D Half(Side / 2.f, Side / 2.f);
		Shape(Out, Layer, Geometry, At - Half, Half * 2.0, true, bRound, FSUiStyle::Screen);
		Shape(Out, Layer + 1, Geometry, At - Half, Half * 2.0, false, bRound, Color);
		Label(Out, Layer + 1, Geometry, At + FVector2D(Half.X + 4.0, -7.0), Text, Color);
		return At;
	};
	if (State->Uplink)
	{
		Mark(State->MapPointOf(*State->Uplink), 16.f, false, FSUiStyle::Warning, TEXT("SPACE ELEVATOR"));
	}
	for (const FVector2D& Station : State->Stations)
	{
		Mark(State->MapPointOf({Station.X, Station.Y}), 10.f, false, FSUiStyle::Phosphor, TEXT("STATION"));
	}
	if (State->Player)
	{
		const FVector2D At = Mark(State->MapPointOf(*State->Player), 12.f, true, FLinearColor::White, TEXT("YOU"));
		// Which way they look: yaw 0 faces east (+X), and +Y runs down the map.
		const double Yaw = FMath::DegreesToRadians(State->PlayerYaw);
		Line(Out, Layer + 1, Geometry, At, At + FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw)) * 16.0, FLinearColor::White, 2.f);
	}
}

const Domain::Node* SFSSurveyMap::NodeAt(const FVector2D& Local, const FVector2D& Size) const
{
	if (!State || !State->HasSurvey())
	{
		return nullptr;
	}
	const double Reach = MarkerSize(State->View.Zoom) / 2.0 + 3.0;
	double Nearest = Reach * Reach;
	const Domain::Node* Picked = nullptr;
	for (size_t Index = 0; Index < State->Nodes.size(); ++Index)
	{
		if (!State->Shows(Index))
		{
			continue;
		}
		const FVector2D At = State->View.ToLocal(State->MapPointOf(State->Nodes[Index].Location), Size);
		const double Distance = FVector2D::DistSquared(At, Local);
		if (Distance <= Nearest)
		{
			Nearest = Distance;
			Picked = &State->Nodes[Index];
		}
	}
	return Picked;
}

void SFSSurveyMap::SelectAt(const FVector2D& Local, const FVector2D& Size)
{
	if (!State || !State->HasSurvey())
	{
		return;
	}
	// The nearest marker within reach, else the tile.
	const Domain::Node* Picked = NodeAt(Local, Size);
	const FVector2D MapPoint = Picked ? State->MapPointOf(Picked->Location) : State->View.ToMap(Local, Size);
	State->SelectedNode = Picked ? std::optional<Domain::NodeId>(Picked->Id) : std::nullopt;
	State->SelectedTile = State->Grid->TileAt(State->WorldPointOf(MapPoint));
}

void SFSSurveyMap::HoverAt(const FVector2D& Local, const FVector2D& Size)
{
	if (!State)
	{
		return;
	}
	const Domain::Node* Under = NodeAt(Local, Size);
	State->HoveredNode = Under ? std::optional<Domain::NodeId>(Under->Id) : std::nullopt;
	State->HoverAt = Local;
}

FReply SFSSurveyMap::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton && MouseEvent.GetEffectingButton() != EKeys::RightMouseButton)
	{
		return FReply::Unhandled();
	}
	PressedAt = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	LastAt = PressedAt;
	bDragging = false;
	return FReply::Handled().CaptureMouse(SharedThis(this));
}

FReply SFSSurveyMap::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!State)
	{
		return FReply::Unhandled();
	}
	const FVector2D Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	if (!HasMouseCapture())
	{
		HoverAt(Local, MyGeometry.GetLocalSize());
		return FReply::Unhandled();
	}
	bDragging = bDragging || FVector2D::Distance(Local, PressedAt) > DragThreshold;
	if (bDragging)
	{
		State->View.PanBy(Local - LastAt, MyGeometry.GetLocalSize());
		State->HoveredNode.reset();
	}
	LastAt = Local;
	return FReply::Handled();
}

void SFSSurveyMap::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	SLeafWidget::OnMouseLeave(MouseEvent);
	if (State)
	{
		State->HoveredNode.reset();
	}
}

FReply SFSSurveyMap::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	if (!bDragging && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		SelectAt(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()), MyGeometry.GetLocalSize());
	}
	bDragging = false;
	return FReply::Handled().ReleaseMouseCapture();
}

FReply SFSSurveyMap::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!State)
	{
		return FReply::Unhandled();
	}
	State->View.ZoomAt(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()), MyGeometry.GetLocalSize(),
	                   MouseEvent.GetWheelDelta() > 0.f ? 1.25 : 0.8);
	HoverAt(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()), MyGeometry.GetLocalSize());
	return FReply::Handled();
}

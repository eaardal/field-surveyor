#include "Presentation/SFSSurveyMap.h"

#include "Domain/Bearing.h"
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
	constexpr float RevealedTerrainShade = 0.4f;
	constexpr int32 UnchartedLinesPerTile = 4;
	constexpr float DragThreshold = 4.f; // pixels
	constexpr int32 ArmTrailLines = 14;
	constexpr double ArmTrailRadians = 0.6;
	constexpr double ArmLength = 1.5; // map units: past every corner from anywhere on the map
	// A claimed node is taken: its marker shows muted, with a check.
	constexpr float ClaimedOpacity = 0.45f;
	constexpr float CheckBadgeShare = 0.55f; // of the marker's size
	// A tile charted while the screen looks (Domain::ChartReveal): its raster lines, how far up the
	// tile the beam's trail reaches, how strongly the dark tile flashes as the tube warms and the
	// fresh picture glows, and a node's ping as the beam passes it.
	constexpr int32 RevealRasterLines = 18;
	constexpr float RevealRasterOpacity = 0.4f;
	constexpr int32 RevealTrailLines = 12;
	constexpr double RevealTrailShare = 0.14;
	constexpr float RevealWarmFlash = 0.1f;
	constexpr float RevealGlowOpacity = 0.22f;
	constexpr double PingSeconds = 0.6;
	constexpr float PingGrowth = 28.f; // pixels, across
	// The route: dots this long (and the gaps between them), the legs past the next one dimmer, and
	// a spot's ring.
	constexpr float RouteDash = 5.f;
	constexpr float RouteThickness = 3.f;
	constexpr float LaterLegOpacity = 0.55f;
	constexpr float SpotRing = 14.f;

	void Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& At,
	         const FVector2D& Size, const FSlateBrush* Brush, const FLinearColor& Tint)
	{
		FSlateDrawElement::MakeBox(Out, Layer,
		                           Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(At))),
		                           Brush, ESlateDrawEffect::None, Tint);
	}

	// A box of the size centred on the point, turned clockwise by the angle (a tile, when the map
	// turns with the player's heading).
	void TurnedBox(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& Centre,
	               const FVector2D& Size, double Degrees, const FSlateBrush* Brush, const FLinearColor& Tint)
	{
		FSlateDrawElement::MakeBox(Out, Layer,
		                           Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Centre - Size / 2.0)),
		                                                    FSlateRenderTransform(FQuat2f(FMath::DegreesToRadians(static_cast<float>(Degrees)))),
		                                                    FVector2f(0.5f, 0.5f)),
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

	// A find's marker: a square on its corner, the size of a node's across.
	void Diamond(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& Centre,
	             float Across, bool bFilled, const FLinearColor& Color)
	{
		const float Side = Across / UE_SQRT_2;
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.OutlineSettings.Color = FSlateColor(Color);
		Brush.OutlineSettings.Width = 2.f;
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.CornerRadii = FVector4(2.f, 2.f, 2.f, 2.f);
		TurnedBox(Out, Layer, Geometry, Centre, FVector2D(Side, Side), 45.0, &Brush, bFilled ? Color : FLinearColor::Transparent);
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
	SetTerrainGreen(InArgs._TerrainGreen);
	OnPlaceWaypoint = InArgs._OnPlaceWaypoint;
	OnRemoveWaypoint = InArgs._OnRemoveWaypoint;
	SetClipping(EWidgetClipping::ClipToBounds);
	Refresh(0.f);
}

float SFSSurveyMap::MarkerSize(double Zoom)
{
	return FMath::Clamp(21.f * FMath::Sqrt(static_cast<float>(Zoom)), 21.f, 45.f);
}

float SFSSurveyMap::WaypointRing(bool bNode, double Zoom)
{
	return bNode ? MarkerSize(Zoom) + 10.f : SpotRing;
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
	PaintSweeps(AllottedGeometry, OutDrawElements, LayerId + 7);
	PaintMarkers(AllottedGeometry, OutDrawElements, LayerId + 8);
	PaintRoute(AllottedGeometry, OutDrawElements, LayerId + 13);
	PaintOrientation(AllottedGeometry, OutDrawElements, LayerId + 17);
	return LayerId + 19;
}

void SFSSurveyMap::PaintTiles(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	const FFSMapView& View = State->View;
	const double Step = 1.0 / Domain::GridSize;
	const FVector2D TileSize(Step * View.Side(Size), Step * View.Side(Size));
	const FLinearColor Shade(TerrainBrightness, TerrainBrightness, TerrainBrightness, 1.f);
	const FLinearColor Tint = FMath::Lerp(FLinearColor::White, TerrainTint, TerrainGreen);
	const FLinearColor RevealedShade(RevealedTerrainShade, RevealedTerrainShade, RevealedTerrainShade, 1.f);
	auto At = [&](double MapX, double MapY) { return View.ToLocal(FVector2D(MapX, MapY), Size); };
	for (int32 Index = 0; Index < Domain::TileCount; ++Index)
	{
		const Domain::Tile Tile = *Domain::Tile::FromIndex(Index);
		const double West = Tile.Column() * Step;
		const double North = Tile.Row() * Step;
		const FVector2D Middle = At(West + Step / 2.0, North + Step / 2.0);
		const bool bCharted = State->Charted.IsCharted(Tile);
		const FSlateBrush* Terrain = FSMapImage::TileBrush(Tile);
		// A tile charted while the screen looks shows as it was, under the beam drawing it anew.
		const std::optional<Domain::ChartReveal> Reveal = bCharted ? State->RevealOf(Tile) : std::nullopt;
		if (Reveal)
		{
			PaintReveal(Geometry, Out, Layer + 3, Tile, *Reveal, Tint * Shade);
		}
		if (bCharted && !Reveal)
		{
			TurnedBox(Out, Layer, Geometry, Middle, TileSize, -View.Heading, Terrain ? Terrain : FSUiStyle::Fill(),
			          Terrain ? Tint * Shade : FSUiStyle::Panel);
		}
		else
		{
			// The game's own map, dimmer, as far as the player has uncovered it; the fog of war
			// over the rest. Without the game's fog of war, the dark of an uncharted tile.
			const FSlateBrush* Fog = State->RevealedFog(Tile);
			if (Terrain && Fog)
			{
				TurnedBox(Out, Layer, Geometry, Middle, TileSize, -View.Heading, Terrain, Tint * RevealedShade * Shade);
				TurnedBox(Out, Layer + 1, Geometry, Middle, TileSize, -View.Heading, Fog, FLinearColor::White);
			}
			else
			{
				TurnedBox(Out, Layer, Geometry, Middle, TileSize, -View.Heading, FSUiStyle::Fill(), FSUiStyle::Uncharted);
			}
			// The CRT grid: finer lines inside the tile.
			for (int32 Rule = 1; Rule < UnchartedLinesPerTile; ++Rule)
			{
				const double Along = Step * Rule / UnchartedLinesPerTile;
				const FLinearColor Fine = FSUiStyle::Faint * FLinearColor(1.f, 1.f, 1.f, 0.4f);
				Line(Out, Layer + 2, Geometry, At(West + Along, North), At(West + Along, North + Step), Fine);
				Line(Out, Layer + 2, Geometry, At(West, North + Along), At(West + Step, North + Along), Fine);
			}
		}
		Label(Out, Layer + 5, Geometry, At(West, North) + FVector2D(4.0, 3.0), FSResourceInfo::TileName(Tile),
		      bCharted && (!Reveal || Reveal->Scanned() >= 1.0) ? FSUiStyle::Selection : FSUiStyle::Dim);
	}
	// The grid between tiles.
	for (int32 Rule = 0; Rule <= Domain::GridSize; ++Rule)
	{
		const double Along = Rule * Step;
		Line(Out, Layer + 5, Geometry, At(Along, 0.0), At(Along, 1.0), FSUiStyle::Faint * FLinearColor(1.f, 1.f, 1.f, 2.f));
		Line(Out, Layer + 5, Geometry, At(0.0, Along), At(1.0, Along), FSUiStyle::Faint * FLinearColor(1.f, 1.f, 1.f, 2.f));
	}
	if (State->SelectedTile)
	{
		const Domain::Tile Tile = *State->SelectedTile;
		const double West = Tile.Column() * Step;
		const double North = Tile.Row() * Step;
		TArray<FVector2f> Outline{FVector2f(At(West, North)), FVector2f(At(West + Step, North)), FVector2f(At(West + Step, North + Step)),
		                          FVector2f(At(West, North + Step)), FVector2f(At(West, North))};
		FSlateDrawElement::MakeLines(Out, Layer + 5, Geometry.ToPaintGeometry(), Outline, ESlateDrawEffect::None, FSUiStyle::Selection,
		                             true, 2.f);
	}
}

void SFSSurveyMap::PaintReveal(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer, Domain::Tile Tile,
                               const Domain::ChartReveal& Reveal, const FLinearColor& ChartedTint) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	const FFSMapView& View = State->View;
	const double Step = 1.0 / Domain::GridSize;
	const double Side = Step * View.Side(Size);
	const double West = Tile.Column() * Step;
	const double North = Tile.Row() * Step;
	auto At = [&](double MapX, double MapY) { return View.ToLocal(FVector2D(MapX, MapY), Size); };
	// Across the tile, this share of the way down it.
	auto Row = [&](double Down, const FLinearColor& Color, float Thickness)
	{
		Line(Out, Layer + 1, Geometry, At(West, North + Step * Down), At(West + Step, North + Step * Down), Color, Thickness);
	};
	const double Scanned = Reveal.Scanned();
	const bool bBeamRunning = Scanned > 0.0 && Scanned < 1.0;

	// The charted map, as far down as the beam has drawn it.
	if (Scanned > 0.0)
	{
		const FSlateBrush* Terrain = FSMapImage::TileBrush(Tile);
		FSlateBrush Drawn = Terrain ? *Terrain : *FSUiStyle::Fill();
		if (Terrain)
		{
			const FBox2f Whole = Terrain->GetUVRegion();
			Drawn.SetUVRegion(FBox2f(Whole.Min, FVector2f(Whole.Max.X, Whole.Min.Y + (Whole.Max.Y - Whole.Min.Y) * static_cast<float>(Scanned))));
		}
		TurnedBox(Out, Layer, Geometry, At(West + Step / 2.0, North + Step * Scanned / 2.0), FVector2D(Side, Side * Scanned),
		          -View.Heading, &Drawn, Terrain ? ChartedTint : FSUiStyle::Panel);
		// Its raster lines, which fade as the picture settles.
		const float Raster = RevealRasterOpacity * static_cast<float>(bBeamRunning ? 1.0 : Reveal.Glow());
		for (int32 Each = 0; Each < RevealRasterLines && Raster > 0.f; ++Each)
		{
			const double Down = (Each + 0.5) / RevealRasterLines;
			if (Down < Scanned)
			{
				Row(Down, FSUiStyle::Screen.CopyWithNewOpacity(Raster), 1.f);
			}
		}
	}
	// As the tube warms, the dark tile flashes with the outline.
	if (Scanned <= 0.0 && Reveal.Outline() > 0.0)
	{
		TurnedBox(Out, Layer, Geometry, At(West + Step / 2.0, North + Step / 2.0), FVector2D(Side, Side), -View.Heading,
		          FSUiStyle::Fill(), FSUiStyle::Phosphor.CopyWithNewOpacity(RevealWarmFlash));
	}
	// The beam, and the trail of phosphor it has just lit, fading up the tile.
	if (bBeamRunning)
	{
		for (int32 Trail = RevealTrailLines; Trail >= 1; --Trail)
		{
			const double Down = Scanned - RevealTrailShare * Trail / RevealTrailLines;
			if (Down > 0.0)
			{
				const float Fade = 1.f - static_cast<float>(Trail) / (RevealTrailLines + 1);
				Row(Down, FSUiStyle::Phosphor.CopyWithNewOpacity(0.32f * Fade * Fade), 3.f);
			}
		}
		Row(Scanned, FSUiStyle::Phosphor.CopyWithNewOpacity(0.35f), 7.f);
		Row(Scanned, FSUiStyle::Selection, 2.f);
	}
	// The fresh picture glows, then settles.
	if (const float Glow = static_cast<float>(Reveal.Glow()); Glow > 0.f)
	{
		TurnedBox(Out, Layer + 1, Geometry, At(West + Step / 2.0, North + Step / 2.0), FVector2D(Side, Side), -View.Heading,
		          FSUiStyle::Fill(), FSUiStyle::Phosphor.CopyWithNewOpacity(RevealGlowOpacity * Glow));
	}
	// The outline: flickering, then lit while the beam draws, fading with the glow.
	if (const float Outline = static_cast<float>(Reveal.Outline()); Outline > 0.f)
	{
		TArray<FVector2f> Edge{FVector2f(At(West, North)), FVector2f(At(West + Step, North)), FVector2f(At(West + Step, North + Step)),
		                       FVector2f(At(West, North + Step)), FVector2f(At(West, North))};
		FSlateDrawElement::MakeLines(Out, Layer + 1, Geometry.ToPaintGeometry(), Edge, ESlateDrawEffect::None,
		                             FSUiStyle::Phosphor.CopyWithNewOpacity(Outline), true, 2.f);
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
		float Brightness = static_cast<float>(State->Visibility[Index].Brightness);
		const FVector2D MapPoint = State->MapPointOf(Node.Location);
		const FVector2D At = State->View.ToLocal(MapPoint, Size) - MarkerBox / 2.0;
		// On a tile being charted, a node its charting shows waits for the beam, and pings as it passes.
		std::optional<double> SincePing;
		if (State->Visibility[Index].Reason == Domain::MarkerReason::Charted)
		{
			const std::optional<Domain::Tile> Tile = State->Grid->TileAt(Node.Location);
			if (const std::optional<Domain::ChartReveal> Reveal = Tile ? State->RevealOf(*Tile) : std::nullopt)
			{
				const double Step = 1.0 / Domain::GridSize;
				SincePing = Reveal->SinceBeamPassed((MapPoint.Y - Tile->Row() * Step) / Step);
				if (!SincePing)
				{
					// Until the beam reaches it, as it showed before the charting: seen, a blip, or not at all.
					const Domain::MarkerVisibility Before = Domain::VisibilityOf(Node, *State->Grid, Domain::ChartedTiles(),
					                                                             State->Scannable, State->Sweeps, State->NowSeconds);
					if (!Before.IsVisible())
					{
						continue;
					}
					Brightness = static_cast<float>(Before.Brightness);
				}
			}
		}
		const bool bRound = Node.Kind != Domain::NodeKind::ResourceWell;
		const bool bFind = Domain::IsFind(Node.Kind);
		// A claimed node (a looted crash site) is muted, and carries a check.
		const float Opacity = Brightness * (Node.Claimed ? ClaimedOpacity : 1.f);
		FLinearColor Color = bFind ? FSUiStyle::Find : FSResourceInfo::PurityColor(Node.Purity);
		Color.A *= Opacity;
		FLinearColor Backing = FSUiStyle::Screen;
		Backing.A *= Brightness;

		// Wells square, finds on their corner, the rest round.
		if (bFind)
		{
			const FVector2D Centre = At + MarkerBox / 2.0;
			Diamond(Out, Layer, Geometry, Centre, Marker + 4.f, true, Backing);
			Diamond(Out, Layer + 1, Geometry, Centre, Marker + 4.f, false, Color);
		}
		else
		{
			Shape(Out, Layer, Geometry, At, MarkerBox, true, bRound, Backing);
			Shape(Out, Layer + 1, Geometry, At, MarkerBox, false, bRound, Color);
		}
		if (const FSlateBrush* Icon = FSResourceInfo::Icon(Node.Resource))
		{
			const FVector2D IconBox = MarkerBox * (bFind ? 0.6 : 0.7);
			Box(Out, Layer + 2, Geometry, At + (MarkerBox - IconBox) / 2.0, IconBox, Icon, FLinearColor(1.f, 1.f, 1.f, Opacity));
		}
		if (SincePing && *SincePing < PingSeconds)
		{
			const float Age = static_cast<float>(*SincePing / PingSeconds);
			const FVector2D Ring = MarkerBox + FVector2D(6.f + PingGrowth * Age, 6.f + PingGrowth * Age);
			Shape(Out, Layer + 4, Geometry, At + (MarkerBox - Ring) / 2.0, Ring, false, true,
			      FSUiStyle::Selection.CopyWithNewOpacity((1.f - Age) * (1.f - Age)));
		}
		if (Node.Claimed)
		{
			const float Badge = Marker * CheckBadgeShare;
			CheckBadge(Out, Layer + 3, Geometry, At + MarkerBox - FVector2D(Badge * 0.8, Badge * 0.8), Badge, Brightness);
		}
		if (State->SelectedNode && *State->SelectedNode == Node.Id)
		{
			const FVector2D Ring = MarkerBox + FVector2D(8.0, 8.0);
			if (bFind)
			{
				Diamond(Out, Layer + 3, Geometry, At + MarkerBox / 2.0, Marker + 14.f, false, FSUiStyle::Selection);
			}
			else
			{
				Shape(Out, Layer + 3, Geometry, At - FVector2D(4.0, 4.0), Ring, false, bRound, FSUiStyle::Selection);
			}
		}
	}
}

void SFSSurveyMap::PaintRoute(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const
{
	const Domain::Route& Route = State->Route;
	if (Route.IsEmpty())
	{
		return;
	}
	const FVector2D Size = Geometry.GetLocalSize();
	auto Local = [&](const Domain::WorldPoint& Point) { return FVector2f(State->View.ToLocal(State->MapPointOf(Point), Size)); };
	// A dotted line from the player to the next waypoint, then on, dimmer, through the rest. Each
	// dash lies on a darker, wider one, so that it reads on bright terrain as on dark.
	auto Dashes = [&](TArray<FVector2f> Points, float Opacity)
	{
		FSlateDrawElement::MakeDashedLines(Out, Layer, Geometry.ToPaintGeometry(), TArray<FVector2f>(Points), ESlateDrawEffect::None,
		                                   FSUiStyle::Screen.CopyWithNewOpacity(0.85f * Opacity), RouteThickness + 3.f, RouteDash);
		FSlateDrawElement::MakeDashedLines(Out, Layer + 1, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None,
		                                   FSUiStyle::Selection.CopyWithNewOpacity(Opacity), RouteThickness, RouteDash);
	};
	const std::vector<Domain::Waypoint>& Waypoints = Route.Waypoints();
	if (State->Player)
	{
		Dashes({Local(*State->Player), Local(Waypoints[0].At)}, 1.f);
	}
	if (Waypoints.size() > 1)
	{
		TArray<FVector2f> Later;
		for (const Domain::Waypoint& Waypoint : Waypoints)
		{
			Later.Add(Local(Waypoint.At));
		}
		Dashes(MoveTemp(Later), LaterLegOpacity);
	}
	// Each waypoint: a ring round its node's marker, or round the spot, and its number in order on
	// a dark tag above and to the left, clear of the marker's own label on the right.
	for (size_t Index = 0; Index < Waypoints.size(); ++Index)
	{
		const FVector2D At(Local(Waypoints[Index].At));
		const float Side = WaypointRing(Waypoints[Index].IsNode(), State->View.Zoom);
		const FLinearColor Color = Index == 0 ? FSUiStyle::Selection : FSUiStyle::Selection.CopyWithNewOpacity(0.8f);
		const FVector2D Box(Side, Side);
		if (!Waypoints[Index].IsNode())
		{
			Shape(Out, Layer + 2, Geometry, At - Box / 2.0, Box, true, true, FSUiStyle::Screen);
		}
		Shape(Out, Layer + 2, Geometry, At - Box / 2.0, Box, false, true, Color);
		const FString Number = FString::FromInt(static_cast<int32>(Index) + 1);
		const FVector2D TagBox(Number.Len() * 7.0 + 8.0, 16.0);
		const FVector2D TagAt = At + FVector2D(-Side / 2.0 - TagBox.X + 2.0, -Side / 2.0 - TagBox.Y + 2.0);
		Shape(Out, Layer + 2, Geometry, TagAt, TagBox, true, false, FSUiStyle::Screen.CopyWithNewOpacity(0.9f));
		Shape(Out, Layer + 2, Geometry, TagAt, TagBox, false, false, Color);
		Label(Out, Layer + 3, Geometry, TagAt + FVector2D(4.0, 0.0), Number, Color, 10);
	}
}

std::optional<int32> SFSSurveyMap::WaypointAt(const FVector2D& Local, const FVector2D& Size) const
{
	if (!State || !State->HasSurvey() || State->Route.IsEmpty())
	{
		return std::nullopt;
	}
	// Within a marker's reach of the cursor, measured on the ground.
	const double ReachPixels = MarkerSize(State->View.Zoom) / 2.0 + 6.0;
	const Domain::WorldPoint Under = State->WorldPointOf(State->View.ToMap(Local, Size));
	const double ReachCm = Domain::DistanceCm(Under, State->WorldPointOf(State->View.ToMap(Local + FVector2D(ReachPixels, 0.0), Size)));
	const std::optional<size_t> Near = State->Route.WaypointNear(Under, ReachCm);
	return Near ? std::optional<int32>(static_cast<int32>(*Near)) : std::nullopt;
}

void SFSSurveyMap::ClickAt(const FVector2D& Local, const FVector2D& Size)
{
	if (!OnPlaceWaypoint.IsBound())
	{
		SelectAt(Local, Size);
		return;
	}
	if (!State || !State->HasSurvey())
	{
		return;
	}
	// A waypoint at the node under the cursor, else at the spot.
	if (const Domain::Node* Picked = NodeAt(Local, Size))
	{
		OnPlaceWaypoint.Execute(Domain::Waypoint{Picked->Location, Picked->Id});
		return;
	}
	OnPlaceWaypoint.Execute(Domain::Waypoint{State->WorldPointOf(State->View.ToMap(Local, Size)), Domain::NodeId{}});
}

void SFSSurveyMap::RightClickAt(const FVector2D& Local, const FVector2D& Size)
{
	if (const std::optional<int32> Index = OnRemoveWaypoint.IsBound() ? WaypointAt(Local, Size) : std::nullopt)
	{
		OnRemoveWaypoint.Execute(*Index);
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
		Line(Out, Layer + 1, Geometry, At, At + State->View.ToLocalDirection(FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw))) * 16.0,
		     FLinearColor::White, 2.f);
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
		ClickAt(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()), MyGeometry.GetLocalSize());
	}
	else if (!bDragging && MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		RightClickAt(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()), MyGeometry.GetLocalSize());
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

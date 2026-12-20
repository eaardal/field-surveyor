#include "Presentation/FSTabletLiveScreen.h"

#include "Engine/TextureRenderTarget2D.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSUiStyle.h"
#include "Presentation/SFSSurveyMap.h"
#include "Presentation/SFSTabletScope.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"

const FIntPoint FFSTabletLiveScreen::Size(512, 512);

FieldSurveyor::Domain::ArrivalReach FFSTabletLiveScreen::ArrivalReach(const FieldSurveyor::Domain::SurveyGrid& Grid)
{
	FFSMapView Held;
	Held.Zoom = FFSMapView::HandZoom;
	// The map is drawn square, its side across the screen's pixels at the hand's zoom.
	const FieldSurveyor::Domain::WorldBounds& Bounds = Grid.Bounds();
	const double MapCm = ((Bounds.Max.X - Bounds.Min.X) + (Bounds.Max.Y - Bounds.Min.Y)) / 2.0;
	const double CmPerPixel = MapCm / Held.Side(FVector2D(Size));
	return {SFSSurveyMap::WaypointRing(true, Held.Zoom) * CmPerPixel, SFSSurveyMap::WaypointRing(false, Held.Zoom) * CmPerPixel};
}

namespace
{
	// The game's map image is drawn dark, under a third as bright as on the station's screen: the
	// grid, markers and labels read over it. As bright as there, on the lit glass, the whole glass
	// glowed mint and hid them (2026-12-09). A fifth as bright, the map read grey on that glass; on
	// the display (AFSSurveyTablet) it shows in its own colours (2026-12-20).
	constexpr float HandTerrainBrightness = 0.3f;
	// The station's green over the whole glass, map and glow, read as a green cast (2026-12-20).
	TAutoConsoleVariable<float> CVarTabletScreenGreen(
		TEXT("FS.TabletScreenGreen"), 0.35f,
		TEXT("How green the Survey Tablet's screen is: 0 the map in its own colours, 1 the station's green; 0.35 by default."),
		ECVF_Default);
	// The whole picture, and so the glow it masks: read as too bright in the hand (2026-12-20).
	TAutoConsoleVariable<float> CVarTabletScreenBrightness(
		TEXT("FS.TabletScreenBrightness"), 0.8f,
		TEXT("How bright the Survey Tablet's screen is: 1 as drawn, less dimmer; 0.8 by default."), ECVF_Default);
}

float FFSTabletLiveScreen::Brightness()
{
	return FMath::Clamp(CVarTabletScreenBrightness.GetValueOnGameThread(), 0.f, 1.f);
}

float FFSTabletLiveScreen::Green()
{
	return FMath::Clamp(CVarTabletScreenGreen.GetValueOnGameThread(), 0.f, 1.f);
}

FFSTabletLiveScreen::FFSTabletLiveScreen(const UObject* WorldContext)
{
	State = MakeShared<FFSMapState>(false);
	Root = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SAssignNew(Map, SFSSurveyMap)
				.State(State)
				.WorldContext(WorldContext)
				.TerrainBrightness(HandTerrainBrightness)
				.TerrainGreen(Green())
		]
		+ SOverlay::Slot()
		[
			SAssignNew(Scope, SFSTabletScope).State(State)
		]
		// Dims it all evenly, read each draw so it can be tuned from the console.
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FSUiStyle::Fill())
			.ColorAndOpacity_Lambda([]() { return FLinearColor(0.f, 0.f, 0.f, 1.f - Brightness()); })
		];
	State->CentreOnPlayer(FFSMapView::HandZoom, true);
	if (FApp::CanEverRender() && FSlateApplication::IsInitialized())
	{
		// Drawn gamma corrected into an sRGB target, as the screenshots are: the material reads it as
		// the picture's colours.
		Renderer = MakeUnique<FWidgetRenderer>(true, true);
		RenderTarget.Reset(FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, false));
	}
}

FFSTabletLiveScreen::~FFSTabletLiveScreen() = default;

void FFSTabletLiveScreen::Draw(float DeltaSeconds, const FieldSurveyor::Domain::Route& Route)
{
	// Read each time, so it can be tuned from the console while holding the tablet.
	Map->SetTerrainGreen(Green());
	Map->Refresh(DeltaSeconds);
	State->Route = Route;
	State->CentreOnPlayer(FFSMapView::HandZoom, true);
	if (Renderer && RenderTarget)
	{
		Renderer->DrawWidget(RenderTarget.Get(), Root.ToSharedRef(), FVector2D(Size), DeltaSeconds);
	}
}

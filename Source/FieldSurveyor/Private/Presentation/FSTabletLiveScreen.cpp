#include "Presentation/FSTabletLiveScreen.h"

#include "Engine/TextureRenderTarget2D.h"
#include "Misc/App.h"
#include "Presentation/FSMapState.h"
#include "Presentation/SFSCrtOverlay.h"
#include "Presentation/SFSSurveyMap.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SOverlay.h"

const FIntPoint FFSTabletLiveScreen::Size(512, 512);

namespace
{
	// The glass glows with what is drawn on it (AFSSurveyTablet), so the game's map image is drawn
	// dark, a fifth as bright as on the station's screen: the grid, markers and labels read over it.
	// As bright as there, the whole glass glowed mint and hid them (2026-12-09).
	constexpr float HandTerrainBrightness = 0.2f;
}

FFSTabletLiveScreen::FFSTabletLiveScreen(const UObject* WorldContext)
{
	State = MakeShared<FFSMapState>(false);
	Root = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SAssignNew(Map, SFSSurveyMap).State(State).WorldContext(WorldContext).TerrainBrightness(HandTerrainBrightness)
		]
		+ SOverlay::Slot()
		[
			SNew(SFSCrtOverlay).Scope(true)
		];
	State->CentreOnPlayer(FFSMapView::HandZoom);
	if (FApp::CanEverRender() && FSlateApplication::IsInitialized())
	{
		// Drawn gamma corrected into an sRGB target, as the screenshots are: the material reads it as
		// the picture's colours.
		Renderer = MakeUnique<FWidgetRenderer>(true, true);
		RenderTarget.Reset(FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, false));
	}
}

FFSTabletLiveScreen::~FFSTabletLiveScreen() = default;

void FFSTabletLiveScreen::Draw(float DeltaSeconds)
{
	Map->Refresh(DeltaSeconds);
	State->CentreOnPlayer(FFSMapView::HandZoom);
	if (Renderer && RenderTarget)
	{
		Renderer->DrawWidget(RenderTarget.Get(), Root.ToSharedRef(), FVector2D(Size), DeltaSeconds);
	}
}

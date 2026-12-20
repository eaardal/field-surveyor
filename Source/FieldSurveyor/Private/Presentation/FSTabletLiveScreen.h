#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

#include "Domain/Route.h"
#include "Domain/SurveyGrid.h"

class FFSMapState;
class FWidgetRenderer;
class SWidget;
class UTextureRenderTarget2D;

// The Survey Tablet's screen as it is held: the Survey Map round the player, who stays in the
// middle, turned so that the way they face is up, drawn into a square texture whose middle circle
// the tablet's round glass shows (AFSSurveyTablet). Over it is a scope with the compass round the
// edge (SFSTabletScope), and the tablet's route as a dotted line. It is the map the tablet opens,
// at the same zoom.
class FFSTabletLiveScreen
{
public:
	// The picture's pixels: the screen's own texture's (Scripts/Art/fs_atlas.py, TABLET_SCREEN).
	static const FIntPoint Size;

	// How near the holder must come to reach a waypoint: twice the size of its ring on this screen,
	// so a radius as wide as the ring, measured on the ground at the screen's zoom.
	static FieldSurveyor::Domain::ArrivalReach ArrivalReach(const FieldSurveyor::Domain::SurveyGrid& Grid);
	// How green the glass is, as FS.TabletScreenGreen says: 0 the map image in its own colours and a
	// white glow, 1 both in the station screen's green.
	static float Green();
	// How bright the glass's picture is, as FS.TabletScreenBrightness says: 1 as drawn, less dimmer.
	static float Brightness();

	// WorldContext finds the survey and the player: the player controller.
	explicit FFSTabletLiveScreen(const UObject* WorldContext);
	~FFSTabletLiveScreen();

	// The picture; null where nothing can be drawn (a server, or a run without a renderer).
	UTextureRenderTarget2D* Target() const { return RenderTarget.Get(); }
	// Reads the survey, moves the view onto the player, turns it with them and draws it again,
	// with the tablet's route.
	void Draw(float DeltaSeconds, const FieldSurveyor::Domain::Route& Route = FieldSurveyor::Domain::Route());

	TSharedPtr<FFSMapState> MapState() const { return State; }
	// What it draws, for pictures of it.
	TSharedRef<SWidget> Widget() const { return Root.ToSharedRef(); }
	// The scope over the map, for specs.
	TSharedPtr<class SFSTabletScope> ScopeWidget() const { return Scope; }

private:
	TSharedPtr<FFSMapState> State;
	TSharedPtr<class SFSSurveyMap> Map;
	TSharedPtr<class SFSTabletScope> Scope;
	TSharedPtr<SWidget> Root;
	TUniquePtr<FWidgetRenderer> Renderer;
	TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget;
};

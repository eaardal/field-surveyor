#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class FFSMapState;
class FWidgetRenderer;
class SWidget;
class UTextureRenderTarget2D;

// The Survey Tablet's screen as it is held: the Survey Map round the player, who stays in the
// middle, drawn into a square texture whose middle circle the tablet's round glass shows
// (AFSSurveyTablet), under a scope's range rings. It is the map the tablet opens, at the same zoom.
class FFSTabletLiveScreen
{
public:
	// The picture's pixels: the screen's own texture's (Scripts/Art/fs_atlas.py, TABLET_SCREEN).
	static const FIntPoint Size;

	// WorldContext finds the survey and the player: the player controller.
	explicit FFSTabletLiveScreen(const UObject* WorldContext);
	~FFSTabletLiveScreen();

	// The picture; null where nothing can be drawn (a server, or a run without a renderer).
	UTextureRenderTarget2D* Target() const { return RenderTarget.Get(); }
	// Reads the survey, moves the view onto the player and draws it again.
	void Draw(float DeltaSeconds);

	TSharedPtr<FFSMapState> MapState() const { return State; }
	// What it draws, for pictures of it.
	TSharedRef<SWidget> Widget() const { return Root.ToSharedRef(); }

private:
	TSharedPtr<FFSMapState> State;
	TSharedPtr<class SFSSurveyMap> Map;
	TSharedPtr<SWidget> Root;
	TUniquePtr<FWidgetRenderer> Renderer;
	TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget;
};

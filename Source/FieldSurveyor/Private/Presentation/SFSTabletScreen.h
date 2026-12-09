#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class AFSSurveyTablet;
class APlayerController;
class FFSMapState;
class SFSRoutePanel;
class SFSSurveyMap;

// The Survey Tablet's screen, behind the CRT tube: the map's filters and counts, the Survey Map
// with only charted tiles (no sweep arms or blips), and the tablet's route. A click on the map adds
// a waypoint to the route, at a node or any spot, and a right-click on one removes it. Nothing on it
// changes the survey.
class SFSTabletScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSTabletScreen) : _Player(nullptr), _WorldContext(nullptr), _Tablet(nullptr) {}
		SLATE_ARGUMENT(APlayerController*, Player)
		// Where there is no player (specs): what finds the survey.
		SLATE_ARGUMENT(const UObject*, WorldContext)
		// The tablet that opened it, which keeps the route; without one, no route.
		SLATE_ARGUMENT(AFSSurveyTablet*, Tablet)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	TSharedPtr<FFSMapState> MapState() const { return State; }
	TSharedPtr<SFSSurveyMap> Map() const { return MapWidget; }
	TSharedPtr<SFSRoutePanel> RoutePanel() const { return Route; }
	// Reads the tablet's route again (the screen does this as it ticks).
	void ReadRoute();

private:
	TSharedPtr<FFSMapState> State;
	TSharedPtr<SFSSurveyMap> MapWidget;
	TSharedPtr<SFSRoutePanel> Route;
	TWeakObjectPtr<AFSSurveyTablet> Tablet;
};

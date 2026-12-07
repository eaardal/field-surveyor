#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class APlayerController;
class FFSMapState;
class SFSSurveyMap;

// The Survey Tablet's screen, behind the CRT tube: the map's filters and counts, the Survey Map
// with only charted tiles (no sweep arms or blips), and what is selected. Nothing on it changes
// the survey.
class SFSTabletScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSTabletScreen) : _Player(nullptr), _WorldContext(nullptr) {}
		SLATE_ARGUMENT(APlayerController*, Player)
		// Where there is no player (specs): what finds the survey.
		SLATE_ARGUMENT(const UObject*, WorldContext)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	TSharedPtr<FFSMapState> MapState() const { return State; }
	TSharedPtr<SFSSurveyMap> Map() const { return MapWidget; }

private:
	TSharedPtr<FFSMapState> State;
	TSharedPtr<SFSSurveyMap> MapWidget;
};

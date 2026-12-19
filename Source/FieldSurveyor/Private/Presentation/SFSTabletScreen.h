#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "Application/Purse.h"
#include "Application/StationCommands.h"

class AFSSurveyTablet;
class APlayerController;
class FFSMapState;
class SBox;
class SFSPaymentDialog;
class SFSRoutePanel;
class SFSSurveyMap;

// The Survey Tablet's screen, behind the CRT tube: the map's filters and counts, the Survey Map
// with only charted tiles, and the tablet's route. A click on the map adds a waypoint to the route,
// at a node or any spot, and a right-click on one removes it. With Remote Sweep it also sweeps,
// through the Survey Station AFSSurveyStation::CheckTabletSweep picks, and shows the sweeps' arms
// and blips; the player pays the Power Shard, as at a station.
class SFSTabletScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSTabletScreen) : _Player(nullptr), _WorldContext(nullptr), _Tablet(nullptr) {}
		SLATE_ARGUMENT(APlayerController*, Player)
		// Where there is no player (specs): what finds the survey.
		SLATE_ARGUMENT(const UObject*, WorldContext)
		// The tablet that opened it, which keeps the route; without one, no route.
		SLATE_ARGUMENT(AFSSurveyTablet*, Tablet)
		// What the player carries; by default their character's inventory. Specs give counts.
		SLATE_ARGUMENT(TSharedPtr<FieldSurveyor::Application::Purse>, Purse)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	TSharedPtr<FFSMapState> MapState() const { return State; }
	TSharedPtr<SFSSurveyMap> Map() const { return MapWidget; }
	TSharedPtr<SFSRoutePanel> RoutePanel() const { return Route; }
	// Reads the tablet's route again (the screen does this as it ticks).
	void ReadRoute();

	// Remote Sweep: what a sweep would get now, through which station, and the payment dialog.
	FieldSurveyor::Application::SweepResult CheckSweep() const;
	FText SweepText() const;
	bool CanOpenSweep() const;
	void OpenSweepPayment();
	void ClosePayment();
	TSharedPtr<SFSPaymentDialog> Payment() const { return PaymentDialog; }
	int32 CarriedPowerShards() const;

private:
	TWeakObjectPtr<APlayerController> Player;
	TWeakObjectPtr<const UObject> WorldContext;
	TSharedPtr<FieldSurveyor::Application::Purse> PurseOverride;
	TSharedPtr<SBox> PaymentHost;
	TSharedPtr<SFSPaymentDialog> PaymentDialog;
	TSharedPtr<FFSMapState> State;
	TSharedPtr<SFSSurveyMap> MapWidget;
	TSharedPtr<SFSRoutePanel> Route;
	TWeakObjectPtr<AFSSurveyTablet> Tablet;
};

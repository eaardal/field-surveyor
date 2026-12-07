#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "Application/Purse.h"
#include "Application/StationCommands.h"

class AFSSurveyStation;
class APlayerController;
class FFSMapState;
class SBox;
class SFSPaymentDialog;
class SFSPrintChooser;
class SFSSurveyMap;

// The Survey Station's screen, behind the CRT tube (SFSCrtOverlay): the map's filters and counts
// on the left, the Survey Map in the middle, and on the right the station: uplink and power, what
// is selected, the sweep, and charting the selected tile, then the Flowsheet when Field Architect is
// installed. Sweep and Chart open a payment dialog (SFSPaymentDialog) over the screen; the player
// pays from what they carry. Insert print opens the chooser of the prints they carry
// (SFSPrintChooser). Without power the screen is off: it says so, and shows nothing else.
class SFSSurveyScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSSurveyScreen) : _Player(nullptr) {}
		SLATE_ATTRIBUTE(AFSSurveyStation*, Station)
		SLATE_ARGUMENT(APlayerController*, Player)
		// What the player carries; by default their character's inventory. Specs give counts.
		SLATE_ARGUMENT(TSharedPtr<FieldSurveyor::Application::Purse>, Purse)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	TSharedPtr<FFSMapState> MapState() const { return State; }
	TSharedPtr<SFSSurveyMap> Map() const { return MapWidget; }

	// What the buttons would get now, paid from what the player carries, and why they are off.
	FieldSurveyor::Application::SweepResult CheckSweep() const;
	std::optional<FieldSurveyor::Application::ChartResult> CheckChart() const;
	FText SweepText() const;
	FText ChartText() const;
	// The Sweep and Chart buttons open the payment dialog when nothing but payment is missing.
	bool CanOpenSweep() const;
	bool CanOpenChart() const;

	// The payment dialog, for the chosen resources or the selected tile.
	void OpenSweepPayment();
	void OpenChartPayment();
	void ClosePayment();
	TSharedPtr<SFSPaymentDialog> Payment() const { return PaymentDialog; }

	// Insert print: the chooser of the Flowsheet Prints the player carries.
	void OpenPrintChooser();
	TSharedPtr<SFSPrintChooser> PrintChooser() const { return PrintChooserDialog; }

	int32 CarriedCoupons() const;
	// What charting the next tile costs, and the most a tile costs.
	int32 TilePrice() const;
	int32 MostTilePrice() const;
	int32 CarriedPowerShards() const;

	// Whether the station has power: without it, the screen is off.
	bool IsPowered() const;

private:
	TSharedRef<SWidget> MakeOffScreen();
	TSharedRef<SWidget> MakeStatusPanel();
	TSharedRef<SWidget> MakeLeftCreditPanel();
	TSharedRef<SWidget> MakeSweepPanel();
	TSharedRef<SWidget> MakeChartPanel();
	TSharedRef<SWidget> MakeSweepRow(const FieldSurveyor::Domain::ResourceId& Resource);

	FText UplinkText() const;
	FSlateColor UplinkColor() const;
	FText PowerText() const;
	FSlateColor PowerColor() const;
	void ShowPayment(const TSharedRef<SFSPaymentDialog>& Dialog);
	void ShowDialog(const TSharedRef<SWidget>& Dialog);

	TAttribute<AFSSurveyStation*> Station;
	TWeakObjectPtr<APlayerController> Player;
	FSimpleDelegate OnClose;

	TSharedPtr<FieldSurveyor::Application::Purse> PurseOverride;
	TSharedPtr<FFSMapState> State;
	TSharedPtr<SFSSurveyMap> MapWidget;
	TSharedPtr<SBox> PaymentHost;
	TSharedPtr<SFSPaymentDialog> PaymentDialog;
	TSharedPtr<SFSPrintChooser> PrintChooserDialog;
};

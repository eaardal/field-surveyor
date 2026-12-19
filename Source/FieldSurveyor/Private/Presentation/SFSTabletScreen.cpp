#include "Presentation/SFSTabletScreen.h"

#include "GameFramework/PlayerController.h"
#include "GameObjects/FSSurveyStation.h"
#include "GameObjects/FSSurveyTablet.h"
#include "Infrastructure/FSInventoryPurse.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSUiStyle.h"
#include "Presentation/FSUiWidgets.h"
#include "Presentation/SFSCrtOverlay.h"
#include "Presentation/SFSMapPanels.h"
#include "Presentation/SFSNodeTooltip.h"
#include "Presentation/SFSPaymentDialog.h"
#include "Presentation/SFSSurveyMap.h"
#include "Survey/FSStationRequests.h"

#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

void SFSTabletScreen::Construct(const FArguments& InArgs)
{
	State = MakeShared<FFSMapState>(false);
	Tablet = InArgs._Tablet;
	Player = InArgs._Player;
	WorldContext = InArgs._Player ? static_cast<const UObject*>(InArgs._Player) : InArgs._WorldContext;
	PurseOverride = InArgs._Purse;
	const TWeakObjectPtr<AFSSurveyTablet> Weak = Tablet;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.BorderImage(FSUiStyle::Fill())
			.BorderBackgroundColor(FSUiStyle::Screen)
			.Padding(24.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
				[
					FSUi::TitleBar(LOCTEXT("TabletTitle", "SURVEY TABLET"), InArgs._OnClose,
					               LOCTEXT("TabletControls", "Click: add waypoint. Right-click: remove."))
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 16.f, 0.f)
					[
						FSUi::SidePanel(FSUi::FilterPanelWidth, SNew(SFSMapFilterPanel).State(State))
					]
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()
						[
							SAssignNew(MapWidget, SFSSurveyMap)
							.State(State)
							.WorldContext(InArgs._Player ? static_cast<const UObject*>(InArgs._Player) : InArgs._WorldContext)
							.OnPlaceWaypoint_Lambda([this, Weak](const FieldSurveyor::Domain::Waypoint& Waypoint)
							{
								if (Weak.IsValid())
								{
									Weak->AddWaypoint(Waypoint);
									ReadRoute();
								}
							})
							.OnRemoveWaypoint_Lambda([this, Weak](int32 Index)
							{
								if (Weak.IsValid())
								{
									Weak->RemoveWaypoint(Index);
									ReadRoute();
								}
							})
						]
						+ SOverlay::Slot()
						[
							SNew(SFSNodeTooltip).State(State)
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(16.f, 0.f, 0.f, 0.f)
					[
						FSUi::SidePanel(FSUi::InfoPanelWidth,
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SAssignNew(Route, SFSRoutePanel)
								.State(State)
								.OnRemove_Lambda([this, Weak](int32 Index)
								{
									if (Weak.IsValid())
									{
										Weak->RemoveWaypoint(Index);
										ReadRoute();
									}
								})
								.OnClear_Lambda([this, Weak]()
								{
									if (Weak.IsValid())
									{
										Weak->ClearRoute();
										ReadRoute();
									}
								})
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
							[
								SNew(SBox)
								.Visibility_Lambda([this]() { return State->HasRemoteSweep() ? EVisibility::Visible : EVisibility::Collapsed; })
								[
									SNew(SFSSweepPanel)
									.State(State)
									.CanOpen(this, &SFSTabletScreen::CanOpenSweep)
									.Note(this, &SFSTabletScreen::SweepText)
									.OnOpen(FSimpleDelegate::CreateSP(this, &SFSTabletScreen::OpenSweepPayment))
								]
							])
					]
				]
			]
		]
		// The payment dialog, when one is open.
		+ SOverlay::Slot()
		[
			SAssignNew(PaymentHost, SBox)
			.Visibility(EVisibility::Collapsed)
		]
		+ SOverlay::Slot()
		[
			SNew(SFSCrtOverlay)
		]
	];
	// Opened from the tablet in the hand: the map as its screen shows it, round the player, but
	// with north up, to pan and zoom.
	State->CentreOnPlayer(FFSMapView::HandZoom);
	ReadRoute();
}

void SFSTabletScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	ReadRoute();
}

void SFSTabletScreen::ReadRoute()
{
	// On a client, a change shows once the server has sent the route back.
	State->Route = Tablet.IsValid() ? Tablet->CurrentRoute() : FieldSurveyor::Domain::Route();
	if (Route)
	{
		Route->Rebuild();
	}
}

int32 SFSTabletScreen::CarriedPowerShards() const
{
	return PurseOverride ? PurseOverride->PowerShards() : FFSInventoryPurse::Of(Player.Get()).PowerShards();
}

FieldSurveyor::Application::SweepResult SFSTabletScreen::CheckSweep() const
{
	const UWorld* World = WorldContext.IsValid() ? WorldContext->GetWorld() : nullptr;
	return AFSSurveyStation::CheckTabletSweep(World, State->SweepChoice, State->Scannable,
	                                          State->Player.value_or(FieldSurveyor::Domain::WorldPoint{}), CarriedPowerShards(),
	                                          State->NowSeconds)
		.Check.Result;
}

FText SFSTabletScreen::SweepText() const
{
	return SFSSweepPanel::NoteFor(CheckSweep());
}

bool SFSTabletScreen::CanOpenSweep() const
{
	const FieldSurveyor::Application::SweepResult Check = CheckSweep();
	return Check == FieldSurveyor::Application::SweepResult::Started || Check == FieldSurveyor::Application::SweepResult::NoPowerShard;
}

void SFSTabletScreen::OpenSweepPayment()
{
	if (!CanOpenSweep())
	{
		return;
	}
	const FieldSurveyor::Domain::ResourceSet Chosen = State->SweepChoice;
	ClosePayment();
	PaymentDialog = SFSSweepPanel::Payment(
		Chosen, TAttribute<int32>::CreateSP(this, &SFSTabletScreen::CarriedPowerShards), LOCTEXT("PayTabletPowerFrom", "a station"),
		TAttribute<bool>::CreateLambda([this]() { return CheckSweep() == FieldSurveyor::Application::SweepResult::Started; }),
		TAttribute<FText>::CreateLambda([this]()
		{
			// A shortage shows in the lines; any other reason shows here.
			const FieldSurveyor::Application::SweepResult Check = CheckSweep();
			return Check == FieldSurveyor::Application::SweepResult::Started || Check == FieldSurveyor::Application::SweepResult::NoPowerShard
				? FText()
				: SweepText();
		}),
		FSimpleDelegate::CreateLambda([this, Chosen]()
		{
			FSStationRequests::TabletSweep(Player.Get(), Chosen);
			for (const FieldSurveyor::Domain::ResourceId& Resource : Chosen)
			{
				State->Filter.Hidden.erase(Resource);
			}
			ClosePayment();
		}),
		FSimpleDelegate::CreateSP(this, &SFSTabletScreen::ClosePayment));
	PaymentHost->SetContent(PaymentDialog.ToSharedRef());
	PaymentHost->SetVisibility(EVisibility::Visible);
}

void SFSTabletScreen::ClosePayment()
{
	PaymentDialog.Reset();
	if (PaymentHost)
	{
		PaymentHost->SetContent(SNullWidget::NullWidget);
		PaymentHost->SetVisibility(EVisibility::Collapsed);
	}
}

#undef LOCTEXT_NAMESPACE

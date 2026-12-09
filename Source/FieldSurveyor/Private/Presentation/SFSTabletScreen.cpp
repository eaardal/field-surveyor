#include "Presentation/SFSTabletScreen.h"

#include "GameFramework/PlayerController.h"
#include "GameObjects/FSSurveyTablet.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSUiStyle.h"
#include "Presentation/FSUiWidgets.h"
#include "Presentation/SFSCrtOverlay.h"
#include "Presentation/SFSMapPanels.h"
#include "Presentation/SFSNodeTooltip.h"
#include "Presentation/SFSSurveyMap.h"

#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

void SFSTabletScreen::Construct(const FArguments& InArgs)
{
	State = MakeShared<FFSMapState>(false);
	Tablet = InArgs._Tablet;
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
					               LOCTEXT("TabletControls", "Wheel to zoom, drag to pan, click to add a waypoint, right-click one to remove it."))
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
								FSUi::Note(LOCTEXT("TabletHint", "The map as this save has charted it. Sweeping and charting "
								                                 "take a Survey Station."))
							])
					]
				]
			]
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

#undef LOCTEXT_NAMESPACE

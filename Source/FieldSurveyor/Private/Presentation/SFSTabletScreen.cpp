#include "Presentation/SFSTabletScreen.h"

#include "GameFramework/PlayerController.h"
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
					FSUi::TitleBar(LOCTEXT("TabletTitle", "SURVEY TABLET"), InArgs._OnClose)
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
								SNew(SFSSelectionPanel).State(State)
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
	// Opened from the tablet in the hand: the map as its screen shows it, round the player.
	State->CentreOnPlayer(FFSMapView::HandZoom);
}

#undef LOCTEXT_NAMESPACE

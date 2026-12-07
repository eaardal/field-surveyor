#include "Presentation/SFSSurveyScreen.h"

#include "GameFramework/PlayerController.h"
#include "GameObjects/FSItems.h"
#include "GameObjects/FSSurveyStation.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSResourceInfo.h"
#include "Presentation/FSUiStyle.h"
#include "Presentation/FSUiWidgets.h"
#include "Presentation/SFSCrtOverlay.h"
#include "Presentation/SFSMapPanels.h"
#include "Presentation/SFSSurveyMap.h"
#include "Survey/FSStationRequests.h"
#include "Survey/FSSurveySubsystem.h"

#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using namespace FieldSurveyor;

namespace
{
	constexpr float FilterPanelWidth = 270.f;
	constexpr float StationPanelWidth = 310.f;
	constexpr float SweepIconSize = 18.f;

	FText PowerItemName(Domain::PowerItem Item)
	{
		switch (Item)
		{
		case Domain::PowerItem::BlueSlug: return LOCTEXT("BlueSlug", "Blue Power Slugs");
		case Domain::PowerItem::PowerShard: return LOCTEXT("PowerShard", "Power Shards");
		case Domain::PowerItem::YellowSlug: return LOCTEXT("YellowSlug", "Yellow Power Slugs");
		case Domain::PowerItem::PurpleSlug: return LOCTEXT("PurpleSlug", "Purple Power Slugs");
		}
		return FText();
	}

	FText OnePowerItemName(Domain::PowerItem Item)
	{
		switch (Item)
		{
		case Domain::PowerItem::BlueSlug: return LOCTEXT("OneBlueSlug", "1 Blue Power Slug");
		case Domain::PowerItem::PowerShard: return LOCTEXT("OnePowerShard", "1 Power Shard");
		case Domain::PowerItem::YellowSlug: return LOCTEXT("OneYellowSlug", "1 Yellow Power Slug");
		case Domain::PowerItem::PurpleSlug: return LOCTEXT("OnePurpleSlug", "1 Purple Power Slug");
		}
		return FText();
	}

	TSharedRef<SWidget> SidePanel(float Width, const TSharedRef<SWidget>& Content)
	{
		return SNew(SBox)
			.WidthOverride(Width)
			[
				SNew(SBorder)
				.BorderImage(FSUiStyle::Fill())
				.BorderBackgroundColor(FSUiStyle::Panel)
				.Padding(14.f)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot()
					[
						Content
					]
				]
			];
	}
}

void SFSSurveyScreen::Construct(const FArguments& InArgs)
{
	Station = InArgs._Station;
	Player = InArgs._Player;
	OnClose = InArgs._OnClose;
	State = MakeShared<FFSMapState>(true);
	const UObject* WorldContext = Player.IsValid() ? static_cast<const UObject*>(Player.Get()) : Station.Get();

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
				// Title bar
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("ScreenTitle", "SURVEY STATION"))
						.Font(FSUiStyle::HeadingFont(16))
						.ColorAndOpacity(FSUiStyle::Phosphor)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 16.f, 0.f)
					[
						FSUi::Note(LOCTEXT("MapControls", "Wheel to zoom, drag to pan, click to select."))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FSUi::Button(LOCTEXT("Close", "Close"), FOnClicked::CreateLambda([this]()
						{
							OnClose.ExecuteIfBound();
							return FReply::Handled();
						}))
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 16.f, 0.f)
					[
						SidePanel(FilterPanelWidth, SNew(SFSMapFilterPanel).State(State))
					]
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SAssignNew(MapWidget, SFSSurveyMap)
						.State(State)
						.WorldContext(WorldContext)
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(16.f, 0.f, 0.f, 0.f)
					[
						SidePanel(StationPanelWidth,
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								MakeStatusPanel()
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
							[
								MakeCreditPanel()
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
							[
								MakeSweepPanel()
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
							[
								MakeChartPanel()
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
							[
								SNew(SFSSelectionPanel).State(State)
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
}

TSharedRef<SWidget> SFSSurveyScreen::MakeStatusPanel()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("StatusHeading", "STATUS"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Text(this, &SFSSurveyScreen::UplinkText)
			.ColorAndOpacity(this, &SFSSurveyScreen::UplinkColor)
			.Font(FSUiStyle::Font(11))
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Text(this, &SFSSurveyScreen::PowerText)
			.ColorAndOpacity(this, &SFSSurveyScreen::PowerColor)
			.Font(FSUiStyle::Font(11))
			.AutoWrapText(true)
		];
}

TSharedRef<SWidget> SFSSurveyScreen::MakeCreditPanel()
{
	auto CountRow = [this](const FText& Name, TFunction<int32(const AFSSurveyStation&)> Count)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(STextBlock).Text(Name).Font(FSUiStyle::Font(11)).ColorAndOpacity(FSUiStyle::Dim)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock)
				.Text_Lambda([this, Count]()
				{
					const AFSSurveyStation* Held = Station.Get();
					return FText::AsNumber(Held ? Count(*Held) : 0);
				})
				.Font(FSUiStyle::Font(11, true))
				.ColorAndOpacity(FSUiStyle::Phosphor)
			];
	};
	TSharedRef<SVerticalBox> Panel = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("SlotsHeading", "CREDIT"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			CountRow(LOCTEXT("Coupons", "FICSIT Coupons"), [](const AFSSurveyStation& Held) { return Held.Coupons(); })
		];
	for (const Domain::PowerItem Item : FSItems::AllPowerItems)
	{
		Panel->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
		[
			CountRow(PowerItemName(Item), [Item](const AFSSurveyStation& Held) { return Held.Count(Item); })
		];
	}
	Panel->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 4.f, 0.f)
		[
			FSUi::Button(LOCTEXT("Insert", "Insert"), FOnClicked::CreateLambda([this]()
			{
				FSStationRequests::InsertCredit(Station.Get(), Player.Get());
				return FReply::Handled();
			}))
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(4.f, 0.f, 0.f, 0.f)
		[
			FSUi::Button(LOCTEXT("TakeBack", "Take back"), FOnClicked::CreateLambda([this]()
			{
				FSStationRequests::TakeBackCredit(Station.Get(), Player.Get());
				return FReply::Handled();
			}))
		]
	];
	Panel->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
	[
		FSUi::Note(LOCTEXT("SlotsHint", "Insert moves every coupon, Power Slug and Power Shard you carry into the station."))
	];
	return Panel;
}

TSharedRef<SWidget> SFSSurveyScreen::MakeSweepPanel()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("SweepHeading", "SWEEP FOR"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(SFSResourceList)
			.State(State)
			.MakeRow(SFSResourceList::FMakeRow::CreateSP(this, &SFSSurveyScreen::MakeSweepRow))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			FSUi::Button(LOCTEXT("Sweep", "Sweep"),
			             FOnClicked::CreateLambda([this]()
			             {
				             FSStationRequests::Sweep(Station.Get(), Player.Get(), State->SweepChoice);
				             return FReply::Handled();
			             }),
			             TAttribute<bool>::CreateLambda([this]() { return CheckSweep() == Application::SweepResult::Started; }))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			FSUi::Note(TAttribute<FText>::CreateSP(this, &SFSSurveyScreen::SweepText))
		];
}

TSharedRef<SWidget> SFSSurveyScreen::MakeSweepRow(const Domain::ResourceId& Resource)
{
	TSharedPtr<FFSMapState> Shared = State;
	const FSlateBrush* Icon = FSResourceInfo::Icon(Resource);
	return SNew(SCheckBox)
		.IsChecked_Lambda([Shared, Resource]()
		{
			return Shared->SweepChoice.contains(Resource) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
		})
		.OnCheckStateChanged_Lambda([Shared, Resource](ECheckBoxState Checked)
		{
			if (Checked == ECheckBoxState::Checked)
			{
				Shared->SweepChoice.insert(Resource);
			}
			else
			{
				Shared->SweepChoice.erase(Resource);
			}
		})
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
			[
				SNew(SBox)
				.WidthOverride(SweepIconSize)
				.HeightOverride(SweepIconSize)
				[
					SNew(SImage).Image(Icon ? Icon : FSUiStyle::Fill()).ColorAndOpacity(Icon ? FLinearColor::White : FSUiStyle::Faint)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FSResourceInfo::Name(Resource)).Font(FSUiStyle::Font(10)).ColorAndOpacity(FSUiStyle::Phosphor)
			]
		];
}

TSharedRef<SWidget> SFSSurveyScreen::MakeChartPanel()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("ChartHeading", "CHART"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				return FText::Format(LOCTEXT("ChartedCount", "{0} of {1} tiles charted"),
				                     FText::AsNumber(State->Charted.Count()), FText::AsNumber(Domain::TileCount));
			})
			.Font(FSUiStyle::Font(11))
			.ColorAndOpacity(FSUiStyle::Phosphor)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			FSUi::Button(TAttribute<FText>::CreateLambda([this]()
			             {
				             return State->SelectedTile
					             ? FText::Format(LOCTEXT("ChartTile", "Chart {0} for {1} coupons"),
					                             FText::FromString(FSResourceInfo::TileName(*State->SelectedTile)),
					                             FText::AsNumber(TilePrice()))
					             : LOCTEXT("ChartNoTile", "Chart");
			             }),
			             FOnClicked::CreateLambda([this]()
			             {
				             if (State->SelectedTile)
				             {
					             FSStationRequests::Chart(Station.Get(), Player.Get(), *State->SelectedTile);
				             }
				             return FReply::Handled();
			             }),
			             TAttribute<bool>::CreateLambda([this]() { return CheckChart() == Application::ChartResult::Charted; }))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			FSUi::Note(TAttribute<FText>::CreateSP(this, &SFSSurveyScreen::ChartText))
		];
}

int32 SFSSurveyScreen::TilePrice() const
{
	const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(Station.Get());
	return Survey ? Survey->TilePrice() : 5;
}

Application::SweepResult SFSSurveyScreen::CheckSweep() const
{
	const AFSSurveyStation* Held = Station.Get();
	if (!Held)
	{
		return Application::SweepResult::NoUplink;
	}
	return Application::CheckSweep(State->SweepChoice, State->Scannable, Held->SweepConditions(), Held->PowerItems(),
	                               State->NowSeconds);
}

std::optional<Application::ChartResult> SFSSurveyScreen::CheckChart() const
{
	const AFSSurveyStation* Held = Station.Get();
	if (!Held || !State->SelectedTile)
	{
		return std::nullopt;
	}
	return Application::CheckChart(State->Charted, *State->SelectedTile, Held->Coupons(), TilePrice());
}

FText SFSSurveyScreen::SweepText() const
{
	switch (CheckSweep())
	{
	case Application::SweepResult::Started:
	{
		const AFSSurveyStation* Held = Station.Get();
		const std::optional<Domain::PowerItem> Next = Held ? Domain::NextPowerItemToSpend(Held->PowerItems()) : std::nullopt;
		return Next ? FText::Format(LOCTEXT("SweepCost", "Spends {0} and draws {1} MW for {2} s."), OnePowerItemName(*Next),
		                            FText::AsNumber(AFSSurveyStation::SweepPowerMW), FText::AsNumber(Domain::Sweep::ArmTurnSeconds))
		            : FText();
	}
	case Application::SweepResult::NothingChosen: return LOCTEXT("SweepNothing", "Tick the resources to sweep for.");
	case Application::SweepResult::NotScannable: return LOCTEXT("SweepNotScannable", "Something ticked cannot be swept for yet.");
	case Application::SweepResult::NoUplink: return LOCTEXT("SweepNoUplink", "No uplink: build the Space Elevator.");
	case Application::SweepResult::NoPower: return LOCTEXT("SweepNoPower", "No power: connect the station to a power grid.");
	case Application::SweepResult::ArmStillTurning: return LOCTEXT("SweepTurning", "Sweeping: the arm is still turning.");
	case Application::SweepResult::NoPowerItem: return LOCTEXT("SweepNoItem", "Insert a Power Slug or Power Shard to sweep.");
	}
	return FText();
}

FText SFSSurveyScreen::ChartText() const
{
	const std::optional<Application::ChartResult> Check = CheckChart();
	if (!Check)
	{
		return LOCTEXT("ChartSelect", "Select a tile on the map to chart it. A charted tile shows its terrain and every node you can scan for, for good.");
	}
	switch (*Check)
	{
	case Application::ChartResult::Charted: return LOCTEXT("ChartReady", "Charted for everyone in this save.");
	case Application::ChartResult::AlreadyCharted: return LOCTEXT("ChartDone", "Already charted.");
	case Application::ChartResult::NotEnoughCoupons:
	{
		const AFSSurveyStation* Held = Station.Get();
		return FText::Format(LOCTEXT("ChartCoupons", "Needs {0} FICSIT Coupons; the station holds {1}."),
		                     FText::AsNumber(TilePrice()), FText::AsNumber(Held ? Held->Coupons() : 0));
	}
	}
	return FText();
}

FText SFSSurveyScreen::UplinkText() const
{
	return State->Uplink ? LOCTEXT("UplinkOk", "UPLINK: Space Elevator")
	                     : LOCTEXT("UplinkMissing", "NO UPLINK: build the Space Elevator to sweep");
}

FSlateColor SFSSurveyScreen::UplinkColor() const
{
	return State->Uplink ? FSUiStyle::Phosphor : FSUiStyle::Warning;
}

FText SFSSurveyScreen::PowerText() const
{
	const AFSSurveyStation* Held = Station.Get();
	if (!Held || !Held->HasPower())
	{
		return LOCTEXT("PowerMissing", "NO POWER: connect the station to a power grid");
	}
	return Held->IsSweeping()
		? FText::Format(LOCTEXT("PowerSweeping", "POWER: {0} MW, sweeping"), FText::AsNumber(AFSSurveyStation::SweepPowerMW))
		: FText::Format(LOCTEXT("PowerResting", "POWER: {0} MW at rest"), FText::AsNumber(AFSSurveyStation::IdlePowerMW));
}

FSlateColor SFSSurveyScreen::PowerColor() const
{
	const AFSSurveyStation* Held = Station.Get();
	return Held && Held->HasPower() ? FSUiStyle::Phosphor : FSUiStyle::Warning;
}

#undef LOCTEXT_NAMESPACE

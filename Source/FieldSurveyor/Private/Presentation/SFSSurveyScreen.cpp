#include "Presentation/SFSSurveyScreen.h"

#include "GameFramework/PlayerController.h"
#include "GameObjects/FSItems.h"
#include "GameObjects/FSSurveyStation.h"
#include "Presentation/FSUiStyle.h"
#include "Presentation/SFSCrtOverlay.h"
#include "Survey/FSStationRequests.h"
#include "Survey/FSSurveySubsystem.h"

#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using namespace FieldSurveyor;

namespace
{
	constexpr float SidePanelWidth = 300.f;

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

	TSharedRef<SWidget> Heading(const FText& Text)
	{
		return SNew(STextBlock).Text(Text).Font(FSUiStyle::HeadingFont()).ColorAndOpacity(FSUiStyle::Dim);
	}

	TSharedRef<SWidget> Button(const FText& Text, FOnClicked OnClicked)
	{
		return SNew(SButton)
			.ButtonStyle(&FSUiStyle::Button())
			.HAlign(HAlign_Center)
			.OnClicked(OnClicked)
			[
				SNew(STextBlock).Text(Text).Font(FSUiStyle::Font(11, true)).ColorAndOpacity(FSUiStyle::Phosphor)
			];
	}
}

void SFSSurveyScreen::Construct(const FArguments& InArgs)
{
	Station = InArgs._Station;
	Player = InArgs._Player;
	OnClose = InArgs._OnClose;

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
					+ SHorizontalBox::Slot().AutoWidth()
					[
						Button(LOCTEXT("Close", "Close"), FOnClicked::CreateLambda([this]()
						{
							OnClose.ExecuteIfBound();
							return FReply::Handled();
						}))
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						MakeMapArea()
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(16.f, 0.f, 0.f, 0.f)
					[
						SNew(SBox)
						.WidthOverride(SidePanelWidth)
						[
							SNew(SBorder)
							.BorderImage(FSUiStyle::Fill())
							.BorderBackgroundColor(FSUiStyle::Panel)
							.Padding(14.f)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight()
								[
									MakeStatusPanel()
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
								[
									MakeSlotsPanel()
								]
							]
						]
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

TSharedRef<SWidget> SFSSurveyScreen::MakeMapArea()
{
	return SNew(SBorder)
		.BorderImage(FSUiStyle::Fill())
		.BorderBackgroundColor(FSUiStyle::Panel)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("MapComing", "SURVEY MAP"))
			.Font(FSUiStyle::HeadingFont(14))
			.ColorAndOpacity(FSUiStyle::Faint)
		];
}

TSharedRef<SWidget> SFSSurveyScreen::MakeStatusPanel()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			Heading(LOCTEXT("StatusHeading", "STATUS"))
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

TSharedRef<SWidget> SFSSurveyScreen::MakeSlotsPanel()
{
	TSharedRef<SVerticalBox> Panel = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			Heading(LOCTEXT("SlotsHeading", "CREDIT"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(STextBlock).Text(LOCTEXT("Coupons", "FICSIT Coupons")).Font(FSUiStyle::Font(11)).ColorAndOpacity(FSUiStyle::Dim)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock)
				.Text_Lambda([this]()
				{
					const AFSSurveyStation* Held = Station.Get();
					return FText::AsNumber(Held ? Held->Coupons() : 0);
				})
				.Font(FSUiStyle::Font(11, true))
				.ColorAndOpacity(FSUiStyle::Phosphor)
			]
		];
	for (const Domain::PowerItem Item : FSItems::AllPowerItems)
	{
		Panel->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(STextBlock).Text(PowerItemName(Item)).Font(FSUiStyle::Font(11)).ColorAndOpacity(FSUiStyle::Dim)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock)
				.Text_Lambda([this, Item]()
				{
					const AFSSurveyStation* Held = Station.Get();
					return FText::AsNumber(Held ? Held->Count(Item) : 0);
				})
				.Font(FSUiStyle::Font(11, true))
				.ColorAndOpacity(FSUiStyle::Phosphor)
			]
		];
	}
	Panel->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
	[
		Button(LOCTEXT("Insert", "Insert from inventory"), FOnClicked::CreateLambda([this]()
		{
			FSStationRequests::InsertCredit(Station.Get(), Player.Get());
			return FReply::Handled();
		}))
	];
	Panel->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
	[
		Button(LOCTEXT("TakeBack", "Take it all back"), FOnClicked::CreateLambda([this]()
		{
			FSStationRequests::TakeBackCredit(Station.Get(), Player.Get());
			return FReply::Handled();
		}))
	];
	Panel->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
	[
		SNew(STextBlock)
		.Text(LOCTEXT("SlotsHint", "Coupons chart tiles. Each sweep spends one Power Slug or Power Shard, the least valuable first."))
		.Font(FSUiStyle::Font(9))
		.ColorAndOpacity(FSUiStyle::Dim)
		.AutoWrapText(true)
	];
	return Panel;
}

FText SFSSurveyScreen::UplinkText() const
{
	const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(Station.Get());
	if (Survey && Survey->Uplink())
	{
		return LOCTEXT("UplinkOk", "UPLINK: Space Elevator");
	}
	return LOCTEXT("UplinkMissing", "NO UPLINK: build the Space Elevator to sweep");
}

FSlateColor SFSSurveyScreen::UplinkColor() const
{
	const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(Station.Get());
	return Survey && Survey->Uplink() ? FSUiStyle::Phosphor : FSUiStyle::Warning;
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

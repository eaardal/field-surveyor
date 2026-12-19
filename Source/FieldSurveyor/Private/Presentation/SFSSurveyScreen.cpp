#include "Presentation/SFSSurveyScreen.h"

#include "Domain/TilePrice.h"

#include "GameFramework/PlayerController.h"
#include "GameObjects/FSItems.h"
#include "GameObjects/FSSurveyStation.h"
#include "Infrastructure/FSInventoryPurse.h"
#include "Infrastructure/FSText.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSResourceInfo.h"
#include "Presentation/FSUiStyle.h"
#include "Presentation/FSUiWidgets.h"
#include "Presentation/SFSCrtOverlay.h"
#include "Presentation/SFSMapPanels.h"
#include "Presentation/SFSPaymentDialog.h"
#include "Presentation/SFSNodeTooltip.h"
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
	constexpr float SweepIconSize = 18.f;

	// The game's icon for one of the items the station takes.
	const FSlateBrush* ItemIcon(UClass* Item)
	{
		return Item ? FSResourceInfo::Icon(Domain::ResourceId{FSText::ToStd(Item->GetPathName())}) : nullptr;
	}

	FText ResourceList(const Domain::ResourceSet& Resources)
	{
		TArray<FString> Names;
		for (const Domain::ResourceId& Resource : FSResourceInfo::SortedByName(Resources))
		{
			Names.Add(FSResourceInfo::Name(Resource).ToString());
		}
		return FText::FromString(FString::Join(Names, TEXT(", ")));
	}
}

void SFSSurveyScreen::Construct(const FArguments& InArgs)
{
	Station = InArgs._Station;
	Player = InArgs._Player;
	OnClose = InArgs._OnClose;
	PurseOverride = InArgs._Purse;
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
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
				[
					FSUi::TitleBar(LOCTEXT("ScreenTitle", "SURVEY STATION"), OnClose)
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SBox)
					.Visibility_Lambda([this]() { return IsPowered() ? EVisibility::Collapsed : EVisibility::Visible; })
					[
						MakeOffScreen()
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([this]() { return IsPowered() ? EVisibility::Visible : EVisibility::Collapsed; })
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
							.WorldContext(WorldContext)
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
								MakeStatusPanel()
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
							[
								SNew(SFSSelectionPanel).State(State)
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
								MakeLeftCreditPanel()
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
}

void SFSSurveyScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	// The screen goes off with the power, and its dialog with it.
	if (!IsPowered() && PaymentHost->GetVisibility() != EVisibility::Collapsed)
	{
		ClosePayment();
	}
}

bool SFSSurveyScreen::IsPowered() const
{
	const AFSSurveyStation* Held = Station.Get();
	return Held && Held->HasPower();
}

TSharedRef<SWidget> SFSSurveyScreen::MakeOffScreen()
{
	return SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(560.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("OffTitle", "NO POWER"))
					.Font(FSUiStyle::HeadingFont(28))
					.ColorAndOpacity(FSUiStyle::Warning)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 10.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						const AFSSurveyStation* Held = Station.Get();
						return FText::Format(LOCTEXT("OffDraw", "Needs {0} MW"), FText::AsNumber(Held ? Held->PowerDrawMW(false) : 0.f));
					})
					.Font(FSUiStyle::Font(12))
					.ColorAndOpacity(FSUiStyle::Dim)
					.Justification(ETextJustify::Center)
				]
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

TSharedRef<SWidget> SFSSurveyScreen::MakeLeftCreditPanel()
{
	auto Held = [this]()
	{
		const AFSSurveyStation* Here = Station.Get();
		return Here ? Here->HeldCredit() : TArray<FItemAmount>();
	};
	return SNew(SVerticalBox)
		.Visibility_Lambda([Held]() { return Held().Num() > 0 ? EVisibility::Visible : EVisibility::Collapsed; })
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("LeftCreditHeading", "LEFT IN THIS STATION"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			FSUi::Note(TAttribute<FText>::CreateLambda([Held]()
			{
				TArray<FString> Parts;
				for (const FItemAmount& Amount : Held())
				{
					Parts.Add(FString::Printf(TEXT("%d %s"), Amount.Amount,
					                          *FSResourceInfo::Name(Domain::ResourceId{FSText::ToStd(Amount.ItemClass->GetPathName())}).ToString()));
				}
				return FText::FromString(FString::Join(Parts, TEXT(", ")));
			}), FSlateColor(FSUiStyle::Warning))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			FSUi::Button(LOCTEXT("TakeBack", "Take back"), FOnClicked::CreateLambda([this]()
			{
				FSStationRequests::TakeBackCredit(Station.Get(), Player.Get());
				return FReply::Handled();
			}))
		];
}

TSharedRef<SWidget> SFSSurveyScreen::MakeSweepPanel()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("SweepHeading", "SWEEP FOR"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 6.f)
		[
			FSUi::SelectAllRow([Shared = State]() { Shared->SweepChoice = Shared->Scannable; },
			                   [Shared = State]() { Shared->SweepChoice.clear(); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SFSResourceList)
			.State(State)
			.MakeRow(SFSResourceList::FMakeRow::CreateSP(this, &SFSSurveyScreen::MakeSweepRow))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			FSUi::Button(LOCTEXT("Sweep", "Sweep..."),
			             FOnClicked::CreateLambda([this]()
			             {
				             OpenSweepPayment();
				             return FReply::Handled();
			             }),
			             TAttribute<bool>::CreateSP(this, &SFSSurveyScreen::CanOpenSweep))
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
					             ? FText::Format(LOCTEXT("ChartTile", "Chart {0}..."),
					                             FText::FromString(FSResourceInfo::TileName(*State->SelectedTile)))
					             : LOCTEXT("ChartNoTile", "Chart...");
			             }),
			             FOnClicked::CreateLambda([this]()
			             {
				             OpenChartPayment();
				             return FReply::Handled();
			             }),
			             TAttribute<bool>::CreateSP(this, &SFSSurveyScreen::CanOpenChart))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			FSUi::Note(TAttribute<FText>::CreateSP(this, &SFSSurveyScreen::ChartText))
		];
}

int32 SFSSurveyScreen::MostTilePrice() const
{
	const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(Station.Get());
	return Survey ? Survey->MostTilePrice() : UFSModConfiguration::DefaultTilePrice;
}

double SFSSurveyScreen::UpkeepPerTileMW() const
{
	const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(Station.Get());
	return Domain::UpkeepPerTileMW(Survey ? Survey->Research() : Domain::ResearchDone());
}

int32 SFSSurveyScreen::TilePrice() const
{
	const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(Station.Get());
	return Survey ? Survey->TilePrice() : Domain::NextTilePrice(State->Charted, MostTilePrice());
}

Application::SweepResult SFSSurveyScreen::CheckSweep() const
{
	const AFSSurveyStation* Held = Station.Get();
	if (!Held)
	{
		return Application::SweepResult::NoUplink;
	}
	return Application::CheckSweep(State->SweepChoice, State->Scannable, Held->SweepConditions(), CarriedPowerShards(),
	                               State->NowSeconds);
}

std::optional<Application::ChartResult> SFSSurveyScreen::CheckChart() const
{
	const AFSSurveyStation* Held = Station.Get();
	if (!Held || !State->SelectedTile)
	{
		return std::nullopt;
	}
	return Application::CheckChart(State->Charted, *State->SelectedTile, CarriedCoupons(), TilePrice());
}

bool SFSSurveyScreen::CanOpenSweep() const
{
	const Application::SweepResult Check = CheckSweep();
	return Check == Application::SweepResult::Started || Check == Application::SweepResult::NoPowerShard;
}

bool SFSSurveyScreen::CanOpenChart() const
{
	const std::optional<Application::ChartResult> Check = CheckChart();
	return Check == Application::ChartResult::Charted || Check == Application::ChartResult::NotEnoughCoupons;
}

int32 SFSSurveyScreen::CarriedCoupons() const
{
	return PurseOverride ? PurseOverride->Coupons() : FFSInventoryPurse::Of(Player.Get()).Coupons();
}

int32 SFSSurveyScreen::CarriedPowerShards() const
{
	return PurseOverride ? PurseOverride->PowerShards() : FFSInventoryPurse::Of(Player.Get()).PowerShards();
}

void SFSSurveyScreen::OpenSweepPayment()
{
	if (!CanOpenSweep())
	{
		return;
	}
	const Domain::ResourceSet Chosen = State->SweepChoice;
	auto CanPay = [this, Chosen]()
	{
		const AFSSurveyStation* Held = Station.Get();
		return Held && Application::CheckSweep(Chosen, State->Scannable, Held->SweepConditions(), CarriedPowerShards(),
		                                       State->NowSeconds) == Application::SweepResult::Started;
	};
	TArray<FFSPaymentLine> Lines;
	Lines.Add(FFSPaymentLine{
		.Item = LOCTEXT("PayShards", "Power Shards"),
		.Icon = ItemIcon(FSItems::PowerShard()),
		.Cost = FText::AsNumber(Domain::Sweep::PowerShardCost),
		.Carried = TAttribute<int32>::CreateSP(this, &SFSSurveyScreen::CarriedPowerShards),
		.Paid = TAttribute<bool>::CreateLambda([this]() { return CarriedPowerShards() >= Domain::Sweep::PowerShardCost; }),
		.Short = TAttribute<bool>::CreateLambda([this]() { return CarriedPowerShards() < Domain::Sweep::PowerShardCost; }),
	});
	Lines.Add(FFSPaymentLine{
		.Item = FText::Format(LOCTEXT("PaySweepPower", "Power, for {0} s"), FText::AsNumber(Domain::Sweep::ArmTurnSeconds)),
		.Cost = FText::Format(LOCTEXT("PaySweepPowerCost", "+{0} MW"), FText::AsNumber(AFSSurveyStation::SweepPowerMW)),
		.CarriedText = LOCTEXT("PaySweepPowerFrom", "this station"),
		.Paid = true,
	});
	ShowPayment(SNew(SFSPaymentDialog)
		.Title(LOCTEXT("PaySweepTitle", "PAY TO SWEEP"))
		.Description(FText::Format(LOCTEXT("PaySweepWhat", "Sweeps the planet for {0}."), ResourceList(Chosen)))
		.CostHeading(LOCTEXT("PaySweepHeading", "ITEM"))
		.Lines(Lines)
		.Note_Lambda([this, CanPay]()
		{
			// A shortage shows in the lines; any other reason shows here.
			const Application::SweepResult Check = CheckSweep();
			return CanPay() || Check == Application::SweepResult::NoPowerShard ? FText() : SweepText();
		})
		.PayLabel(LOCTEXT("PaySweep", "Pay and sweep"))
		.CanPay_Lambda(CanPay)
		.OnPay_Lambda([this, Chosen]()
		{
			FSStationRequests::Sweep(Station.Get(), Player.Get(), Chosen);
			// What the sweep finds shows on the map: tick its resources on in the list beside it.
			for (const Domain::ResourceId& Resource : Chosen)
			{
				State->Filter.Hidden.erase(Resource);
			}
			ClosePayment();
		})
		.OnCancel(FSimpleDelegate::CreateSP(this, &SFSSurveyScreen::ClosePayment)));
}

void SFSSurveyScreen::OpenChartPayment()
{
	if (!CanOpenChart())
	{
		return;
	}
	const Domain::Tile Tile = *State->SelectedTile;
	const int32 Price = FMath::Max(TilePrice(), 0);
	auto CanPay = [this, Tile, Price]()
	{
		return Application::CheckChart(State->Charted, Tile, CarriedCoupons(), Price) == Application::ChartResult::Charted;
	};
	const FText TileName = FText::FromString(FSResourceInfo::TileName(Tile));
	TArray<FFSPaymentLine> Lines;
	Lines.Add(FFSPaymentLine{
		.Item = LOCTEXT("PayCoupons", "FICSIT Coupons"),
		.Icon = ItemIcon(FSItems::Coupon()),
		.Cost = FText::AsNumber(Price),
		.Carried = TAttribute<int32>::CreateSP(this, &SFSSurveyScreen::CarriedCoupons),
		.Paid = TAttribute<bool>::CreateLambda([this, Price]() { return CarriedCoupons() >= Price; }),
		.Short = TAttribute<bool>::CreateLambda([this, Price]() { return CarriedCoupons() < Price; }),
	});
	// The power to keep the tile up, from then on: not carried, so its column says where it comes from.
	Lines.Add(FFSPaymentLine{
		.Item = LOCTEXT("PayChartPower", "Power, while charted"),
		.Cost = FText::Format(LOCTEXT("PayChartPowerCost", "+{0} MW"), FText::AsNumber(UpkeepPerTileMW())),
		.CarriedText = LOCTEXT("PayChartPowerFrom", "each station"),
		.Paid = true,
	});
	ShowPayment(SNew(SFSPaymentDialog)
		.Title(FText::Format(LOCTEXT("PayChartTitle", "PAY TO CHART {0}"), TileName))
		.Description(FText::Format(LOCTEXT("PayChartWhat", "Charts tile {0} for everyone in this save."), TileName))
		.CostHeading(LOCTEXT("PayChartHeading", "ITEM"))
		.Lines(Lines)
		.Note(Price == 0 ? LOCTEXT("PayChartFree", "Free in this save.") : FText())
		.PayLabel(LOCTEXT("PayChart", "Pay and chart"))
		.CanPay_Lambda(CanPay)
		.OnPay_Lambda([this, Tile]()
		{
			FSStationRequests::Chart(Station.Get(), Player.Get(), Tile);
			ClosePayment();
		})
		.OnCancel(FSimpleDelegate::CreateSP(this, &SFSSurveyScreen::ClosePayment)));
}

void SFSSurveyScreen::ShowPayment(const TSharedRef<SFSPaymentDialog>& Dialog)
{
	ClosePayment();
	PaymentHost->SetContent(Dialog);
	PaymentHost->SetVisibility(EVisibility::Visible);
	PaymentDialog = Dialog;
}

void SFSSurveyScreen::ClosePayment()
{
	PaymentDialog.Reset();
	PaymentHost->SetContent(SNullWidget::NullWidget);
	PaymentHost->SetVisibility(EVisibility::Collapsed);
}

FText SFSSurveyScreen::SweepText() const
{
	switch (CheckSweep())
	{
	case Application::SweepResult::Started:
		return FText::Format(LOCTEXT("SweepCost", "{0} Power {0}|plural(one=Shard,other=Shards), +{1} MW for {2} s"),
		                     FText::AsNumber(Domain::Sweep::PowerShardCost), FText::AsNumber(AFSSurveyStation::SweepPowerMW),
		                     FText::AsNumber(Domain::Sweep::ArmTurnSeconds));
	case Application::SweepResult::NothingChosen: return FText();
	case Application::SweepResult::NotScannable: return LOCTEXT("SweepNotScannable", "Something ticked can't be swept for yet");
	case Application::SweepResult::NoStation: return LOCTEXT("SweepNoStation", "No Survey Station");
	case Application::SweepResult::NoUplink: return LOCTEXT("SweepNoUplink", "No uplink");
	case Application::SweepResult::NoPower: return LOCTEXT("SweepNoPower", "No power");
	case Application::SweepResult::ArmStillTurning: return LOCTEXT("SweepTurning", "Sweeping...");
	case Application::SweepResult::NoPowerShard:
		return FText::Format(LOCTEXT("SweepNoShard", "{0} Power {0}|plural(one=Shard,other=Shards); you carry none"),
		                     FText::AsNumber(Domain::Sweep::PowerShardCost));
	}
	return FText();
}

FText SFSSurveyScreen::ChartText() const
{
	const std::optional<Application::ChartResult> Check = CheckChart();
	if (!Check)
	{
		return FText();
	}
	switch (*Check)
	{
	case Application::ChartResult::Charted:
		return FText::Format(LOCTEXT("ChartReady", "{0} FICSIT {0}|plural(one=Coupon,other=Coupons), +{1} MW"),
		                     FText::AsNumber(FMath::Max(TilePrice(), 0)), FText::AsNumber(UpkeepPerTileMW()));
	case Application::ChartResult::AlreadyCharted: return LOCTEXT("ChartDone", "Already charted");
	case Application::ChartResult::NotEnoughCoupons:
		return FText::Format(LOCTEXT("ChartCoupons", "{0} FICSIT {0}|plural(one=Coupon,other=Coupons); you carry {1}"),
		                     FText::AsNumber(TilePrice()), FText::AsNumber(CarriedCoupons()));
	}
	return FText();
}

FText SFSSurveyScreen::UplinkText() const
{
	return State->Uplink ? LOCTEXT("UplinkOk", "UPLINK: Space Elevator")
	                     : LOCTEXT("UplinkMissing", "NO UPLINK: no Space Elevator");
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
		return LOCTEXT("PowerMissing", "NO POWER");
	}
	const FText Draw = FText::AsNumber(Held->PowerDrawMW());
	return Held->IsSweeping()
		? FText::Format(LOCTEXT("PowerSweeping", "POWER: {0} MW, sweeping"), Draw)
		: FText::Format(LOCTEXT("PowerResting", "POWER: {0} MW"), Draw);
}

FSlateColor SFSSurveyScreen::PowerColor() const
{
	const AFSSurveyStation* Held = Station.Get();
	return Held && Held->HasPower() ? FSUiStyle::Phosphor : FSUiStyle::Warning;
}

#undef LOCTEXT_NAMESPACE

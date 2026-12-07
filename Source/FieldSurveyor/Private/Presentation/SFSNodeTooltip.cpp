#include "Presentation/SFSNodeTooltip.h"

#include "Presentation/FSMapState.h"
#include "Presentation/FSResourceInfo.h"
#include "Presentation/FSUiStyle.h"
#include "Presentation/FSUiWidgets.h"

#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCanvas.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using namespace FieldSurveyor;

namespace
{
	constexpr float TooltipWidth = 360.f;
	constexpr float TooltipIconSize = 26.f;
	constexpr float CursorGap = 18.f;
	constexpr float RateColumnWidth = 92.f;

	FText Amount(double Value)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 1;
		return FText::AsNumber(Value, &Options);
	}

	FText YieldText(const Domain::Yield& Yield, Domain::YieldUnit Unit)
	{
		const FText Number = FMath::IsNearlyEqual(Yield.Low, Yield.High)
			? Amount(Yield.Low)
			: FText::Format(LOCTEXT("YieldRange", "{0}-{1}"), Amount(Yield.Low), Amount(Yield.High));
		switch (Unit)
		{
		case Domain::YieldUnit::ItemsPerMinute: return FText::Format(LOCTEXT("PerMinute", "{0} /min"), Number);
		case Domain::YieldUnit::CubicMetresPerMinute: return FText::Format(LOCTEXT("CubicPerMinute", "{0} m³/min"), Number);
		case Domain::YieldUnit::Megawatts: return FText::Format(LOCTEXT("Megawatts", "{0} MW"), Number);
		}
		return Number;
	}

	TSharedRef<SWidget> RateCell(const FText& Text, const FLinearColor& Color, bool bBold = false)
	{
		return SNew(SBox)
			.WidthOverride(RateColumnWidth)
			.HAlign(HAlign_Right)
			[
				SNew(STextBlock).Text(Text).Font(FSUiStyle::Font(10, bBold)).ColorAndOpacity(Color)
			];
	}

	// "1 Impure, 2 Pure" for a Resource Well's satellites.
	FText SatelliteText(const Domain::Node& Node)
	{
		int32 Counts[3] = {0, 0, 0};
		for (const Domain::WellSatellite& Satellite : Node.Satellites)
		{
			++Counts[static_cast<int32>(Satellite.Purity)];
		}
		TArray<FString> Parts;
		for (const Domain::Purity Purity : {Domain::Purity::Impure, Domain::Purity::Normal, Domain::Purity::Pure})
		{
			if (const int32 Count = Counts[static_cast<int32>(Purity)])
			{
				Parts.Add(FString::Printf(TEXT("%d %s"), Count, *FSResourceInfo::PurityName(Purity).ToString()));
			}
		}
		return FText::Format(LOCTEXT("Satellites", "{0} satellites: {1}"), FText::AsNumber(static_cast<int32>(Node.Satellites.size())),
		                     FText::FromString(FString::Join(Parts, TEXT(", "))));
	}
}

void SFSNodeTooltip::Construct(const FArguments& InArgs)
{
	State = InArgs._State;
	SetVisibility(EVisibility::HitTestInvisible);
	ChildSlot
	[
		SNew(SCanvas)
		+ SCanvas::Slot()
		.Position(TAttribute<FVector2D>::CreateSP(this, &SFSNodeTooltip::CardPosition))
		.Size(TAttribute<FVector2D>::CreateSP(this, &SFSNodeTooltip::CardSize))
		[
			SAssignNew(CardHost, SBox)
			.Visibility(EVisibility::Collapsed)
		]
	];
}

void SFSNodeTooltip::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	const Domain::Node* Hovered = State && State->HoveredNode ? State->FindNode(*State->HoveredNode) : nullptr;
	const std::optional<Domain::NodeId> Now = Hovered ? std::optional<Domain::NodeId>(Hovered->Id) : std::nullopt;
	if (Now == Shown)
	{
		return;
	}
	Shown = Now;
	if (Hovered)
	{
		CardHost->SetContent(MakeCard(*Hovered));
		CardHost->SetVisibility(EVisibility::HitTestInvisible);
	}
	else
	{
		CardHost->SetContent(SNullWidget::NullWidget);
		CardHost->SetVisibility(EVisibility::Collapsed);
	}
}

FVector2D SFSNodeTooltip::CardSize() const
{
	return CardHost.IsValid() ? CardHost->GetDesiredSize() : FVector2D::ZeroVector;
}

FVector2D SFSNodeTooltip::CardPosition() const
{
	// Below and to the right of the cursor, flipped to the other side near the map's edges.
	const FVector2D Area = GetCachedGeometry().GetLocalSize();
	const FVector2D Card = CardSize();
	const FVector2D Cursor = State ? State->HoverAt : FVector2D::ZeroVector;
	FVector2D At = Cursor + FVector2D(CursorGap, CursorGap);
	if (At.X + Card.X > Area.X)
	{
		At.X = Cursor.X - CursorGap - Card.X;
	}
	if (At.Y + Card.Y > Area.Y)
	{
		At.Y = Cursor.Y - CursorGap - Card.Y;
	}
	return FVector2D(FMath::Max(At.X, 0.0), FMath::Max(At.Y, 0.0));
}

TSharedRef<SWidget> SFSNodeTooltip::MakeCard(const Domain::Node& Node) const
{
	const FSlateBrush* Icon = FSResourceInfo::Icon(Node.Resource);
	const bool bWell = Node.Kind == Domain::NodeKind::ResourceWell;

	// What it is: kind, purity (a well's satellites carry theirs), claimed or not.
	TSharedRef<SHorizontalBox> About = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(STextBlock).Text(FSResourceInfo::KindName(Node.Kind)).Font(FSUiStyle::Font(10)).ColorAndOpacity(FSUiStyle::Dim)
		];
	if (!bWell)
	{
		About->AddSlot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Text(FSResourceInfo::PurityName(Node.Purity))
			.Font(FSUiStyle::Font(10, true))
			.ColorAndOpacity(FSResourceInfo::PurityColor(Node.Purity))
		];
	}
	About->AddSlot().FillWidth(1.f).HAlign(HAlign_Right)
	[
		SNew(STextBlock)
		.Text(Node.Claimed ? LOCTEXT("TipClaimed", "claimed") : LOCTEXT("TipUnclaimed", "unclaimed"))
		.Font(FSUiStyle::Font(10))
		.ColorAndOpacity(FSUiStyle::Dim)
	];

	TSharedRef<SVerticalBox> Card = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SBox)
				.WidthOverride(TooltipIconSize)
				.HeightOverride(TooltipIconSize)
				[
					SNew(SImage).Image(Icon ? Icon : FSUiStyle::Fill()).ColorAndOpacity(Icon ? FLinearColor::White : FSUiStyle::Faint)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FSResourceInfo::Name(Node.Resource)).Font(FSUiStyle::Font(13, true)).ColorAndOpacity(FSUiStyle::Phosphor)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			About
		];
	if (bWell)
	{
		Card->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
		[
			SNew(STextBlock).Text(SatelliteText(Node)).Font(FSUiStyle::Font(10)).ColorAndOpacity(FSUiStyle::Phosphor)
		];
	}
	if (const std::optional<Domain::PinTarget> Pinned = State->Pins.TargetOf(Node.Id))
	{
		Card->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Text(FText::Format(LOCTEXT("TipPinned", "Pinned to {0}"), FText::FromString(State->FlowsheetName(Pinned->Flowsheet))))
			.Font(FSUiStyle::Font(10))
			.ColorAndOpacity(FSUiStyle::Selection)
		];
	}

	// What each building gets from it.
	const std::vector<Domain::ExtractionRow> Rows = State->ExtractionFor(Node);
	if (Rows.empty())
	{
		Card->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
		[
			FSUi::Note(LOCTEXT("TipNoRates", "The game gives no rates for this node."))
		];
	}
	else
	{
		Card->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(STextBlock)
				.Text(Rows[0].Unit == Domain::YieldUnit::Megawatts ? LOCTEXT("TipGenerator", "GENERATOR") : LOCTEXT("TipExtractor", "EXTRACTOR"))
				.Font(FSUiStyle::HeadingFont(9))
				.ColorAndOpacity(FSUiStyle::Dim)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(RateColumnWidth).HAlign(HAlign_Right)
				[
					SNew(STextBlock).Text(LOCTEXT("TipFullClock", "100%")).Font(FSUiStyle::HeadingFont(9)).ColorAndOpacity(FSUiStyle::Dim)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(RateColumnWidth).HAlign(HAlign_Right)
				[
					SNew(STextBlock)
					.Text(FText::Format(LOCTEXT("TipOverclocked", "{0}%"), FText::AsNumber(FMath::RoundToInt(Domain::MaxClock * 100.0))))
					.Font(FSUiStyle::HeadingFont(9))
					.ColorAndOpacity(FSUiStyle::Dim)
				]
			]
		];
		for (const Domain::ExtractionRow& Row : Rows)
		{
			const FText Name = Row.Count > 1
				? FText::Format(LOCTEXT("TipCount", "{0} x{1}"), FText::FromString(UTF8_TO_TCHAR(Row.Extractor.c_str())), FText::AsNumber(Row.Count))
				: FText::FromString(UTF8_TO_TCHAR(Row.Extractor.c_str()));
			Card->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(Name).Font(FSUiStyle::Font(10)).ColorAndOpacity(FSUiStyle::Phosphor)
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					RateCell(YieldText(Row.AtFullClock, Row.Unit), FSUiStyle::Phosphor, true)
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					RateCell(Row.Overclocked ? YieldText(*Row.Overclocked, Row.Unit) : LOCTEXT("TipNoOverclock", "-"),
					         Row.Overclocked ? FSUiStyle::Selection : FSUiStyle::Dim, true)
				]
			];
		}
		if (bWell)
		{
			Card->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
			[
				FSUi::Note(LOCTEXT("TipWell", "An extractor on every satellite, all added up."))
			];
		}
		else if (Rows[0].Unit == Domain::YieldUnit::Megawatts)
		{
			Card->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
			[
				FSUi::Note(LOCTEXT("TipGeyser", "Its output swings between the two; it cannot be overclocked."))
			];
		}
	}

	return SNew(SBox)
		.WidthOverride(TooltipWidth)
		[
			SNew(SBorder)
			.BorderImage(&FSUiStyle::DialogBrush())
			.Padding(12.f)
			[
				Card
			]
		];
}

#undef LOCTEXT_NAMESPACE

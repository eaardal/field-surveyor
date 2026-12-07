#include "Presentation/SFSPrintChooser.h"

#include "Presentation/FSUiStyle.h"
#include "Presentation/FSUiWidgets.h"

#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

namespace
{
	constexpr float ChooserWidth = 460.f;

	FText CarriedText(const FFSCarriedPrint& Print, bool bInTray)
	{
		const FText Count = FText::AsNumber(Print.Count);
		const FText Where = Print.Count <= 1
			? (Print.bInHand ? LOCTEXT("PrintInHand", "In your hands") : LOCTEXT("PrintInInventory", "In your inventory"))
			: Print.bInHand
			? FText::Format(LOCTEXT("PrintsOneInHand", "{0} prints, one in your hands"), Count)
			: FText::Format(LOCTEXT("PrintsInInventory", "{0} prints in your inventory"), Count);
		return bInTray ? FText::Format(LOCTEXT("PrintAlsoInTray", "{0}; a print of it is in the tray"), Where) : Where;
	}
}

void SFSPrintChooser::Construct(const FArguments& InArgs)
{
	Prints = InArgs._Prints;
	OnChoose = InArgs._OnChoose;
	OnCancel = InArgs._OnCancel;

	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (int32 Row = 0; Row < Prints.Num(); ++Row)
	{
		const FFSCarriedPrint& Print = Prints[Row];
		const FText Name = InArgs._NameOf ? InArgs._NameOf(Print.Flowsheet) : FText::FromString(Print.Flowsheet);
		Rows->AddSlot().AutoHeight().Padding(0.f, 3.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(Name).Font(FSUiStyle::Font(11, true)).ColorAndOpacity(FSUiStyle::Phosphor)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(CarriedText(Print, Print.Flowsheet == InArgs._InTray))
					.Font(FSUiStyle::Font(9))
					.ColorAndOpacity(FSUiStyle::Dim)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).MinDesiredWidth(110.f)
				[
					FSUi::Button(LOCTEXT("PrintChoose", "Insert"), FOnClicked::CreateLambda([this, Row]()
					{
						Choose(Row);
						return FReply::Handled();
					}))
				]
			]
		];
	}
	if (Prints.IsEmpty())
	{
		Rows->AddSlot().AutoHeight()
		[
			FSUi::Note(LOCTEXT("PrintNoneCarried", "You carry no Flowsheet Print. Make one at a Drafting Table."), FSUiStyle::Warning)
		];
	}

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FSUiStyle::Fill())
		.BorderBackgroundColor(FSUiStyle::Backdrop)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent&)
		{
			Cancel();
			return FReply::Handled();
		})
		[
			SNew(SBox)
			.WidthOverride(ChooserWidth)
			[
				SNew(SBorder)
				.BorderImage(&FSUiStyle::DialogBrush())
				.Padding(20.f)
				.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Text(LOCTEXT("PrintChooserTitle", "INSERT A FLOWSHEET PRINT"))
						.Font(FSUiStyle::HeadingFont(14))
						.ColorAndOpacity(FSUiStyle::Phosphor)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 12.f)
					[
						SNew(STextBlock)
						.Text(InArgs._InTray.IsEmpty()
							      ? LOCTEXT("PrintChooserWhat", "Choose the print to put in the Print tray. You can pin nodes to its "
							                                    "Flowsheet's Source nodes while it is there.")
							      : LOCTEXT("PrintChooserSwap", "Choose the print to put in the Print tray. The print there now goes "
							                                    "back to your inventory."))
						.Font(FSUiStyle::Font(10))
						.ColorAndOpacity(FSUiStyle::Phosphor)
						.AutoWrapText(true)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Rows
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
					[
						FSUi::Note(InArgs._Note)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SBox).MinDesiredWidth(110.f)
							[
								FSUi::Button(LOCTEXT("PrintCancel", "Cancel"), FOnClicked::CreateLambda([this]()
								{
									Cancel();
									return FReply::Handled();
								}))
							]
						]
					]
				]
			]
		]
	];
}

void SFSPrintChooser::Choose(int32 Row)
{
	if (Prints.IsValidIndex(Row))
	{
		OnChoose.ExecuteIfBound(Prints[Row].Flowsheet);
	}
}

void SFSPrintChooser::Cancel()
{
	OnCancel.ExecuteIfBound();
}

#undef LOCTEXT_NAMESPACE

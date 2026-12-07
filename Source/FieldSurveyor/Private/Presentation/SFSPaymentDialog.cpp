#include "Presentation/SFSPaymentDialog.h"

#include "Presentation/FSUiStyle.h"
#include "Presentation/FSUiWidgets.h"

#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

namespace
{
	constexpr float DialogWidth = 500.f;
	constexpr float PaymentIconSize = 22.f;
	constexpr float CostColumnWidth = 70.f;
	constexpr float CarriedColumnWidth = 90.f;

	TSharedRef<SWidget> ColumnHeading(const FText& Text, float Width = 0.f)
	{
		TSharedRef<SWidget> Heading = SNew(STextBlock).Text(Text).Font(FSUiStyle::HeadingFont(9)).ColorAndOpacity(FSUiStyle::Dim);
		if (Width <= 0.f)
		{
			return Heading;
		}
		return SNew(SBox).WidthOverride(Width).HAlign(HAlign_Right)[Heading];
	}
}

void SFSPaymentDialog::Construct(const FArguments& InArgs)
{
	CanPayNow = InArgs._CanPay;
	OnPay = InArgs._OnPay;
	OnCancel = InArgs._OnCancel;

	TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	for (const FFSPaymentLine& Line : InArgs._Lines)
	{
		Lines->AddSlot().AutoHeight().Padding(0.f, 3.f)
		[
			MakeLine(Line)
		];
	}

	ChildSlot
	[
		// The backdrop: dims the screen, and a click on it cancels.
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
			.WidthOverride(DialogWidth)
			[
				SNew(SBorder)
				.BorderImage(&FSUiStyle::DialogBrush())
				.Padding(20.f)
				// Clicks inside the dialog stay inside it.
				.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(InArgs._Title).Font(FSUiStyle::HeadingFont(14)).ColorAndOpacity(FSUiStyle::Phosphor)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(InArgs._Description)
						.Font(FSUiStyle::Font(10))
						.ColorAndOpacity(FSUiStyle::Phosphor)
						.AutoWrapText(true)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 4.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)
						[
							ColumnHeading(InArgs._CostHeading)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							ColumnHeading(LOCTEXT("PayCosts", "COSTS"), CostColumnWidth)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							ColumnHeading(LOCTEXT("PayCarried", "YOU CARRY"), CarriedColumnWidth)
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Lines
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
					[
						FSUi::Note(InArgs._Note)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
						[
							SNew(SBox).MinDesiredWidth(110.f)
							[
								FSUi::Button(LOCTEXT("PayCancel", "Cancel"), FOnClicked::CreateLambda([this]()
								{
									Cancel();
									return FReply::Handled();
								}))
							]
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SBox).MinDesiredWidth(150.f)
							[
								FSUi::Button(InArgs._PayLabel,
								             FOnClicked::CreateLambda([this]()
								             {
									             Pay();
									             return FReply::Handled();
								             }),
								             CanPayNow)
							]
						]
					]
				]
			]
		]
	];
}

TSharedRef<SWidget> SFSPaymentDialog::MakeLine(const FFSPaymentLine& Line)
{
	const TAttribute<bool> Paid = Line.Paid;
	const TAttribute<bool> Short = Line.Short;
	const TAttribute<FSlateColor> Color = TAttribute<FSlateColor>::CreateLambda([Paid, Short]()
	{
		return FSlateColor(Short.Get(false) ? FSUiStyle::Warning : Paid.Get(false) ? FSUiStyle::Phosphor : FSUiStyle::Dim);
	});
	const TAttribute<int32> Carried = Line.Carried;
	const TAttribute<FText> CarriedText = Line.CarriedText;
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
		[
			SNew(SBox)
			.WidthOverride(PaymentIconSize)
			.HeightOverride(PaymentIconSize)
			[
				SNew(SImage)
				.Image(Line.Icon ? Line.Icon : FSUiStyle::Fill())
				.ColorAndOpacity(Line.Icon ? FLinearColor::White : FSUiStyle::Faint)
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Line.Item).Font(FSUiStyle::Font(11)).ColorAndOpacity(Color)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(CostColumnWidth).HAlign(HAlign_Right)
			[
				SNew(STextBlock).Text(Line.Cost).Font(FSUiStyle::Font(11, true)).ColorAndOpacity(Color)
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(CarriedColumnWidth).HAlign(HAlign_Right)
			[
				SNew(STextBlock)
				.Text_Lambda([Carried, CarriedText]()
				{
					return CarriedText.IsSet() ? CarriedText.Get() : FText::AsNumber(Carried.Get(0));
				})
				.Font(FSUiStyle::Font(11, true))
				.ColorAndOpacity(Color)
			]
		];
}

void SFSPaymentDialog::Pay()
{
	if (CanPay())
	{
		OnPay.ExecuteIfBound();
	}
}

void SFSPaymentDialog::Cancel()
{
	OnCancel.ExecuteIfBound();
}

#undef LOCTEXT_NAMESPACE

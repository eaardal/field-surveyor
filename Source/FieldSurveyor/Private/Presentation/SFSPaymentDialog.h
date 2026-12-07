#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

// One line of a payment: an item, what it costs, and how many the player carries.
struct FFSPaymentLine
{
	FText Item;
	const FSlateBrush* Icon = nullptr;
	// What the line takes ("5", "1"), or nothing for an item that would not be spent.
	TAttribute<FText> Cost;
	TAttribute<int32> Carried;
	// Lit: the item the payment takes.
	TAttribute<bool> Paid;
	// Amber: the player carries less than it costs.
	TAttribute<bool> Short;
};

// The payment step before a sweep or a charting, over the station's screen: what the action
// does, what it costs against what the player carries, and Pay or Cancel. Clicking beside the
// dialog cancels it.
class SFSPaymentDialog : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSPaymentDialog) {}
		SLATE_ARGUMENT(FText, Title)
		SLATE_ARGUMENT(FText, Description)
		// Over the cost column: "COSTS", or how one of several items is chosen.
		SLATE_ARGUMENT(FText, CostHeading)
		SLATE_ARGUMENT(TArray<FFSPaymentLine>, Lines)
		SLATE_ATTRIBUTE(FText, Note)
		SLATE_ARGUMENT(FText, PayLabel)
		SLATE_ATTRIBUTE(bool, CanPay)
		SLATE_EVENT(FSimpleDelegate, OnPay)
		SLATE_EVENT(FSimpleDelegate, OnCancel)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	bool CanPay() const { return CanPayNow.Get(false); }
	// What the Pay and Cancel buttons do.
	void Pay();
	void Cancel();

private:
	TSharedRef<SWidget> MakeLine(const FFSPaymentLine& Line);

	TAttribute<bool> CanPayNow;
	FSimpleDelegate OnPay;
	FSimpleDelegate OnCancel;
};

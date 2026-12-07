#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "Infrastructure/FSCarriedPrints.h"

DECLARE_DELEGATE_OneParam(FFSOnChoosePrint, const FString& /*Flowsheet*/);

// Over the station's screen, after Insert print: the Flowsheet Prints the player carries, one
// row a Flowsheet, to choose the one that goes in the Print tray. Clicking beside it cancels.
class SFSPrintChooser : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSPrintChooser) {}
		SLATE_ARGUMENT(TArray<FFSCarriedPrint>, Prints)
		// What a row calls the Flowsheet: its name, as Field Architect gives it.
		SLATE_ARGUMENT(TFunction<FText(const FString&)>, NameOf)
		// The Flowsheet of the print in the tray now; empty for none.
		SLATE_ARGUMENT(FString, InTray)
		SLATE_ARGUMENT(FText, Note)
		SLATE_EVENT(FFSOnChoosePrint, OnChoose)
		SLATE_EVENT(FSimpleDelegate, OnCancel)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	int32 RowCount() const { return Prints.Num(); }
	// What a row's button does.
	void Choose(int32 Row);
	void Cancel();

private:
	TArray<FFSCarriedPrint> Prints;
	FFSOnChoosePrint OnChoose;
	FSimpleDelegate OnCancel;
};

#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class AFSSurveyStation;
class APlayerController;
class SBox;

// The Survey Station's screen: the Survey Map in the middle; the uplink, power and slots in a
// panel beside it; all behind the CRT tube (SFSCrtOverlay).
class SFSSurveyScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSSurveyScreen) {}
		SLATE_ATTRIBUTE(AFSSurveyStation*, Station)
		SLATE_ARGUMENT(APlayerController*, Player)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> MakeStatusPanel();
	TSharedRef<SWidget> MakeSlotsPanel();
	TSharedRef<SWidget> MakeMapArea();

	FText UplinkText() const;
	FSlateColor UplinkColor() const;
	FText PowerText() const;
	FSlateColor PowerColor() const;

	TAttribute<AFSSurveyStation*> Station;
	TWeakObjectPtr<APlayerController> Player;
	FSimpleDelegate OnClose;
};

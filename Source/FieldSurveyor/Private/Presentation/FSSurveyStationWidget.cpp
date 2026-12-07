#include "Presentation/FSSurveyStationWidget.h"

#include "GameObjects/FSSurveyStation.h"
#include "Presentation/SFSSurveyScreen.h"

UFSSurveyStationWidget::UFSSurveyStationWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	mDesiredHorizontalAlignment = HAlign_Fill;
	mDesiredVerticalAlignment = VAlign_Fill;
	// Take the mouse and keyboard from the player while the screen is open: a free cursor, no
	// walking or looking, no game actions.
	mUseKeyboard = true;
	mUseMouse = true;
	mMouseLockMode = EMouseLockMode::DoNotLock;
	mHideCursorDuringCapture = false;
	mDisablePlayerActions = true;
	mDisableBuildGunActions = true;
	mDisablePlayerEquipmentManagement = true;
	mDisableVisualizationModeActions = true;
	SetIsFocusable(true);
}

AFSSurveyStation* UFSSurveyStationWidget::Station() const
{
	return Cast<AFSSurveyStation>(mInteractObject);
}

TSharedRef<SWidget> UFSSurveyStationWidget::RebuildWidget()
{
	return SNew(SFSSurveyScreen)
		.Station_Lambda([WeakThis = TWeakObjectPtr<UFSSurveyStationWidget>(this)]()
		{
			return WeakThis.IsValid() ? WeakThis->Station() : nullptr;
		})
		.Player(GetOwningPlayer())
		.OnClose_Lambda([WeakThis = TWeakObjectPtr<UFSSurveyStationWidget>(this)]()
		{
			if (WeakThis.IsValid())
			{
				WeakThis->OnEscapePressed();
			}
		});
}

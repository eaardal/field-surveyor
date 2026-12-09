#include "Presentation/FSSurveyTabletWidget.h"

#include "GameObjects/FSSurveyTablet.h"
#include "Presentation/SFSTabletScreen.h"

UFSSurveyTabletWidget::UFSSurveyTabletWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	mDesiredHorizontalAlignment = HAlign_Fill;
	mDesiredVerticalAlignment = VAlign_Fill;
	// As the station's screen: a free cursor, no walking, looking or game actions while it is open.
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

TSharedRef<SWidget> UFSSurveyTabletWidget::RebuildWidget()
{
	return SNew(SFSTabletScreen)
		.Player(GetOwningPlayer())
		// The tablet the player opened it from (AFSSurveyTablet::OpenMap), which keeps the route.
		.Tablet(Cast<AFSSurveyTablet>(mInteractObject))
		.OnClose_Lambda([WeakThis = TWeakObjectPtr<UFSSurveyTabletWidget>(this)]()
		{
			if (WeakThis.IsValid())
			{
				WeakThis->OnEscapePressed();
			}
		});
}

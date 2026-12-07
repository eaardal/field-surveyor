#pragma once

#include "CoreMinimal.h"
#include "UI/FGInteractWidget.h"
#include "FSSurveyTabletWidget.generated.h"

// The full screen the Survey Tablet opens: the Survey Map as the save knows it, view-only
// (Presentation/SFSTabletScreen).
UCLASS()
class FIELDSURVEYOR_API UFSSurveyTabletWidget : public UFGInteractWidget
{
	GENERATED_BODY()

public:
	UFSSurveyTabletWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};

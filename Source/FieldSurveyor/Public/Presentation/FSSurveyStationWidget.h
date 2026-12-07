#pragma once

#include "CoreMinimal.h"
#include "UI/FGInteractWidget.h"
#include "FSSurveyStationWidget.generated.h"

class AFSSurveyStation;

// The full screen the Survey Station opens: the Survey Map, with the station's slots, the sweep
// and charting (Presentation/SFSSurveyScreen).
UCLASS()
class FIELDSURVEYOR_API UFSSurveyStationWidget : public UFGInteractWidget
{
	GENERATED_BODY()

public:
	UFSSurveyStationWidget(const FObjectInitializer& ObjectInitializer);

	AFSSurveyStation* Station() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};

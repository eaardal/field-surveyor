#pragma once

#include "CoreMinimal.h"

#include "Application/StationCredit.h"

class AFSSurveyStation;

// The core's StationCredit port over a Survey Station's slots.
class FIELDSURVEYOR_API FFSStationCredit final : public FieldSurveyor::Application::StationCredit
{
public:
	explicit FFSStationCredit(AFSSurveyStation& InStation) : Station(InStation) {}

	virtual int Coupons() const override;
	virtual void TakeCoupons(int Count) override;
	virtual FieldSurveyor::Domain::PowerSlotContents PowerItems() const override;
	virtual void TakePowerItem(FieldSurveyor::Domain::PowerItem Item) override;

private:
	AFSSurveyStation& Station;
};

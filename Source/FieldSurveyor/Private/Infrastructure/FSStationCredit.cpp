#include "Infrastructure/FSStationCredit.h"

#include "GameObjects/FSSurveyStation.h"

int FFSStationCredit::Coupons() const
{
	return Station.Coupons();
}

void FFSStationCredit::TakeCoupons(int Count)
{
	Station.AddCoupons(-Count);
}

FieldSurveyor::Domain::PowerSlotContents FFSStationCredit::PowerItems() const
{
	return Station.PowerItems();
}

void FFSStationCredit::TakePowerItem(FieldSurveyor::Domain::PowerItem Item)
{
	Station.AddPowerItems(Item, -1);
}

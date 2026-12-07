#include "GameObjects/FSSurveyStationDescriptor.h"

#include "FGCategory.h"
#include "GameObjects/FSArt.h"
#include "GameObjects/FSSurveyStation.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

namespace
{
	// The mod's own icons once the art is made; the Radar Tower's until then.
	const TCHAR* const OwnSmallIcon = TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyStation_256.IC_FSSurveyStation_256");
	const TCHAR* const OwnBigIcon = TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyStation_512.IC_FSSurveyStation_512");
	const TCHAR* const StandInSmallIcon = TEXT("/Game/FactoryGame/Buildable/Factory/RadarTower/UI/RadarTower_256.RadarTower_256");
	const TCHAR* const StandInBigIcon = TEXT("/Game/FactoryGame/Buildable/Factory/RadarTower/UI/RadarTower_512.RadarTower_512");
	// The build menu's place: beside the MAM, under Special.
	const TCHAR* const Category =
		TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/BC_TradingPost.BC_TradingPost_C");
	const TCHAR* const SubCategory =
		TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/Sub_Special/SC_Progression.SC_Progression_C");

	UTexture2D* OwnIconOrStandIn(const TCHAR* Own, const TCHAR* StandIn)
	{
		if (FPackageName::DoesPackageExist(FSoftObjectPath(Own).GetLongPackageName()))
		{
			if (UTexture2D* Texture = FSArt::Load<UTexture2D>(Own))
			{
				return Texture;
			}
		}
		return FSArt::Load<UTexture2D>(StandIn);
	}
}

UFSSurveyStationDescriptor::UFSSurveyStationDescriptor()
{
	mUseDisplayNameAndDescription = true;
	mDisplayName = LOCTEXT("SurveyStationName", "Survey Station");
	mDescription = LOCTEXT("SurveyStationDescription",
	                       "Sweeps the whole planet for resource nodes from the Space Elevator, and charts the map tile by tile.");
	mBuildableClass = AFSSurveyStation::StaticClass();
	mMenuPriority = 11.f;
}

void UFSSurveyStationDescriptor::ConfigureDefaults()
{
	UFSSurveyStationDescriptor* Defaults = GetMutableDefault<UFSSurveyStationDescriptor>();
	Defaults->mSmallIcon = OwnIconOrStandIn(OwnSmallIcon, StandInSmallIcon);
	Defaults->mPersistentBigIcon = OwnIconOrStandIn(OwnBigIcon, StandInBigIcon);
	if (UClass* Loaded = LoadClass<UFGCategory>(nullptr, Category))
	{
		Defaults->mCategory = Loaded;
	}
	if (UClass* Loaded = LoadClass<UFGCategory>(nullptr, SubCategory))
	{
		Defaults->mSubCategories = {Loaded};
	}
}

#undef LOCTEXT_NAMESPACE

#include "GameObjects/FSSurveyTabletDescriptor.h"

#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameObjects/FSArt.h"
#include "GameObjects/FSSurveyTablet.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

namespace
{
	// The mod's own icons once the art is made; the Object Scanner's until then.
	const TCHAR* const TabletSmallIcon = TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyTablet_64.IC_FSSurveyTablet_64");
	const TCHAR* const TabletBigIcon = TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyTablet_256.IC_FSSurveyTablet_256");
	const TCHAR* const TabletStandInSmallIcon = TEXT("/Game/FactoryGame/Resource/Equipment/GemstoneScanner/UI/ObjectScanner_64.ObjectScanner_64");
	const TCHAR* const TabletStandInBigIcon = TEXT("/Game/FactoryGame/Resource/Equipment/GemstoneScanner/UI/ObjectScanner_256.ObjectScanner_256");
	const TCHAR* const TabletBeltMesh = TEXT("/Engine/BasicShapes/Cube.Cube");

	UTexture2D* TabletIcon(const TCHAR* Own, const TCHAR* StandIn)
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

UFSSurveyTabletDescriptor::UFSSurveyTabletDescriptor()
{
	mDisplayName = LOCTEXT("SurveyTabletName", "Survey Tablet");
	mDescription = LOCTEXT("SurveyTabletDescription",
	                       "Shows the Survey Map in the field: the charted tiles, their nodes and your position. "
	                       "Press primary fire to open it. It cannot sweep or chart: that takes a Survey Station.");
	mStackSize = EStackSize::SS_ONE;
	mForm = EResourceForm::RF_SOLID;
	// Asset items fill this cache in PostLoad, which a C++-only item never runs (Field Architect's
	// Flowsheet Print): one per stack, set here.
	mCachedStackSize = 1;
	mEquipmentClass = AFSSurveyTablet::StaticClass();
}

void UFSSurveyTabletDescriptor::ConfigureDefaults()
{
	UFSSurveyTabletDescriptor* Defaults = GetMutableDefault<UFSSurveyTabletDescriptor>();
	Defaults->mCachedStackSize = 1;
	Defaults->mSmallIcon = TabletIcon(TabletSmallIcon, TabletStandInSmallIcon);
	Defaults->mPersistentBigIcon = TabletIcon(TabletBigIcon, TabletStandInBigIcon);
	Defaults->mConveyorMesh = FSArt::Load<UStaticMesh>(TabletBeltMesh);
}

#undef LOCTEXT_NAMESPACE

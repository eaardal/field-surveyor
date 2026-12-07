// The Survey Tablet: equipment, item, recipe, and the view-only map it opens.

#include "GameObjects/FSSurveyTablet.h"

#include "Buildables/FGBuildableSpaceElevator.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FGSchematic.h"
#include "GameObjects/FSContentRegistration.h"
#include "GameObjects/FSSurveyStation.h"
#include "GameObjects/FSSurveyTabletDescriptor.h"
#include "GameObjects/FSSurveyTabletRecipe.h"
#include "Tests/FSSpecPurse.h"
#include "Misc/AutomationTest.h"
#include "Presentation/FSMapState.h"
#include "Presentation/SFSSurveyMap.h"
#include "Presentation/SFSSurveyScreen.h"
#include "Presentation/SFSTabletScreen.h"
#include "Survey/FSSurveySubsystem.h"
#include "Unlocks/FGUnlockRecipe.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace FieldSurveyor;

namespace
{
	const Domain::ResourceId TabletIron{"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"};
}

BEGIN_DEFINE_SPEC(FFSSurveyTabletSpec, "FieldSurveyor.SurveyTablet",
                  EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FFSSurveyTabletSpec)

void FFSSurveyTabletSpec::Define()
{
	BeforeEach([]() { FFSContentRegistration::OnPostEngineInit(); });

	It("is held in the hands and opens the map with primary fire", [this]()
	{
		const AFSSurveyTablet* Tablet = GetDefault<AFSSurveyTablet>();
		TestTrue(TEXT("arms"), Tablet->mEquipmentSlot == EEquipmentSlot::ES_ARMS);
		TestTrue(TEXT("primary fire"),
		         (Tablet->mDefaultEquipmentActions & static_cast<uint8>(EDefaultEquipmentAction::PrimaryFire)) != 0);
		TestTrue(TEXT("a mesh to hold"), Tablet->Held->GetStaticMesh() != nullptr);
	});

	It("looks like itself: its own model in the hand and on belts, and its own icons", [this]()
	{
		const AFSSurveyTablet* Tablet = GetDefault<AFSSurveyTablet>();
		const UFSSurveyTabletDescriptor* Item = GetDefault<UFSSurveyTabletDescriptor>();
		const UStaticMesh* Held = Tablet->Held->GetStaticMesh();
		TestEqual(TEXT("held"), Held ? Held->GetPathName() : FString(),
		          FString(TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyTablet.SM_FSSurveyTablet")));
		TestTrue(TEXT("unscaled"), Tablet->Held->GetRelativeScale3D().Equals(FVector::OneVector));
		TestTrue(TEXT("on belts"), Item->mConveyorMesh == Held);
		TestEqual(TEXT("small icon"), Item->mSmallIcon ? Item->mSmallIcon->GetPathName() : FString(),
		          FString(TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyTablet_64.IC_FSSurveyTablet_64")));
		TestEqual(TEXT("big icon"), Item->mPersistentBigIcon ? Item->mPersistentBigIcon->GetPathName() : FString(),
		          FString(TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyTablet_256.IC_FSSurveyTablet_256")));
	});

	It("is one item per stack", [this]()
	{
		const UFSSurveyTabletDescriptor* Descriptor = GetDefault<UFSSurveyTabletDescriptor>();
		TestTrue(TEXT("equips the tablet"), Descriptor->mEquipmentClass == AFSSurveyTablet::StaticClass());
		TestTrue(TEXT("one per stack"), Descriptor->mStackSize == EStackSize::SS_ONE);
		TestEqual(TEXT("cached stack size"), Descriptor->mCachedStackSize, 1);
		TestEqual(TEXT("name"), Descriptor->mDisplayName.ToString(), FString(TEXT("Survey Tablet")));
	});

	It("is made in the Equipment Workshop from 5 Iron Plate, 10 Wire and 2 Cable, after Field Research", [this]()
	{
		const UFSSurveyTabletRecipe* Recipe = GetDefault<UFSSurveyTabletRecipe>();
		TMap<FString, int32> Costs;
		for (const FItemAmount& Ingredient : Recipe->mIngredients)
		{
			Costs.Add(Ingredient.ItemClass ? Ingredient.ItemClass->GetName() : TEXT("none"), Ingredient.Amount);
		}
		TestEqual(TEXT("three parts"), Costs.Num(), 3);
		TestEqual(TEXT("iron plate"), Costs.FindRef(TEXT("Desc_IronPlate_C")), 5);
		TestEqual(TEXT("wire"), Costs.FindRef(TEXT("Desc_Wire_C")), 10);
		TestEqual(TEXT("cable"), Costs.FindRef(TEXT("Desc_Cable_C")), 2);
		TestTrue(TEXT("in the Equipment Workshop"), Recipe->mProducedIn.Num() == 1
			&& Recipe->mProducedIn[0].ToSoftObjectPath().ToString().Contains(TEXT("BP_WorkshopComponent")));

		UClass* FieldResearch = LoadClass<UFGSchematic>(nullptr, FFSContentRegistration::FieldResearch);
		if (!TestNotNull(TEXT("Field Research"), FieldResearch))
		{
			return;
		}
		FFSContentRegistration::AddToFieldResearch();
		int32 Holding = 0;
		for (const UFGUnlock* Unlock : FieldResearch->GetDefaultObject<UFGSchematic>()->mUnlocks)
		{
			const UFGUnlockRecipe* RecipeUnlock = Cast<UFGUnlockRecipe>(Unlock);
			Holding += RecipeUnlock && RecipeUnlock->mRecipes.Contains(UFSSurveyTabletRecipe::StaticClass()) ? 1 : 0;
		}
		TestEqual(TEXT("unlocked once by Field Research"), Holding, 1);
	});

	It("shows the map without a running sweep's arm, unlike the station", [this]()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		AFSSurveySubsystem* Survey = World->SpawnActor<AFSSurveySubsystem>();
		AFSSurveyStation* Station = World->SpawnActor<AFSSurveyStation>();
		World->SpawnActor<AFGBuildableSpaceElevator>(AFGBuildableSpaceElevator::StaticClass(), FTransform(FVector(500.0, 0.0, 0.0)));
		Survey->UseScannable(Domain::ResourceSet{TabletIron});
		Station->mHasPower = true;
		FFSSpecPurse Payer;
		Payer.Power.BlueSlugs = 1;
		TestTrue(TEXT("swept"), Station->Sweep({TabletIron}, Payer).Result == Application::SweepResult::Started);

		const TSharedRef<SFSTabletScreen> Tablet = SNew(SFSTabletScreen).WorldContext(Station);
		const TSharedRef<SFSSurveyScreen> StationScreen = SNew(SFSSurveyScreen).Station(Station);
		TestTrue(TEXT("the tablet has the survey"), Tablet->MapState()->HasSurvey());
		TestEqual(TEXT("no sweep on the tablet"), static_cast<int32>(Tablet->MapState()->Sweeps.size()), 0);
		TestEqual(TEXT("the sweep on the station"), static_cast<int32>(StationScreen->MapState()->Sweeps.size()), 1);
		World->DestroyWorld(false);
	});
}

#endif

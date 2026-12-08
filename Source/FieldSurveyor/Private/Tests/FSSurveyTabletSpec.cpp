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
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "Presentation/FSTabletLiveScreen.h"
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
	// A player standing in the world, a little north-east of the map's middle, looking east.
	APlayerController* PlacePlayer(UWorld* World)
	{
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		// A pawn with a root, so that it stands where it is put.
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		APawn* Pawn = World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform(FVector(30000.0, -42000.0, 0.0)), Always);
		Controller->SetPawn(Pawn);
		Controller->SetControlRotation(FRotator::ZeroRotator);
		return Controller;
	}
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

	It("is held low in the middle, all of it in a 90 degree view, its screen turned to the eye", [this]()
	{
		const AFSSurveyTablet* Tablet = GetDefault<AFSSurveyTablet>();
		const UStaticMesh* Mesh = Tablet->Held->GetStaticMesh();
		if (!TestNotNull(TEXT("a mesh"), Mesh))
		{
			return;
		}
		const FTransform At = Tablet->HeldTransform();
		TestTrue(TEXT("where the class defaults hold it"),
		         At.GetLocation().Equals(Tablet->Held->GetRelativeLocation(), 0.01));
		// The camera looks along +X; a 16:9 view 90 degrees wide.
		const FBox Bounds = Mesh->GetBoundingBox();
		bool bAllInView = true;
		for (int32 Corner = 0; Corner < 8; ++Corner)
		{
			const FVector Local((Corner & 1) ? Bounds.Max.X : Bounds.Min.X, (Corner & 2) ? Bounds.Max.Y : Bounds.Min.Y,
			                    (Corner & 4) ? Bounds.Max.Z : Bounds.Min.Z);
			const FVector Seen = At.TransformPosition(Local);
			bAllInView &= Seen.X > 0.0 && FMath::Abs(Seen.Y / Seen.X) < 1.0 && FMath::Abs(Seen.Z / Seen.X) < 9.0 / 16.0;
		}
		TestTrue(TEXT("all of it in view"), bAllInView);
		const FVector Middle = At.TransformPosition(FVector(0.0, 0.0, (Bounds.Min.Z + Bounds.Max.Z) / 2.0));
		TestTrue(TEXT("in the middle"), FMath::Abs(Middle.Y) < 0.5);
		TestTrue(TEXT("below it"), Middle.Z < 0.0);
		bool bBelowCrosshair = true;
		for (int32 Corner = 0; Corner < 8; ++Corner)
		{
			const FVector Local((Corner & 1) ? Bounds.Max.X : Bounds.Min.X, (Corner & 2) ? Bounds.Max.Y : Bounds.Min.Y,
			                    (Corner & 4) ? Bounds.Max.Z : Bounds.Min.Z);
			bBelowCrosshair &= At.TransformPosition(Local).Z < 0.0;
		}
		TestTrue(TEXT("clear of the crosshair"), bBelowCrosshair);
		// Its screen faces -X in the art.
		const FVector Screen = At.TransformVector(-FVector::XAxisVector);
		TestTrue(TEXT("its screen to the eye"), FVector::DotProduct(Screen, -Middle.GetSafeNormal()) > 0.95);
	});

	It("is held in a pair of gloved hands of its own, which go where it goes and not on belts", [this]()
	{
		const AFSSurveyTablet* Tablet = GetDefault<AFSSurveyTablet>();
		const UStaticMesh* Hands = Tablet->Hands->GetStaticMesh();
		TestEqual(TEXT("the hands"), Hands ? Hands->GetPathName() : FString(),
		          FString(TEXT("/FieldSurveyor/Art/Meshes/SM_FSTabletHands.SM_FSTabletHands")));
		TestTrue(TEXT("held with the tablet"), Tablet->Hands->GetAttachParent() == Tablet->Held);
		TestTrue(TEXT("in its frame"), Tablet->Hands->GetRelativeTransform().Equals(FTransform::Identity));
		TestTrue(TEXT("hidden until held"), Tablet->Hands->bHiddenInGame);
		TestFalse(TEXT("touching nothing"), Tablet->Hands->IsCollisionEnabled());
		TestTrue(TEXT("not on belts"), GetDefault<UFSSurveyTabletDescriptor>()->mConveyorMesh != Hands);
	});

	It("shows the map round the player on its glass, which it can draw on", [this]()
	{
		const AFSSurveyTablet* Tablet = GetDefault<AFSSurveyTablet>();
		TestTrue(TEXT("the glass has its own slot"), Tablet->Held->GetMaterialIndex(TEXT("MI_FSTabletScreen")) != INDEX_NONE);

		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		World->SpawnActor<AFSSurveySubsystem>();
		APlayerController* Player = PlacePlayer(World);
		FFSTabletLiveScreen Screen(Player);
		Screen.Draw(0.1f);
		const TSharedPtr<FFSMapState> State = Screen.MapState();
		TestTrue(TEXT("the player is known"), State->Player.has_value() && FMath::IsNearlyEqual(State->Player->X, 30000.0));
		if (State->Player)
		{
			TestTrue(TEXT("in the middle"), State->View.Centre.Equals(State->MapPointOf(*State->Player), 1e-6));
		}
		TestEqual(TEXT("at the hand's zoom"), State->View.Zoom, FFSMapView::HandZoom);
		const FVector2D Before = State->View.Centre;
		Player->GetPawn()->SetActorLocation(FVector(-90000.0, 120000.0, 0.0));
		Screen.Draw(0.1f);
		TestTrue(TEXT("and stays there as they walk"), State->View.Centre.Equals(State->MapPointOf(*State->Player), 1e-6)
			&& !State->View.Centre.Equals(Before, 1e-3));
		World->DestroyWorld(false);
	});

	It("opens the map as its screen shows it: round the player, at the same zoom", [this]()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		World->SpawnActor<AFSSurveySubsystem>();
		APlayerController* Player = PlacePlayer(World);
		const TSharedRef<SFSTabletScreen> Opened = SNew(SFSTabletScreen).Player(Player);
		const TSharedPtr<FFSMapState> State = Opened->MapState();
		TestTrue(TEXT("the player is known"), State->Player.has_value());
		if (State->Player)
		{
			TestTrue(TEXT("in the middle"), State->View.Centre.Equals(State->MapPointOf(*State->Player), 1e-6));
		}
		TestEqual(TEXT("at the hand's zoom"), State->View.Zoom, FFSMapView::HandZoom);
		World->DestroyWorld(false);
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
		Payer.ShardCount = 1;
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

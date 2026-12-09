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
	const Domain::NodeId RouteIronNode{"Persistent_Level:PersistentLevel.BP_ResourceNode7"};
	const Domain::NodeId RouteCopperNode{"Persistent_Level:PersistentLevel.BP_ResourceNode8"};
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
		const UStaticMesh* Belt = Item->mConveyorMesh;
		TestEqual(TEXT("on belts, lying on its back"), Belt ? Belt->GetPathName() : FString(),
		          FString(TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyTabletItem.SM_FSSurveyTabletItem")));
		TestEqual(TEXT("small icon"), Item->mSmallIcon ? Item->mSmallIcon->GetPathName() : FString(),
		          FString(TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyTablet_64.IC_FSSurveyTablet_64")));
		TestEqual(TEXT("big icon"), Item->mPersistentBigIcon ? Item->mPersistentBigIcon->GetPathName() : FString(),
		          FString(TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyTablet_256.IC_FSSurveyTablet_256")));
	});

	It("is held low and right of the crosshair, its screen to the eye and its grip running out of view", [this]()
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
		// The camera looks along +X; a 16:9 view 90 degrees wide. The body is the art's above the
		// grip: its round housing reaches BODY_RADIUS (10.5 cm) below the screen's middle.
		constexpr double BodyBottom = -10.5;
		const FBox Bounds = Mesh->GetBoundingBox();
		auto Corner = [&Bounds](int32 Index, double Bottom)
		{
			return FVector((Index & 1) ? Bounds.Max.X : Bounds.Min.X, (Index & 2) ? Bounds.Max.Y : Bounds.Min.Y,
			               (Index & 4) ? Bounds.Max.Z : Bottom);
		};
		bool bBodyInView = true;
		bool bRightOfCrosshair = true;
		bool bGripOutOfView = true;
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const FVector Seen = At.TransformPosition(Corner(Index, BodyBottom));
			bBodyInView &= Seen.X > 0.0 && FMath::Abs(Seen.Y / Seen.X) < 1.0 && FMath::Abs(Seen.Z / Seen.X) < 9.0 / 16.0;
			bRightOfCrosshair &= Seen.Y > 0.0;
			if (!(Index & 4))
			{
				const FVector End = At.TransformPosition(Corner(Index, Bounds.Min.Z));
				bGripOutOfView &= End.Z / End.X < -9.0 / 16.0;
			}
		}
		TestTrue(TEXT("its body in view"), bBodyInView);
		TestTrue(TEXT("right of the crosshair"), bRightOfCrosshair);
		TestTrue(TEXT("its grip running out of view below"), bGripOutOfView);
		// Its screen faces -X in the art.
		const FVector Middle = At.GetLocation();
		const FVector Screen = At.TransformVector(-FVector::XAxisVector);
		TestTrue(TEXT("its screen to the eye"), FVector::DotProduct(Screen, -Middle.GetSafeNormal()) > 0.95);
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

	Describe("route", [this]()
	{
		It("keeps waypoints at nodes or any spot, in the order they were set, a node once", [this]()
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			AFSSurveyTablet* Tablet = World->SpawnActor<AFSSurveyTablet>();
			Tablet->AddWaypoint({{1000.0, 0.0}, RouteIronNode});
			Tablet->AddWaypoint({{5000.0, 5000.0}, {}});
			Tablet->AddWaypoint({{1000.0, 0.0}, RouteIronNode});
			Tablet->AddWaypoint({{-2000.0, 300.0}, RouteCopperNode});
			const Domain::Route Route = Tablet->CurrentRoute();
			if (TestEqual(TEXT("three waypoints"), static_cast<int32>(Route.Count()), 3))
			{
				TestTrue(TEXT("the iron node first"), Route.Waypoints()[0].Node == RouteIronNode);
				TestTrue(TEXT("then the spot"), !Route.Waypoints()[1].IsNode()
					&& Route.Waypoints()[1].At == Domain::WorldPoint{5000.0, 5000.0});
				TestTrue(TEXT("then the copper node"), Route.Waypoints()[2].Node == RouteCopperNode);
			}
			World->DestroyWorld(false);
		});

		It("drops the waypoints its holder reaches, and leads on to the next", [this]()
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			AFSSurveyTablet* Tablet = World->SpawnActor<AFSSurveyTablet>();
			Tablet->AddWaypoint({{10000.0, 0.0}, {}});
			Tablet->AddWaypoint({{20000.0, 0.0}, {}});
			Tablet->ArriveAt({5000.0, 0.0});
			TestEqual(TEXT("not there yet"), static_cast<int32>(Tablet->CurrentRoute().Count()), 2);
			Tablet->ArriveAt({10500.0, 900.0});
			const Domain::Route Route = Tablet->CurrentRoute();
			TestTrue(TEXT("on to the next"), Route.Count() == 1 && Route.Next()->At == Domain::WorldPoint{20000.0, 0.0});
			World->DestroyWorld(false);
		});

		It("removes a waypoint by its place in the route, or all of them", [this]()
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			AFSSurveyTablet* Tablet = World->SpawnActor<AFSSurveyTablet>();
			Tablet->AddWaypoint({{0.0, 0.0}, {}});
			Tablet->AddWaypoint({{100.0, 0.0}, RouteIronNode});
			Tablet->AddWaypoint({{200.0, 0.0}, {}});
			Tablet->RemoveWaypoint(1);
			Tablet->RemoveWaypoint(7);
			const Domain::Route Route = Tablet->CurrentRoute();
			TestTrue(TEXT("the node's waypoint is gone"), Route.Count() == 2 && !Route.Waypoints()[1].IsNode());
			Tablet->ClearRoute();
			TestTrue(TEXT("cleared"), Tablet->CurrentRoute().IsEmpty());
			World->DestroyWorld(false);
		});

		It("is kept by its item: the same route comes back from the item's state", [this]()
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			AFSSurveyTablet* Tablet = World->SpawnActor<AFSSurveyTablet>();
			Tablet->AddWaypoint({{1000.0, -2000.0}, RouteIronNode});
			Tablet->AddWaypoint({{-3000.0, 4000.0}, {}});
			const FFSTabletItemState Kept = Tablet->ItemState();
			TestEqual(TEXT("two waypoints kept"), Kept.Route.Num(), 2);
			// Every field the item keeps is saved with the game.
			for (TFieldIterator<FProperty> Field(FFSWaypointRecord::StaticStruct()); Field; ++Field)
			{
				TestTrue(*FString::Printf(TEXT("%s is saved"), *Field->GetName()), Field->HasAnyPropertyFlags(CPF_SaveGame));
			}
			AFSSurveyTablet* Again = World->SpawnActor<AFSSurveyTablet>();
			Again->UseItemState(Kept);
			TestTrue(TEXT("the same route"), Again->CurrentRoute() == Tablet->CurrentRoute());
			World->DestroyWorld(false);
		});

		It("sends its route over the network", [this]()
		{
			// To its owner only (COND_OwnerOnly): the starter project's equipment cannot list its
			// replicated properties outside a network game, so only the flag is checked here.
			const FProperty* Route = AFSSurveyTablet::StaticClass()->FindPropertyByName(TEXT("mRoute"));
			TestTrue(TEXT("replicated"), Route && Route->HasAnyPropertyFlags(CPF_Net));
		});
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

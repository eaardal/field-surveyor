// The Survey Station as a thing in the world: its parts, power, slots, sweeps and charting.

#include "GameObjects/FSSurveyStation.h"

#include "Buildables/FGBuildableSpaceElevator.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "FGPowerConnectionComponent.h"
#include "GameObjects/FSContentRegistration.h"
#include "GameObjects/FSItems.h"
#include "Infrastructure/FSDismantling.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Tests/FSSpecPurse.h"
#include "Misc/AutomationTest.h"
#include "Presentation/FSSurveyStationWidget.h"
#include "Presentation/SFSSurveyScreen.h"
#include "Survey/FSSurveySubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace FieldSurveyor;

namespace
{
	const Domain::ResourceId SweptIron{"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"};

	FString MaterialOf(const UStaticMeshComponent* Mesh)
	{
		const UMaterialInterface* Material = Mesh ? Mesh->GetMaterial(0) : nullptr;
		return Material ? Material->GetPathName() : FString();
	}

	FString LampMaterial(const TCHAR* Name)
	{
		return FString::Printf(TEXT("/FieldSurveyor/Art/Materials/%s.%s"), Name, Name);
	}
}

BEGIN_DEFINE_SPEC(FFSSurveyStationSpec, "FieldSurveyor.SurveyStation",
                  EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	UWorld* World = nullptr;
	AFSSurveySubsystem* Survey = nullptr;
	AFSSurveyStation* Station = nullptr;

	// A station that can sweep: power, an uplink, iron scannable.
	void ReadyToSweep()
	{
		Station->mHasPower = true;
		World->SpawnActor<AFGBuildableSpaceElevator>(AFGBuildableSpaceElevator::StaticClass(), FTransform(FVector(500.0, 0.0, 0.0)));
		Survey->UseScannable(Domain::ResourceSet{SweptIron});
	}
END_DEFINE_SPEC(FFSSurveyStationSpec)

void FFSSurveyStationSpec::Define()
{
	BeforeEach([this]()
	{
		FFSContentRegistration::OnPostEngineInit();
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Survey = World->SpawnActor<AFSSurveySubsystem>();
		Station = World->SpawnActor<AFSSurveyStation>();
	});
	AfterEach([this]() { World->DestroyWorld(false); });

	It("is built from its art: the cabinet with its screen, the dish that turns, and a power socket", [this]()
	{
		auto PathOf = [](const UStaticMeshComponent* Mesh)
		{
			return Mesh && Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetPathName() : FString();
		};
		TestEqual(TEXT("cabinet"), PathOf(Station->CabinetMesh),
		          FString(TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyStation.SM_FSSurveyStation")));
		TestEqual(TEXT("dish"), PathOf(Station->DishMesh), FString(TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyDish.SM_FSSurveyDish")));
		TestTrue(TEXT("the screen is the cabinet's"), PathOf(Station->ScreenMesh).IsEmpty());
		TestTrue(TEXT("the dish turns on its pivot"), Station->DishMesh->GetAttachParent() == Station->DishPivot);
		TestEqual(TEXT("the pivot on the mast, 1.5 times as high as the art is drawn"), Station->DishPivot->GetRelativeLocation().Z, 303.0);
		TestEqual(TEXT("a lamp a tile"), Station->TileLamps.Num(), 36);
		TestEqual(TEXT("the lamp's lens"), PathOf(Station->TileLamps[0]), FString(TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyLamp.SM_FSSurveyLamp")));
		TestEqual(TEXT("the beacon is a lamp too"), PathOf(Station->StatusLamp), PathOf(Station->TileLamps[0]));
		if (const UFGPowerConnectionComponent* Socket = Station->FindComponentByClass<UFGPowerConnectionComponent>();
		    TestNotNull(TEXT("power socket"), Socket))
		{
			// On the roof, so the station can stand with its back to a wall.
			const FVector At = Socket->GetRelativeLocation();
			TestTrue(TEXT("power socket above the roof"), At.Z > 285.0);
			TestTrue(TEXT("power socket within the cabinet's back"), At.X < 60.0);
		}
		TestTrue(TEXT("clearance"), Station->mClearanceData.Num() == 1 && Station->mClearanceData[0].ClearanceBox.IsValid);
	});

	It("stands beside another 2 m away: its clearance and its art within 1 m either side", [this]()
	{
		if (!TestEqual(TEXT("one clearance box"), Station->mClearanceData.Num(), 1))
		{
			return;
		}
		const FBox Clearance = Station->mClearanceData[0].ClearanceBox;
		TestTrue(TEXT("clearance under 1 m either side"), Clearance.Min.Y > -100.0 && Clearance.Max.Y < 100.0);
		// Within a millimetre: the art's floor imports a hair below 0.
		const FBox Art = Station->CabinetMesh->GetStaticMesh()->GetBoundingBox();
		const FBox Roomy = Clearance.ExpandBy(0.1);
		AddInfo(FString::Printf(TEXT("art %s, clearance %s"), *Art.ToString(), *Clearance.ToString()));
		TestTrue(TEXT("the art within its clearance"), Roomy.IsInsideOrOn(Art.Min) && Roomy.IsInsideOrOn(Art.Max));
	});

	It("lights the screen and board from under its hood, and its front from under the board, while it has power", [this]()
	{
		auto LensOf = [this]()
		{
			const int32 Slot = Station->CabinetMesh->GetMaterialIndex(TEXT("MI_FSLampOff"));
			const UMaterialInterface* Material = Slot != INDEX_NONE ? Station->CabinetMesh->GetMaterial(Slot) : nullptr;
			return Material ? Material->GetPathName() : FString();
		};
		Station->UpdateLamps();
		TestFalse(TEXT("off without power"), Station->AreWorkLightsOn());
		TestFalse(TEXT("the hood's spot light off"), Station->HoodLight->GetVisibleFlag());
		TestFalse(TEXT("the board's spot light off"), Station->DeskLight->GetVisibleFlag());
		TestEqual(TEXT("their lenses off"), LensOf(), LampMaterial(TEXT("MI_FSLampOff")));

		Station->mHasPower = true;
		Station->UpdateLamps();
		TestTrue(TEXT("on with power"), Station->AreWorkLightsOn());
		TestTrue(TEXT("the hood's spot light on"), Station->HoodLight->GetVisibleFlag());
		TestTrue(TEXT("the board's spot light on"), Station->DeskLight->GetVisibleFlag());
		TestEqual(TEXT("their lenses lit"), LensOf(), LampMaterial(TEXT("MI_FSWorkLight")));
		TestTrue(TEXT("the hood's shines down"), Station->HoodLight->GetComponentRotation().Vector().Z < -0.9);
		TestTrue(TEXT("the board's shines down"), Station->DeskLight->GetComponentRotation().Vector().Z < -0.9);
		TestTrue(TEXT("the hood's over the screen"), Station->HoodLight->GetRelativeLocation().Z > 139.0 * 1.5 + 55.0 / 2 * 1.5);
		TestTrue(TEXT("the board's under it"), Station->DeskLight->GetRelativeLocation().Z < 92.0 * 1.5);

		Station->mHasPower = false;
		Station->UpdateLamps();
		TestFalse(TEXT("off again when the power goes"), Station->HoodLight->GetVisibleFlag());
		TestEqual(TEXT("its lenses off again"), LensOf(), LampMaterial(TEXT("MI_FSLampOff")));
	});

	It("sets a lamp a tile on its control board in the art's grid, A1 at the user's left by the screen", [this]()
	{
		// Where blender_build.py puts them: it prints them as "FS_MODEL tile lamp".
		const FTransform First = AFSSurveyStation::TileLampTransform(*Domain::Tile::At(0, 0));
		const FTransform Last = AFSSurveyStation::TileLampTransform(*Domain::Tile::At(5, 5));
		TestTrue(TEXT("A1"), First.GetLocation().Equals(FVector(-54.52, -12.0, 162.74), 0.05));
		TestTrue(TEXT("F6"), Last.GetLocation().Equals(FVector(-76.23, 12.0, 152.50), 0.05));
		TestTrue(TEXT("facing up off the slope, towards the user"),
		         First.GetRotation().GetUpVector().Equals(FVector(-0.427, 0.0, 0.904), 0.002));
		TestTrue(TEXT("each lamp where its tile's is"),
		         Station->TileLamps[Domain::Tile::At(3, 2)->Index()]->GetRelativeLocation().Equals(
			         AFSSurveyStation::TileLampTransform(*Domain::Tile::At(3, 2)).GetLocation(), 0.01));
	});

	It("lights the lamp of each charted tile while it has power", [this]()
	{
		const Domain::Tile Charted = *Domain::Tile::At(1, 4);
		const Domain::Tile Uncharted = *Domain::Tile::At(4, 1);
		FFSSpecPurse Payer;
		Payer.CouponCount = 1;
		(void)Station->Chart(Charted, Payer);

		Station->UpdateLamps();
		TestFalse(TEXT("dark without power"), Station->IsTileLampLit(Charted));
		TestEqual(TEXT("its lens off"), MaterialOf(Station->TileLamps[Charted.Index()]), LampMaterial(TEXT("MI_FSLampOff")));

		Station->mHasPower = true;
		Station->UpdateLamps();
		TestTrue(TEXT("lit with power"), Station->IsTileLampLit(Charted));
		TestFalse(TEXT("an uncharted tile's stays dark"), Station->IsTileLampLit(Uncharted));
		TestEqual(TEXT("lit green"), MaterialOf(Station->TileLamps[Charted.Index()]), LampMaterial(TEXT("MI_FSAtlasGlow")));
		TestEqual(TEXT("the other off"), MaterialOf(Station->TileLamps[Uncharted.Index()]), LampMaterial(TEXT("MI_FSLampOff")));
	});

	It("shows on its beacon red without power, amber with nothing to keep up, green keeping tiles up", [this]()
	{
		Station->UpdateLamps();
		TestTrue(TEXT("red"), Station->StatusLight() == Domain::StatusLight::Red);
		TestEqual(TEXT("red lens"), MaterialOf(Station->StatusLamp), LampMaterial(TEXT("MI_FSLampRed")));

		Station->mHasPower = true;
		Station->UpdateLamps();
		TestTrue(TEXT("amber"), Station->StatusLight() == Domain::StatusLight::Amber);
		TestEqual(TEXT("amber lens"), MaterialOf(Station->StatusLamp), LampMaterial(TEXT("MI_FSAtlasLamp")));

		FFSSpecPurse Payer;
		Payer.CouponCount = 1;
		(void)Station->Chart(*Domain::Tile::At(2, 2), Payer);
		Station->UpdateLamps();
		TestTrue(TEXT("green"), Station->StatusLight() == Domain::StatusLight::Green);
		TestEqual(TEXT("green lens"), MaterialOf(Station->StatusLamp), LampMaterial(TEXT("MI_FSAtlasGlow")));
	});

	It("opens the Survey Station screen when used", [this]()
	{
		TestTrue(TEXT("useable"), static_cast<bool>(Station->mIsUseable));
		TestTrue(TEXT("its widget"), Station->mInteractWidgetSoftClass.Get() == UFSSurveyStationWidget::StaticClass());
		const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station);
		TestTrue(TEXT("the screen builds"), Screen->GetChildren()->Num() > 0);
	});

	It("draws 1 MW at rest, 25 MW more for every charted tile, and 100 MW more while it sweeps", [this]()
	{
		TestEqual(TEXT("at rest, nothing charted"), Station->GetIdlePowerConsumption(), 1.f);
		TestEqual(TEXT("sweeping, nothing charted"), Station->GetProducingPowerConsumptionBase(), 101.f);
		TestTrue(TEXT("runs on power"), Station->RunsOnPower());
		TestFalse(TEXT("not sweeping yet"), Station->CanProduce_Implementation());

		FFSSpecPurse Payer;
		Payer.CouponCount = 3;
		(void)Station->Chart(*Domain::Tile::At(0, 0), Payer);
		(void)Station->Chart(*Domain::Tile::At(5, 5), Payer);
		TestEqual(TEXT("at rest, two tiles kept up"), Station->GetIdlePowerConsumption(), 51.f);
		TestEqual(TEXT("sweeping, two tiles kept up"), Station->GetProducingPowerConsumptionBase(), 151.f);
		TestEqual(TEXT("what the screen shows"), Station->PowerDrawMW(), 51.f);
	});

	It("draws 20 MW a charted tile with Efficient Upkeep I, and 15 MW with II", [this]()
	{
		FFSSpecPurse Payer;
		Payer.CouponCount = 3;
		(void)Station->Chart(*Domain::Tile::At(0, 0), Payer);
		(void)Station->Chart(*Domain::Tile::At(5, 5), Payer);
		Survey->UseResearch(Domain::ResearchDone{Domain::Research::EfficientUpkeep1});
		TestEqual(TEXT("Efficient Upkeep I"), Station->GetIdlePowerConsumption(), 41.f);
		Survey->UseResearch(Domain::ResearchDone{Domain::Research::EfficientUpkeep1, Domain::Research::EfficientUpkeep2});
		TestEqual(TEXT("and II"), Station->GetIdlePowerConsumption(), 31.f);
		TestEqual(TEXT("sweeping"), Station->GetProducingPowerConsumptionBase(), 131.f);
	});

	It("sweeps from a Survey Tablet through the nearest station that can, once Remote Sweep is bought", [this]()
	{
		ReadyToSweep();
		Station->SetActorLocation(FVector(10000.0, 0.0, 0.0));
		// Nearer the player, but without power.
		AFSSurveyStation* Unpowered = World->SpawnActor<AFSSurveyStation>(AFSSurveyStation::StaticClass(), FTransform(FVector(1000.0, 0.0, 0.0)));
		Unpowered->mHasPower = false;
		FFSSpecPurse Payer;
		Payer.ShardCount = 1;
		const Domain::WorldPoint Player{0.0, 0.0};

		const Application::SweepOutcome Before = AFSSurveyStation::SweepFromTablet(World, {SweptIron}, Player, Payer);
		TestTrue(TEXT("not before the research"), Before.Result == Application::SweepResult::NoStation);
		TestEqual(TEXT("nothing taken"), Payer.ShardCount, 1);

		Survey->UseResearch(Domain::ResearchDone{Domain::Research::RemoteSweep});
		const AFSSurveyStation::FTabletSweep Check = AFSSurveyStation::CheckTabletSweep(World, {SweptIron}, Survey->Scannable(), Player, 1,
		                                                                                Survey->NowSeconds());
		TestTrue(TEXT("through the powered station"), Check.Station == Station && Check.Check.Result == Application::SweepResult::Started);
		const Application::SweepOutcome After = AFSSurveyStation::SweepFromTablet(World, {SweptIron}, Player, Payer);
		TestTrue(TEXT("started"), After.Result == Application::SweepResult::Started);
		TestEqual(TEXT("the holder's Power Shard taken"), Payer.ShardCount, 0);
		TestTrue(TEXT("the station's arm turns"), Station->IsSweeping());
		TestFalse(TEXT("not the other's"), Unpowered->IsSweeping());

		// Again at once: the only powered station's arm still turns.
		Payer.ShardCount = 1;
		TestTrue(TEXT("the arm still turning"), AFSSurveyStation::SweepFromTablet(World, {SweptIron}, Player, Payer).Result
		                                       == Application::SweepResult::ArmStillTurning);
		TestEqual(TEXT("nothing taken then"), Payer.ShardCount, 1);
	});

	It("tells a Survey Tablet's holder there is no station to sweep through", [this]()
	{
		Station->Destroy();
		Survey->UseScannable(Domain::ResourceSet{SweptIron});
		Survey->UseResearch(Domain::ResearchDone{Domain::Research::RemoteSweep});
		const AFSSurveyStation::FTabletSweep Check = AFSSurveyStation::CheckTabletSweep(World, {SweptIron}, Survey->Scannable(),
		                                                                                Domain::WorldPoint{}, 1, 0.0);
		TestTrue(TEXT("no station"), Check.Check.Result == Application::SweepResult::NoStation && Check.Station == nullptr);
	});

	It("starts sweeps whose blips last 2 minutes once Long-Persistence Phosphor is bought", [this]()
	{
		ReadyToSweep();
		FFSSpecPurse Payer;
		Payer.ShardCount = 2;
		const Application::SweepOutcome Plain = Station->Sweep({SweptIron}, Payer);
		TestTrue(TEXT("30 s without"), Plain.Started && Plain.Started->BlipSeconds == Domain::Sweep::DefaultBlipSeconds);
		Survey->UseResearch(Domain::ResearchDone{Domain::Research::LongPersistencePhosphor});
		Station->mLastSweepStart = -1.0;
		(void)Station->Sweep({SweptIron}, Payer);
		const std::vector<Domain::Sweep> Sweeps = Survey->Sweeps();
		TestTrue(TEXT("2 minutes with, as every player hears of it"),
		         Sweeps.size() == 2 && Sweeps[1].BlipSeconds == Domain::Sweep::PhosphorBlipSeconds);
	});

	It("sweeps from the Space Elevator for one Power Shard the payer carries, and draws power while the arm turns", [this]()
	{
		ReadyToSweep();
		FFSSpecPurse Payer;
		Payer.ShardCount = 3;

		const Application::SweepOutcome Outcome = Station->Sweep({SweptIron}, Payer);
		TestTrue(TEXT("started"), Outcome.Result == Application::SweepResult::Started);
		TestEqual(TEXT("one shard spent"), Payer.ShardCount, 2);
		TestTrue(TEXT("sweeping"), Station->IsSweeping());
		TestTrue(TEXT("producing, so drawing sweep power"), Station->CanProduce_Implementation());
		TestEqual(TEXT("the survey tells everyone"), static_cast<int32>(Survey->Sweeps().size()), 1);

		const Application::SweepOutcome Again = Station->Sweep({SweptIron}, Payer);
		TestTrue(TEXT("not while the arm turns"), Again.Result == Application::SweepResult::ArmStillTurning);
	});

	It("refuses to sweep without power, taking nothing", [this]()
	{
		ReadyToSweep();
		Station->mHasPower = false;
		FFSSpecPurse Payer;
		Payer.ShardCount = 1;
		TestTrue(TEXT("no power"), Station->Sweep({SweptIron}, Payer).Result == Application::SweepResult::NoPower);
		TestEqual(TEXT("shard kept"), Payer.ShardCount, 1);
	});

	It("charts a tile for coupons the payer carries", [this]()
	{
		FFSSpecPurse Payer;
		Payer.CouponCount = 6;
		TestTrue(TEXT("charted"), Station->Chart(*Domain::Tile::At(4, 1), Payer) == Application::ChartResult::Charted);
		TestEqual(TEXT("the first tile's 1 coupon taken"), Payer.CouponCount, 5);
		TestEqual(TEXT("nothing kept in the station"), Station->Coupons(), 0);
		TestTrue(TEXT("charted for the whole save"), Survey->Charted().IsCharted(*Domain::Tile::At(4, 1)));
		TestTrue(TEXT("not twice"), Station->Chart(*Domain::Tile::At(4, 1), Payer) == Application::ChartResult::AlreadyCharted);
	});

	It("hands credit left from earlier builds back when dismantled", [this]()
	{
		Station->AddCoupons(12);
		Station->AddPowerItems(Domain::PowerItem::PowerShard, 3);
		// The refund turns these into inventory stacks, whose constructors the starter project stubs.
		const TArray<FItemAmount> Held = Station->HeldCredit();
		TestEqual(TEXT("two kinds"), Held.Num(), 2);
		int32 Coupons = 0;
		int32 Shards = 0;
		for (const FItemAmount& Amount : Held)
		{
			Coupons += Amount.ItemClass == FSItems::Coupon() ? Amount.Amount : 0;
			Shards += Amount.ItemClass == FSItems::PowerItem(Domain::PowerItem::PowerShard) ? Amount.Amount : 0;
		}
		TestEqual(TEXT("coupons"), Coupons, 12);
		TestEqual(TEXT("shards"), Shards, 3);
		TArray<FInventoryStack> Refund;
		Station->GetDismantleRefund_Implementation(Refund, false);
		TestTrue(TEXT("in the refund"), Refund.Num() >= 2);
	});

	It("hands its print over itself when dismantled, so that a full inventory cannot blank it", [this]()
	{
		// An item of some class: the starter project's FInventoryItem constructor is a stub.
		FInventoryItem Print;
		if (FObjectPropertyBase* ItemClass = FindFProperty<FObjectPropertyBase>(FInventoryItem::StaticStruct(), TEXT("ItemClass")))
		{
			ItemClass->SetObjectPropertyValue_InContainer(&Print, UFGItemDescriptor::StaticClass());
		}
		TArray<FInventoryStack> Empty;
		Station->GetDismantleRefund_Implementation(Empty, false);
		Station->SetPrint(Print);
		TestTrue(TEXT("a print in the tray"), Station->HasPrint());

		// A preview of the refund lists the print.
		TArray<FInventoryStack> Previewed;
		Station->GetDismantleRefund_Implementation(Previewed, false);
		TestEqual(TEXT("previewed with the print"), Previewed.Num(), Empty.Num() + 1);
		TestFalse(TEXT("no one dismantling"), FFSDismantling::IsDismantling());
		{
			// Dismantled, the refund leaves it out, and the station hands it over. The starter
			// project's inventory takes nothing, as a full one would: the print goes in a crate.
			const FFSDismantling::FScope Dismantling(nullptr, nullptr);
			TestTrue(TEXT("dismantling"), FFSDismantling::IsDismantling());
			TArray<FInventoryStack> Refund;
			Station->GetDismantleRefund_Implementation(Refund, false);
			TestEqual(TEXT("the refund leaves the print out"), Refund.Num(), Empty.Num());
			Station->HandPrintOver(FFSDismantling::Inventory(), FFSDismantling::Player());
			TestFalse(TEXT("handed over"), Station->HasPrint());
		}
		TestFalse(TEXT("done dismantling"), FFSDismantling::IsDismantling());
	});

	It("never holds less than nothing", [this]()
	{
		Station->AddCoupons(-5);
		Station->AddPowerItems(Domain::PowerItem::PurpleSlug, -1);
		TestEqual(TEXT("coupons"), Station->Coupons(), 0);
		TestEqual(TEXT("slugs"), Station->Count(Domain::PowerItem::PurpleSlug), 0);
	});
}

#endif

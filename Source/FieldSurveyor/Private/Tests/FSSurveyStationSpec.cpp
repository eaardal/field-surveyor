// The Survey Station as a thing in the world: its parts, power, slots, sweeps and charting.

#include "GameObjects/FSSurveyStation.h"

#include "Buildables/FGBuildableSpaceElevator.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "FGPowerConnectionComponent.h"
#include "GameObjects/FSContentRegistration.h"
#include "GameObjects/FSItems.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"
#include "Presentation/FSSurveyStationWidget.h"
#include "Presentation/SFSSurveyScreen.h"
#include "Survey/FSSurveySubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace FieldSurveyor;

namespace
{
	const Domain::ResourceId SweptIron{"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"};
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
		TestEqual(TEXT("the pivot on the mast"), Station->DishPivot->GetRelativeLocation().Z, 202.0);
		TestNotNull(TEXT("power socket"), Station->FindComponentByClass<UFGPowerConnectionComponent>());
		TestTrue(TEXT("clearance"), Station->mClearanceData.Num() == 1 && Station->mClearanceData[0].ClearanceBox.IsValid);
	});

	It("opens the Survey Station screen when used", [this]()
	{
		TestTrue(TEXT("useable"), static_cast<bool>(Station->mIsUseable));
		TestTrue(TEXT("its widget"), Station->mInteractWidgetSoftClass.Get() == UFSSurveyStationWidget::StaticClass());
		const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station);
		TestTrue(TEXT("the screen builds"), Screen->GetChildren()->Num() > 0);
	});

	It("draws 1 MW at rest and 100 MW while it sweeps", [this]()
	{
		TestEqual(TEXT("at rest"), Station->GetIdlePowerConsumption(), 1.f);
		TestEqual(TEXT("sweeping"), Station->mPowerConsumption, 100.f);
		TestFalse(TEXT("not sweeping yet"), Station->CanProduce_Implementation());
	});

	It("sweeps from the Space Elevator for one Power Slug, and draws power while the arm turns", [this]()
	{
		ReadyToSweep();
		Station->AddPowerItems(Domain::PowerItem::YellowSlug, 2);
		Station->AddPowerItems(Domain::PowerItem::BlueSlug, 1);

		const Application::SweepOutcome Outcome = Station->Sweep({SweptIron});
		TestTrue(TEXT("started"), Outcome.Result == Application::SweepResult::Started);
		TestEqual(TEXT("the blue slug spent first"), Station->Count(Domain::PowerItem::BlueSlug), 0);
		TestEqual(TEXT("the yellow ones kept"), Station->Count(Domain::PowerItem::YellowSlug), 2);
		TestTrue(TEXT("sweeping"), Station->IsSweeping());
		TestTrue(TEXT("producing, so drawing sweep power"), Station->CanProduce_Implementation());
		TestEqual(TEXT("the survey tells everyone"), static_cast<int32>(Survey->Sweeps().size()), 1);

		const Application::SweepOutcome Again = Station->Sweep({SweptIron});
		TestTrue(TEXT("not while the arm turns"), Again.Result == Application::SweepResult::ArmStillTurning);
	});

	It("refuses to sweep without power, taking nothing", [this]()
	{
		ReadyToSweep();
		Station->mHasPower = false;
		Station->AddPowerItems(Domain::PowerItem::BlueSlug, 1);
		TestTrue(TEXT("no power"), Station->Sweep({SweptIron}).Result == Application::SweepResult::NoPower);
		TestEqual(TEXT("slug kept"), Station->Count(Domain::PowerItem::BlueSlug), 1);
	});

	It("charts a tile from its Coupon slot", [this]()
	{
		Station->AddCoupons(6);
		TestTrue(TEXT("charted"), Station->Chart(*Domain::Tile::At(4, 1)) == Application::ChartResult::Charted);
		TestEqual(TEXT("one coupon left"), Station->Coupons(), 1);
		TestTrue(TEXT("charted for the whole save"), Survey->Charted().IsCharted(*Domain::Tile::At(4, 1)));
		TestTrue(TEXT("not twice"), Station->Chart(*Domain::Tile::At(4, 1)) == Application::ChartResult::AlreadyCharted);
	});

	It("hands its credit back when dismantled", [this]()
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

	It("never holds less than nothing", [this]()
	{
		Station->AddCoupons(-5);
		Station->AddPowerItems(Domain::PowerItem::PurpleSlug, -1);
		TestEqual(TEXT("coupons"), Station->Coupons(), 0);
		TestEqual(TEXT("slugs"), Station->Count(Domain::PowerItem::PurpleSlug), 0);
	});
}

#endif

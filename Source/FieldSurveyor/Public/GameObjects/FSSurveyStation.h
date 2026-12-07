#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "ItemAmount.h"

#include "Application/StationCommands.h"
#include "Domain/PowerSlot.h"
#include "Domain/Tile.h"

#include "FSSurveyStation.generated.h"

class UFGInventoryComponent;
class UFGPowerConnectionComponent;
class UStaticMeshComponent;

// The Survey Station: a radar cabinet with a dish on top. Its use key opens the Survey Map. It
// sweeps the planet from the Space Elevator, drawing 100 MW while its arm turns (1 MW at rest),
// and charts tiles. Its Coupon slot and Power slot hold the player's credit (counts, saved and
// replicated with the building) until it is spent or taken back; dismantling hands it back.
UCLASS()
class FIELDSURVEYOR_API AFSSurveyStation : public AFGBuildableFactory
{
	GENERATED_BODY()

	friend class FFSSurveyStationSpec;

public:
	AFSSurveyStation();

	// Fills in what needs game or engine assets (meshes, clearance) on the class defaults, once
	// after engine init; each new station copies them in its constructor.
	static void ConfigureDefaults();

	static constexpr float IdlePowerMW = 1.f;
	static constexpr float SweepPowerMW = 100.f;

	// --- The slots

	int32 Coupons() const { return mCoupons; }
	FieldSurveyor::Domain::PowerSlotContents PowerItems() const;
	int32 Count(FieldSurveyor::Domain::PowerItem Item) const;

	// On the server: moves every coupon, Power Slug and Power Shard from the inventory into the
	// slots. Returns how many items moved.
	int32 InsertFrom(UFGInventoryComponent* Inventory);
	// On the server: moves what the slots hold back into the inventory, as far as there is room.
	// Returns how many items moved.
	int32 TakeBackTo(UFGInventoryComponent* Inventory);
	// On the server: adds to the slots, or takes from them (the station's credit, FFSStationCredit).
	void AddCoupons(int32 Count);
	void AddPowerItems(FieldSurveyor::Domain::PowerItem Item, int32 Count);
	// What the slots hold, as the game's items: handed back when the station is dismantled.
	TArray<FItemAmount> HeldCredit() const;

	// --- Sweeping and charting, on the server

	FieldSurveyor::Application::SweepConditions SweepConditions() const;
	FieldSurveyor::Application::SweepOutcome Sweep(const FieldSurveyor::Domain::ResourceSet& Chosen);
	FieldSurveyor::Application::ChartResult Chart(FieldSurveyor::Domain::Tile Tile);

	// While its arm turns.
	bool IsSweeping() const;
	// Fires when the slots or the sweep change, on the server and on clients.
	FSimpleMulticastDelegate OnChanged;

	// AFGBuildableFactory: the big draw while sweeping.
	virtual float GetIdlePowerConsumption() const override { return IdlePowerMW; }
	virtual bool CanProduce_Implementation() const override { return IsSweeping(); }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void GetDismantleRefund_Implementation(TArray<FInventoryStack>& out_refund, bool noBuildCostEnabled) const override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Survey Station")
	TObjectPtr<UStaticMeshComponent> CabinetMesh;

	UPROPERTY(VisibleAnywhere, Category = "Survey Station")
	TObjectPtr<UStaticMeshComponent> ScreenMesh;

	// Turns while the station sweeps.
	UPROPERTY(VisibleAnywhere, Category = "Survey Station")
	TObjectPtr<USceneComponent> DishPivot;

	UPROPERTY(VisibleAnywhere, Category = "Survey Station")
	TObjectPtr<UStaticMeshComponent> DishMesh;

	UPROPERTY(VisibleAnywhere, Category = "Survey Station")
	TObjectPtr<UFGPowerConnectionComponent> PowerConnection;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Slots)
	int32 mCoupons = 0;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Slots)
	int32 mBlueSlugs = 0;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Slots)
	int32 mPowerShards = 0;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Slots)
	int32 mYellowSlugs = 0;
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Slots)
	int32 mPurpleSlugs = 0;

	// Server time of this station's last sweep; below 0 for none. Not saved: server time starts
	// again with every session.
	UPROPERTY(ReplicatedUsing = OnRep_LastSweep)
	double mLastSweepStart = -1.0;

private:
	UFUNCTION()
	void OnRep_Slots();
	UFUNCTION()
	void OnRep_LastSweep();

	int32& CountRef(FieldSurveyor::Domain::PowerItem Item);
	void Changed();
	double NowSeconds() const;
	// Turns the dish while the arm turns, from a timer on every machine.
	void StartDish();
	void TurnDish();

	FTimerHandle DishTimer;
};

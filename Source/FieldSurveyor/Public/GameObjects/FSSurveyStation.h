#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "FGInventoryComponent.h"
#include "ItemAmount.h"

#include "Application/StationCommands.h"
#include "Domain/PowerItems.h"
#include "Domain/Tile.h"

#include "FSSurveyStation.generated.h"

class UFGInventoryComponent;
class UFGPowerConnectionComponent;
class UStaticMeshComponent;

// The Survey Station: a radar cabinet with a dish on top. Its use key opens the Survey Map. It
// sweeps the planet from the Space Elevator, drawing 100 MW while its arm turns (1 MW at rest),
// and charts tiles. The player pays for each at the button, from what they carry.
//
// Builds before payment at the button kept a player's credit in the station: what one still
// holds (counts, saved and replicated with the building) is taken back from its screen, or
// handed back when it is dismantled.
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

	// --- Credit left from builds before payment at the button

	int32 Coupons() const { return mCoupons; }
	FieldSurveyor::Domain::PowerItemCounts PowerItems() const;
	int32 Count(FieldSurveyor::Domain::PowerItem Item) const;
	// On the server: moves the credit back into the inventory, as far as there is room. Returns
	// how many items moved.
	int32 TakeBackTo(UFGInventoryComponent* Inventory);
	// On the server: adds to the credit, or takes from it.
	void AddCoupons(int32 Count);
	void AddPowerItems(FieldSurveyor::Domain::PowerItem Item, int32 Count);
	// The credit, as the game's items: handed back when the station is dismantled.
	TArray<FItemAmount> HeldCredit() const;

	// --- The Print tray: one Field Architect Flowsheet Print, kept whole until taken back

	bool HasPrint() const { return mPrint.IsValid(); }
	// The Flowsheet the print in the tray shows; empty without one.
	FString PrintFlowsheet() const;
	// On the server: moves the first Flowsheet Print in the inventory into the tray, after giving
	// back the one there. False when there is none, or no room for the old one.
	bool InsertPrintFrom(UFGInventoryComponent* Inventory);
	// On the server: gives the print back, when the inventory has room.
	bool TakePrintBackTo(UFGInventoryComponent* Inventory);
	// Puts an item in the tray, or empties it (an invalid item).
	void SetPrint(const FInventoryItem& Print);

	// --- Sweeping and charting, on the server, paid from the payer's purse (FFSInventoryPurse)

	FieldSurveyor::Application::SweepConditions SweepConditions() const;
	FieldSurveyor::Application::SweepOutcome Sweep(const FieldSurveyor::Domain::ResourceSet& Chosen,
	                                               FieldSurveyor::Application::Purse& Payer);
	FieldSurveyor::Application::ChartResult Chart(FieldSurveyor::Domain::Tile Tile, FieldSurveyor::Application::Purse& Payer);

	// While its arm turns.
	bool IsSweeping() const;
	// Fires when the credit, the Print tray or the sweep change, on the server and on clients.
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

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Slots)
	FInventoryItem mPrint;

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

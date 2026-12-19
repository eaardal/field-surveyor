#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "FGInventoryComponent.h"
#include "ItemAmount.h"

#include "Application/StationCommands.h"
#include "Domain/PowerItems.h"
#include "Domain/StationPower.h"
#include "Domain/StatusLight.h"
#include "Domain/Tile.h"

#include "FSSurveyStation.generated.h"

class UFGInventoryComponent;
class UFGPowerConnectionComponent;
class USpotLightComponent;
class UStaticMeshComponent;

// The Survey Station: a radar cabinet with a dish on top. Its use key opens the Survey Map. It
// sweeps the planet from the Space Elevator and charts tiles; the player pays for each at the
// button, from what they carry. It keeps every charted tile up: 1 MW at rest and 25 MW for every
// charted tile (less with Efficient Upkeep), and 100 MW more while a sweep's arm turns
// (Domain::StationDrawMW). Its control board has a lamp for each of the 6 x 6 tiles, lit while
// the tile is charted, and its roof a status beacon (Domain::StationStatusLight). With power, work
// lights under the hood and under the control board shine down on the screen, the board and the
// front's slots.
//
// Builds before payment at the button kept a player's credit in the station: what one still
// holds (counts, saved and replicated with the building) is taken back from its screen, or
// handed back when it is dismantled. Builds with the Field Architect link kept a Flowsheet Print in
// a Print tray: one still there is handed back, whole, when the station is dismantled.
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

	static constexpr float SweepPowerMW = static_cast<float>(FieldSurveyor::Domain::StationPower::SweepMW);

	// What the station draws now, at rest or sweeping: more for every charted tile.
	float PowerDrawMW() const;
	float PowerDrawMW(bool bSweeping) const;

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

	// --- The Print tray of builds with the Field Architect link: a print left there, kept whole

	bool HasPrint() const { return mPrint.IsValid(); }
	// On the server: gives the print back, when the inventory has room.
	bool TakePrintBackTo(UFGInventoryComponent* Inventory);
	// On the server, as the station is dismantled: gives the print, whole, to the inventory, or
	// without room drops it beside the station in a crate. The game's refund would lose its
	// Flowsheet when the inventory is full: it rebuilds what does not fit from item class and count.
	void HandPrintOver(UFGInventoryComponent* Inventory, class AFGCharacterPlayer* Player);
	// Puts an item in the tray, or empties it (an invalid item).
	void SetPrint(const FInventoryItem& Print);

	// --- Sweeping and charting, on the server, paid from the payer's purse (FFSInventoryPurse)

	FieldSurveyor::Application::SweepConditions SweepConditions() const;
	FieldSurveyor::Application::SweepOutcome Sweep(const FieldSurveyor::Domain::ResourceSet& Chosen,
	                                               FieldSurveyor::Application::Purse& Payer);
	FieldSurveyor::Application::ChartResult Chart(FieldSurveyor::Domain::Tile Tile, FieldSurveyor::Application::Purse& Payer);

	// While its arm turns.
	bool IsSweeping() const;

	// --- Remote Sweep: a Survey Tablet's sweep, which goes through a station

	struct FTabletSweep
	{
		FieldSurveyor::Application::RemoteSweepCheck Check;
		// The station it goes through; none when there is none.
		AFSSurveyStation* Station = nullptr;
	};
	// The station a tablet's sweep would go through, for a player at the point who carries this
	// many Power Shards, and what it would get (FieldSurveyor::Application::CheckRemoteSweep).
	static FTabletSweep CheckTabletSweep(const UWorld* World, const FieldSurveyor::Domain::ResourceSet& Chosen,
	                                     const FieldSurveyor::Domain::ResourceSet& Scannable,
	                                     FieldSurveyor::Domain::WorldPoint Player, int32 PowerShards, double NowSeconds);
	// On the server: starts it through that station, paid from the payer, once Remote Sweep is
	// bought. The holder pays the Power Shard; the station draws the power.
	static FieldSurveyor::Application::SweepOutcome SweepFromTablet(const UWorld* World,
	                                                                const FieldSurveyor::Domain::ResourceSet& Chosen,
	                                                                FieldSurveyor::Domain::WorldPoint Player,
	                                                                FieldSurveyor::Application::Purse& Payer);

	// --- The lamps, which each machine lights for itself from what replicates (the charted tiles,
	// the power, the sweep)

	// Where a tile's lamp stands on the control board, facing up off its slope: column A (the
	// west) at the user's left, row 1 (the north) by the screen.
	static FTransform TileLampTransform(FieldSurveyor::Domain::Tile Tile);
	bool IsTileLampLit(FieldSurveyor::Domain::Tile Tile) const;
	FieldSurveyor::Domain::StatusLight StatusLight() const { return ShownStatus; }
	// The work lights under the hood and under the control board: on while the station has power.
	bool AreWorkLightsOn() const { return bWorkLightsOn; }
	// Lights the lamps as things are now; a timer does it ten times a second.
	void UpdateLamps();
	// Fires when the credit, the Print tray or the sweep change, on the server and on clients.
	FSimpleMulticastDelegate OnChanged;

	// AFGBuildableFactory: the station "produces" while its arm turns, drawing the sweep's power.
	// The game sets a factory's draw only as it starts or stops producing, so the station sets it
	// again when the charted tiles change (UpdatePowerDraw).
	virtual float GetIdlePowerConsumption() const override { return PowerDrawMW(false); }
	virtual float GetProducingPowerConsumptionBase() const override { return PowerDrawMW(true); }
	virtual bool CanProduce_Implementation() const override { return IsSweeping(); }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	// The build cost and the credit, and the print first. A station being dismantled leaves the
	// print out, and hands it over itself (Dismantle_Implementation, FFSDismantling).
	virtual void GetDismantleRefund_Implementation(TArray<FInventoryStack>& out_refund, bool noBuildCostEnabled) const override;
	virtual void Dismantle_Implementation() override;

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

	// One a tile, in tile index order.
	UPROPERTY(VisibleAnywhere, Category = "Survey Station")
	TArray<TObjectPtr<UStaticMeshComponent>> TileLamps;

	UPROPERTY(VisibleAnywhere, Category = "Survey Station")
	TObjectPtr<UStaticMeshComponent> StatusLamp;

	// Shine down from the work lights' lenses: on the screen and the board, and on the front.
	UPROPERTY(VisibleAnywhere, Category = "Survey Station")
	TObjectPtr<USpotLightComponent> HoodLight;
	UPROPERTY(VisibleAnywhere, Category = "Survey Station")
	TObjectPtr<USpotLightComponent> DeskLight;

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
	// On the server: sets the power grid's draw to what the station needs now.
	void UpdatePowerDraw();
	// Turns the work lights' spot lights and lenses on or off.
	void LightWorkLights(bool bOn);

	FTimerHandle DishTimer;
	FTimerHandle PowerTimer;
	FTimerHandle LampTimer;
	// What the lamps show, so their materials change only when that does.
	uint64 LitTiles = 0;
	FieldSurveyor::Domain::StatusLight ShownStatus = FieldSurveyor::Domain::StatusLight::Off;
	bool bLampsLit = false;
	bool bWorkLightsOn = false;
};

#pragma once

#include "CoreMinimal.h"
#include "FGSaveInterface.h"
#include "Subsystem/ModSubsystem.h"
#include "Survey/FSSurveyRecords.h"

#include "Application/StationCommands.h"
#include "Domain/ChartedTiles.h"
#include "Domain/Node.h"
#include "Domain/PinBoard.h"
#include "Domain/SurveyGrid.h"
#include "Domain/Sweep.h"

#include <optional>
#include <set>
#include <vector>

#include "Application/PinCommands.h"
#include "Survey/FSModConfiguration.h"
#include "FSSurveySubsystem.generated.h"

// The save's survey, shared by every Survey Station and Survey Tablet: which tiles are charted, the
// pins, and the sweeps of the last 40 seconds. The server's is the one that changes; SML spawns it
// there and replicates it to every client (36 tile flags and the pins are small enough for plain
// replicated properties). Clients ask the server for changes through their UFSSurveyRemote.
//
// It also reads the world for the screens: the nodes (with the server's claimed state, which it
// replicates as one bit per node, since far nodes do not replicate to clients), the map's grid,
// the uplink and what the player can sweep for.
UCLASS()
class FIELDSURVEYOR_API AFSSurveySubsystem : public AModSubsystem, public IFGSaveInterface
{
	GENERATED_BODY()

	friend class FFSSurveySubsystemSpec;

public:
	AFSSurveySubsystem();

	// The world's subsystem, or null before SML has spawned it (or before it replicated, on a
	// client).
	static AFSSurveySubsystem* Get(const UObject* WorldContext);

	// --- What the map shows

	FieldSurveyor::Domain::ChartedTiles Charted() const;
	const FieldSurveyor::Domain::PinBoard& Pins() const { return PinBoard; }
	// Changes with every pin change; Field Architect reads it to know when to ask again.
	int64 PinRevision() const { return mPinRevision; }

	// Every node, well and geyser, in id order; read from the world on first ask.
	const std::vector<FieldSurveyor::Domain::Node>& Nodes();
	// Reads them again: claimed state changes as players build extractors.
	void RefreshNodes();

	FieldSurveyor::Domain::SurveyGrid Grid();
	std::optional<FieldSurveyor::Domain::WorldPoint> Uplink() const;
	FieldSurveyor::Domain::ResourceSet Scannable();
	// Holds what can be swept for to this, in place of the game's (a spec's: the editor's unlock
	// subsystem is a stub); empty: the game's.
	void UseScannable(std::optional<FieldSurveyor::Domain::ResourceSet> Resources) { ScannableOverride = std::move(Resources); }
	// The sweeps still showing blips.
	std::vector<FieldSurveyor::Domain::Sweep> Sweeps() const;
	// Server time, which sweeps are timed in.
	double NowSeconds() const;

	// Coupons to chart the next tile: 1 for the first, 1 more for each after, up to the most a
	// tile costs (Domain::NextTilePrice).
	int32 TilePrice() const;
	// The most a tile costs (the mod setting, 5 by default).
	int32 MostTilePrice() const { return mTilePrice; }

	// --- Changes, on the server only (the station and UFSSurveyRemote call these)

	FieldSurveyor::Application::ChartResult ChartTile(FieldSurveyor::Domain::Tile Tile,
	                                                  FieldSurveyor::Application::Purse& Credit);
	// Starts a sweep from the uplink, and tells every player of it.
	FieldSurveyor::Application::SweepOutcome StartSweep(const FieldSurveyor::Domain::ResourceSet& Chosen,
	                                                    const FieldSurveyor::Application::SweepConditions& Conditions,
	                                                    FieldSurveyor::Application::Purse& Credit);
	FieldSurveyor::Domain::PinResult PinNode(const FieldSurveyor::Domain::NodeId& Node,
	                                         const FieldSurveyor::Domain::PinTarget& Target);
	bool Unpin(const FieldSurveyor::Domain::NodeId& Node);
	// For pins of Flowsheets and Source nodes Field Architect reports gone.
	// Pins the node to a Source node, as Field Architect describes the Flowsheet now: only a node
	// of the Source node's resource. NoSuchSource when Field Architect cannot say.
	FieldSurveyor::Application::PinToSourceResult PinToSource(const FieldSurveyor::Domain::NodeId& Node,
		const FieldSurveyor::Domain::FlowsheetId& Flowsheet, const FieldSurveyor::Domain::SourceNodeId& Source);
	// Asks Field Architect about every Flowsheet with pins, and drops the pins of Flowsheets and
	// Source nodes it reports gone. Pins wait while it is not installed. True when pins dropped.
	bool ReconcileWithFieldArchitect();
	int32 DropFlowsheet(const FieldSurveyor::Domain::FlowsheetId& Flowsheet);
	int32 KeepSourceNodes(const FieldSurveyor::Domain::FlowsheetId& Flowsheet,
	                      const std::set<FieldSurveyor::Domain::SourceNodeId>& Existing);

	// Fires on every change, on the server and (once it replicates) on clients.
	FSimpleMulticastDelegate OnChanged;

	// IFGSaveInterface
	virtual bool ShouldSave_Implementation() const override { return HasAuthority(); }
	virtual void PostLoadGame_Implementation(int32 SaveVersion, int32 GameVersion) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void Init() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void OnRep_Charted();
	UFUNCTION()
	void OnRep_Pins();
	UFUNCTION()
	void OnRep_Sweeps();
	UFUNCTION()
	void OnRep_Claimed();

	// After a pin change on the server: the records for the save and the clients.
	void WritePins();
	void LoadPins();
	void Changed();
	// Every few seconds on the server: drops sweeps that are over, publishes claimed state.
	void Tick5s();

public:
	// "Pins for a Flowsheet", for Field Architect, which calls it through reflection with versioned
	// JSON (FFSFieldArchitectLink, Docs/FieldArchitectLink.md): each Source node's pinned nodes,
	// with the pin revision.
	UFUNCTION()
	FString PinsForFlowsheet(const FString& Request);

private:
	// On the server: the host's settings into the replicated fields.
	void ReadSettings();
	void PublishClaimed();
	// On a client: the server's claimed state over the nodes read here.
	void ApplyClaimed();

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Charted)
	int64 mChartedTiles = 0;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Pins)
	TArray<FFSPinRecord> mPins;

	// Saved, so it counts on across loads.
	UPROPERTY(SaveGame, Replicated)
	int64 mPinRevision = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Sweeps)
	TArray<FFSSweepRecord> mSweeps;

	// One bit per node in id order, and how many nodes the server read (a client uses the bits
	// only when it reads as many).
	UPROPERTY(ReplicatedUsing = OnRep_Claimed)
	TArray<uint8> mClaimedBits;
	UPROPERTY(Replicated)
	int32 mClaimedNodeCount = 0;

	// The host's most a tile costs (UFSModConfiguration), so every player sees what charting costs.
	UPROPERTY(Replicated)
	int32 mTilePrice = UFSModConfiguration::DefaultTilePrice;

	FieldSurveyor::Domain::PinBoard PinBoard;
	std::optional<FieldSurveyor::Domain::ResourceSet> ScannableOverride;
	std::vector<FieldSurveyor::Domain::Node> NodeCache;
	bool bNodesRead = false;
	FTimerHandle Timer;
};

#pragma once

#include "CoreMinimal.h"
#include "FGSaveInterface.h"
#include "Subsystem/ModSubsystem.h"
#include "Infrastructure/FSWorldReader.h"
#include "Survey/FSSurveyRecords.h"

#include "Application/StationCommands.h"
#include "Domain/ChartedTiles.h"
#include "Domain/Node.h"
#include "Domain/PinBoard.h"
#include "Domain/Research.h"
#include "Domain/SurveyGrid.h"
#include "Domain/Sweep.h"

#include <map>
#include <optional>
#include <vector>

#include "Survey/FSModConfiguration.h"
#include "FSSurveySubsystem.generated.h"

// The save's survey, shared by every Survey Station and Survey Tablet: which tiles are charted, the
// pins, and the sweeps of the last 40 seconds. The server's is the one that changes; SML spawns it
// there and replicates it to every client (36 tile flags and the pins are small enough for plain
// replicated properties). Clients ask the server for changes through their UFSSurveyRemote.
//
// Nothing in the game pins nodes now that the Flowsheet link with Field Architect is gone: the
// survey keeps the pins a save already holds, untouched.
//
// It also reads the world for the screens: the nodes (with the server's claimed state, which it
// replicates as one bit per node, since far nodes do not replicate to clients), the map's grid,
// the uplink and what the player can sweep for.
//
// And the finds (Power Slugs, Somersloops, Mercer Spheres, crash sites) from the game's own
// planet-wide lists, each taken once picked up or looted: the server replicates that as one bit
// per find, apart from the nodes', so that a client without the game's lists loses only the finds.
//
// And it keeps, with the save, the nodes players have seen: come within Domain::SightRangeCm of,
// or seen on the game's own map (a Resource Scanner's ping, a Radar Tower's reach). The Survey Map
// shows those wherever they are. It replicates them as one bit per node, as the claimed state.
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
	// Changes with every pin change.
	int64 PinRevision() const { return mPinRevision; }

	// Every node, well and geyser, in id order; read from the world on first ask.
	const std::vector<FieldSurveyor::Domain::Node>& Nodes();
	// Reads them again: claimed state changes as players build extractors.
	void RefreshNodes();
	// Every find, in id order: read from the world on first ask, its taken state kept up every few
	// seconds (on a client, as the server sends it).
	const std::vector<FieldSurveyor::Domain::Node>& Finds();
	// On the server: reads what is taken again, and tells the clients.
	void RefreshFinds();
	// Holds the finds to these, in place of the game's lists (a spec's); empty: the game's.
	void UseFinds(std::optional<std::vector<FFSFind>> Finds);

	// What Extractor Telemetry shows: the building on each claimed node, by node id, as the server
	// last read it. None until the research is bought.
	const std::map<FieldSurveyor::Domain::NodeId, FieldSurveyor::Domain::ExtractorReading>& ExtractorReadings();
	// On the server: reads the buildings again, and tells the clients, once the research is bought.
	void RefreshExtractors();
	// Holds the buildings to these, in place of the world's (a spec's); empty: the world's.
	void UseExtractors(std::optional<std::vector<FFSExtractorRead>> Built) { ExtractorsOverride = std::move(Built); }

	// --- The nodes players have seen, on the server

	// Every second: the nodes near each player, and the ones the game's map shows. On a client, it
	// asks the server to keep the ones its own scanner pinged (through UFSSurveyRemote).
	void LookAround();
	// Keeps the nodes in sight of a player at the point (Domain::IsInSight), and tells the clients.
	// True when one was new.
	bool SeeNear(FieldSurveyor::Domain::WorldPoint Player);
	// Keeps these nodes as seen, those that are nodes the survey knows. True when one was new.
	bool SeeNodes(const std::vector<FieldSurveyor::Domain::NodeId>& Nodes);
	bool HasSeen(const FieldSurveyor::Domain::NodeId& Node) const;

	// The Field Survey research bought in this save (UFSResearch), as the schematic manager says.
	FieldSurveyor::Domain::ResearchDone Research() const;
	// Holds the research done to this, in place of the game's (a spec's); empty: the game's.
	void UseResearch(std::optional<FieldSurveyor::Domain::ResearchDone> Done) { ResearchOverride = Done; }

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
	void OnRep_NodeStates();
	UFUNCTION()
	void OnRep_FindStates();
	UFUNCTION()
	void OnRep_Extractors();

	// After a pin change on the server: the records for the save and the clients.
	void WritePins();
	void LoadPins();
	void Changed();
	// Every few seconds on the server: drops sweeps that are over, publishes claimed state.
	void Tick5s();

	// On the server: the host's settings into the replicated fields.
	void ReadSettings();
	// The claimed and seen states, as bits for the clients.
	void PublishNodeStates();
	// On a client: the server's claimed and seen states over the nodes read here.
	void ApplyNodeStates();
	// Reads the finds, until the game's lists have been filled.
	void ReadFinds();
	// On a client: the server's taken states over the finds read here.
	void ApplyFindStates();
	// On the server: the saved seen nodes into the lookup and the nodes read.
	void LoadSeen();
	bool MarkSeen(size_t Index);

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
	UPROPERTY(ReplicatedUsing = OnRep_NodeStates)
	TArray<uint8> mClaimedBits;
	UPROPERTY(ReplicatedUsing = OnRep_NodeStates)
	TArray<uint8> mSeenBits;
	UPROPERTY(Replicated)
	int32 mNodeCount = 0;

	// One bit per find in id order, set once it is taken, and how many finds the server read.
	UPROPERTY(ReplicatedUsing = OnRep_FindStates)
	TArray<uint8> mTakenBits;
	UPROPERTY(ReplicatedUsing = OnRep_FindStates)
	int32 mFindCount = 0;

	// The buildings on claimed nodes, for Extractor Telemetry; empty without it.
	UPROPERTY(ReplicatedUsing = OnRep_Extractors)
	TArray<FFSExtractorRecord> mExtractors;

	// The nodes players have seen, by path, for the save.
	UPROPERTY(SaveGame)
	TArray<FString> mSeenNodes;

	// The host's most a tile costs (UFSModConfiguration), so every player sees what charting costs.
	UPROPERTY(Replicated)
	int32 mTilePrice = UFSModConfiguration::DefaultTilePrice;

	FieldSurveyor::Domain::PinBoard PinBoard;
	std::optional<FieldSurveyor::Domain::ResourceSet> ScannableOverride;
	std::optional<FieldSurveyor::Domain::ResearchDone> ResearchOverride;
	mutable FieldSurveyor::Domain::ResearchDone ResearchCache;
	mutable double ResearchReadAt = 0.0;
	mutable bool bResearchRead = false;
	// What the game's log last said was bought.
	mutable FieldSurveyor::Domain::ResearchDone ResearchLogged;
	std::vector<FieldSurveyor::Domain::Node> NodeCache;
	bool bNodesRead = false;
	// The finds' nodes, and how the server tells each is taken, one for one.
	std::vector<FieldSurveyor::Domain::Node> FindCache;
	std::vector<FFSFind> FindSources;
	bool bFindsRead = false;
	std::optional<std::vector<FFSFind>> FindsOverride;
	// mExtractors, by node id, built again when it changes.
	std::map<FieldSurveyor::Domain::NodeId, FieldSurveyor::Domain::ExtractorReading> ReadingCache;
	bool bReadingsStale = true;
	std::optional<std::vector<FFSExtractorRead>> ExtractorsOverride;
	TSet<FString> SeenLookup;
	// On a client: the nodes already asked to be kept as seen.
	TSet<FString> AskedToSee;
	FTimerHandle Timer;
	FTimerHandle SightTimer;
};

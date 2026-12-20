#pragma once

#include "CoreMinimal.h"
#include "Resources/FGResourceNode.h"

#include "Domain/Extraction.h"
#include "Domain/Ids.h"
#include "Domain/Node.h"
#include "Domain/Purity.h"
#include "Domain/Research.h"
#include "Domain/WorldPoint.h"

#include <optional>
#include <vector>

class AFGBuildableFactory;
class AFGResourceNodeBase;
class UFGResourceDescriptor;
struct FWorldScannableData;

// The building on a node, as the world holds it.
struct FFSExtractorRead
{
	FieldSurveyor::Domain::NodeId Node;
	const UClass* Building = nullptr;
	// Its Building left empty: each player names it (FFSWorldReader::BuildingName).
	FieldSurveyor::Domain::ExtractorReading Reading;
};

// A find, as the game's scannable lists hold it: its node, and how the game tells whether it is
// still there.
struct FFSFind
{
	FieldSurveyor::Domain::Node Node;
	FGuid Guid;
	// A crash site, which the game marks looted; else a pickup, which it marks destroyed.
	bool bCrashSite = false;
};

// Reads what the Survey Map shows from the game world: the resource nodes, Resource Wells and
// geysers; the Space Elevator the station links up to; the world map's bounds; and what the
// player can sweep for. Resource nodes are placed in the map's persistent level, so they are all
// there whatever the player is near.
//
// The fields are read directly where the editor's FactoryGame code is a stub (resource class,
// claimed state): they are what the game itself reads.
class FIELDSURVEYOR_API FFSWorldReader
{
public:
	// Every node, well and geyser, in node id order. Deposits (the rocks one mines by hand) are
	// left out, and so is a well's satellite without its well.
	static std::vector<FieldSurveyor::Domain::Node> Nodes(const UWorld* World);

	// Where the Space Elevator stands; empty while none does.
	static std::optional<FieldSurveyor::Domain::WorldPoint> Uplink(const UWorld* World);

	// The world map's bounds, as the game's map draws them; the 1.0 map's when the game cannot
	// say (in the editor).
	static FieldSurveyor::Domain::WorldBounds MapBounds(UWorld* World);
	static const FieldSurveyor::Domain::WorldBounds DefaultMapBounds;

	// Every find the game lists for the whole planet, cooked with the map so far-off ones are there
	// too (AFGScannableSubsystem): Power Slugs, Somersloops, Mercer Spheres and crash sites, in node
	// id order, each claimed once taken (Taken). Its other pickups (berries, nuts, mushrooms) are
	// left out. None where the game has no lists.
	static std::vector<FFSFind> Finds(const UWorld* World);
	// Whether the game holds each find as picked up, or looted: the sets it saves, which its own
	// DoesPickupExist and HasDropPodBeenLooted read. None taken where the game has no lists.
	static std::vector<bool> Taken(const UWorld* World, const std::vector<FFSFind>& Finds);
	// The find an entry of the game's lists is; empty for a pickup that is none.
	static std::optional<FFSFind> FindOf(const FWorldScannableData& Entry, bool bCrashSite);
	// How many pickups and drop pods the game's lists hold. None until the map's BeginPlay, when
	// its scannable data generator fills them; a read before that finds no finds.
	static int32 ScannableCount(const UWorld* World);
	// For the game's log: the pickups' classes, the most common first, with how many of each.
	static FString PickupClassesText(const UWorld* World, int32 Most);

	// Every miner, oil extractor, pressurizer and geothermal generator on a node, in node id order:
	// its class, clock, Power Shards and Somersloops. A Resource Well's under its core, with the
	// extractors on its satellites counted.
	static std::vector<FFSExtractorRead> ExtractorsBuilt(const UWorld* World);
	// How a building is set: its clock, and the Power Shards and Somersloops in its slots.
	static FieldSurveyor::Domain::ExtractorReading ReadingOf(const AFGBuildableFactory* Factory);
	// The game's name for a building: "Miner Mk.2".
	static std::string BuildingName(const UClass* Buildable);

	// What the player can sweep for (FieldSurveyor::Domain::ScannableResources): the Resource
	// Scanner's list, Resource Wells once the pressurizer can be built, geysers once the
	// Geothermal Generator can, and the finds whose research is done. Without the game's lists (in
	// the editor), only the finds.
	static FieldSurveyor::Domain::ResourceSet Scannable(UWorld* World,
	                                                    const std::vector<FieldSurveyor::Domain::Node>& Nodes,
	                                                    const std::vector<FieldSurveyor::Domain::Node>& Finds,
	                                                    const FieldSurveyor::Domain::ResearchDone& Research);

	// A resource's id: its descriptor class's path.
	static FieldSurveyor::Domain::ResourceId IdOf(const UClass* Resource);
	// The descriptor class an id names, loading it if need be; null for an unknown id.
	static UClass* ResourceClassOf(const FieldSurveyor::Domain::ResourceId& Id);
	// A node's id: its actor's path name.
	static FieldSurveyor::Domain::NodeId IdOf(const AActor* Node);

	static FieldSurveyor::Domain::Purity PurityOf(EResourcePurity Purity);
	static FieldSurveyor::Domain::WorldPoint PointOf(const FVector& Location) { return {Location.X, Location.Y}; }

	// Whether an extractor (or a well's pressurizer) stands on the node.
	static bool IsClaimed(const AFGResourceNodeBase* Node);

	// The nodes the game's own map shows now on this machine: pinged by this player's Resource
	// Scanner, or in a Radar Tower's reach. A well's satellite counts as its well.
	static std::vector<FieldSurveyor::Domain::NodeId> ShownOnGameMap(const UWorld* World);

	// The buildings that take from nodes, read from the game's class defaults: the miners, the
	// oil extractor, the Resource Well Extractor and the geothermal generator, in that order. One
	// the game cannot say a rate for is left out.
	static std::vector<FieldSurveyor::Domain::Extractor> Extractors();
	// What purity multiplies rates by: the game's resource settings, or its usual values.
	static FieldSurveyor::Domain::PurityMultipliers PurityMultipliers();
	// Whether the resource is a liquid or a gas.
	static bool IsFluid(const FieldSurveyor::Domain::ResourceId& Resource);

	// The game's fog of war, as its map manager keeps it (Domain::RevealedMapFromFogOfWar reads
	// it); null when the game has none (in the editor).
	static const TArray<uint8>* FogOfWar(UWorld* World);

private:
	static TSubclassOf<UFGResourceDescriptor> ResourceOf(const AFGResourceNodeBase* Node);
};

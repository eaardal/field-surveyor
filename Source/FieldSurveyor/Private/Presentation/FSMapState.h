#pragma once

#include "CoreMinimal.h"

#include "Domain/ChartReveal.h"
#include "Domain/ChartedTiles.h"
#include "Domain/Extraction.h"
#include "Domain/MapFilter.h"
#include "Domain/MapVisibility.h"
#include "Domain/Node.h"
#include "Domain/Route.h"
#include "Domain/SurveyGrid.h"
#include "Domain/Sweep.h"
#include "Domain/Tile.h"
#include "Presentation/FSMapView.h"
#include "Presentation/FSRevealedMapImage.h"

#include <map>
#include <optional>
#include <vector>

// What one Survey Map screen shares between the map and its panels: the view, the filters, what
// is ticked to sweep for, the selection, and the survey as last read. The map refreshes it as it
// ticks; the panels only read it.
class FFSMapState
{
public:
	// Station screens show the sweeps' arms and blips; the Survey Tablet only once Remote Sweep is
	// bought, and before that only charted tiles.
	explicit FFSMapState(bool bInShowSweeps) : bShowSweeps(bInShowSweeps) {}

	// Reads the survey again: every call for what moves (time, charted tiles, sweeps, what is
	// shown), every half second for the rest (nodes, scannable resources, uplink, stations).
	void Refresh(const UObject* WorldContext, float DeltaSeconds);

	bool ShowsSweeps() const { return bSweepsShown; }
	// Whether Remote Sweep is bought, as the last read found.
	bool HasRemoteSweep() const { return bRemoteSweep; }
	bool HasSurvey() const { return Grid.has_value(); }

	// Sets the view on the player, at the zoom: where they are not known, the view stays. Heading
	// up turns the map so that the way they face is up; otherwise north is.
	void CentreOnPlayer(double Zoom, bool bHeadingUp = false);

	// Map points (0..1 across the map) of world points.
	FVector2D MapPointOf(FieldSurveyor::Domain::WorldPoint Point) const;
	FieldSurveyor::Domain::WorldPoint WorldPointOf(const FVector2D& MapPoint) const;
	const FieldSurveyor::Domain::Node* FindNode(const FieldSurveyor::Domain::NodeId& Id) const;
	// Whether the map draws the node now: shown by the survey and let through by the filters.
	bool Shows(size_t NodeIndex) const;
	// Whether the resource is one of the finds' (a Power Slug, a Somersloop, a Mercer Sphere, a
	// crash site's Hard Drive), which the lists show apart.
	bool IsFind(const FieldSurveyor::Domain::ResourceId& Resource) const { return FindResources.contains(Resource); }
	// What the player can scan for, of one group: the collectibles (the finds'), or the resources.
	FieldSurveyor::Domain::ResourceSet ScannableOf(bool bCollectibles) const;

	// The tile's reveal while it runs: it was charted while this screen looked (Domain::TileReveals).
	std::optional<FieldSurveyor::Domain::ChartReveal> RevealOf(FieldSurveyor::Domain::Tile Tile) const
	{
		return Reveals.Of(Tile, ScreenSeconds);
	}

	// The fog over the uncharted tile: the game's own map, as far as the player has uncovered it.
	// None while the game has no fog of war (in the editor).
	const FSlateBrush* RevealedFog(FieldSurveyor::Domain::Tile Tile) const;
	// Shows this revealed map instead of the game's, from now on (for specs).
	void UseRevealedMap(const FieldSurveyor::Domain::RevealedMap& Map);

	// What each building that fits the node gets from it, for its tooltip.
	std::vector<FieldSurveyor::Domain::ExtractionRow> ExtractionFor(const FieldSurveyor::Domain::Node& Node) const;
	// The building on the node, with Extractor Telemetry, and what it gets from the node now.
	const FieldSurveyor::Domain::ExtractorReading* ReadingOf(const FieldSurveyor::Domain::Node& Node) const;
	std::optional<FieldSurveyor::Domain::Output> OutputOf(const FieldSurveyor::Domain::Node& Node) const;

	// Set by the player.
	FFSMapView View;
	FieldSurveyor::Domain::MapFilter Filter;
	FieldSurveyor::Domain::ResourceSet SweepChoice;
	std::optional<FieldSurveyor::Domain::Tile> SelectedTile;
	std::optional<FieldSurveyor::Domain::NodeId> SelectedNode;
	// A Survey Tablet's route, set by the tablet's screens; empty elsewhere.
	FieldSurveyor::Domain::Route Route;
	// The node marker under the cursor, and the cursor on the map widget (set by the map).
	std::optional<FieldSurveyor::Domain::NodeId> HoveredNode;
	FVector2D HoverAt = FVector2D::ZeroVector;

	// Read from the survey.
	std::optional<FieldSurveyor::Domain::SurveyGrid> Grid;
	FieldSurveyor::Domain::ChartedTiles Charted;
	FieldSurveyor::Domain::ResourceSet Scannable;
	// The nodes, then the finds.
	std::vector<FieldSurveyor::Domain::Node> Nodes;
	FieldSurveyor::Domain::ResourceSet FindResources;
	// One for each node, in the same order.
	std::vector<FieldSurveyor::Domain::MarkerVisibility> Visibility;
	std::map<FieldSurveyor::Domain::ResourceId, FieldSurveyor::Domain::PurityCounts> Counts;
	std::vector<FieldSurveyor::Domain::Sweep> Sweeps;
	std::optional<FieldSurveyor::Domain::WorldPoint> Uplink;
	TArray<FVector2D> Stations;
	// The local player, and the way they look (yaw, degrees).
	std::optional<FieldSurveyor::Domain::WorldPoint> Player;
	double PlayerYaw = 0.0;
	double NowSeconds = 0.0;
	// Read from the game once: the buildings that take from nodes, and the purity multipliers.
	std::vector<FieldSurveyor::Domain::Extractor> Extractors;
	// The buildings on claimed nodes (Extractor Telemetry), by node id.
	std::map<FieldSurveyor::Domain::NodeId, FieldSurveyor::Domain::ExtractorReading> Readings;
	FieldSurveyor::Domain::PurityMultipliers Multipliers;

private:
	void ReadRevealedMap(UWorld* World);

	FieldSurveyor::Domain::TileReveals Reveals;
	// This screen's own clock, which the reveals run by: the time it has refreshed for.
	double ScreenSeconds = 0.0;

	FFSRevealedMapImage Revealed;
	bool bHasRevealed = false;
	bool bRevealedOverride = false;
	uint32 RevealedCrc = 0;
	double SinceRevealedRead = 0.0;

	bool IsFluid(const FieldSurveyor::Domain::ResourceId& Resource) const;
	mutable std::map<FieldSurveyor::Domain::ResourceId, bool> FluidResources;
	bool bShowSweeps = true;
	bool bRemoteSweep = false;
	bool bSweepsShown = true;
	double SinceSlowRead = 0.0;
	bool bRead = false;
};

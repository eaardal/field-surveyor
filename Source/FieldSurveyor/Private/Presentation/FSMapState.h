#pragma once

#include "CoreMinimal.h"

#include "Domain/ChartedTiles.h"
#include "Domain/MapFilter.h"
#include "Domain/MapVisibility.h"
#include "Domain/Node.h"
#include "Domain/PinBoard.h"
#include "Domain/SurveyGrid.h"
#include "Domain/Sweep.h"
#include "Domain/Tile.h"
#include "Presentation/FSMapView.h"

#include <map>
#include <optional>
#include <vector>

// What one Survey Map screen shares between the map and its panels: the view, the filters, what
// is ticked to sweep for, the selection, and the survey as last read. The map refreshes it as it
// ticks; the panels only read it.
class FFSMapState
{
public:
	// Station screens show the sweeps' arms and blips; the Survey Tablet shows only charted tiles.
	explicit FFSMapState(bool bInShowSweeps) : bShowSweeps(bInShowSweeps) {}

	// Reads the survey again: every call for what moves (time, charted tiles, sweeps, what is
	// shown), every half second for the rest (nodes, scannable resources, uplink, stations, pins).
	void Refresh(const UObject* WorldContext, float DeltaSeconds);

	bool ShowsSweeps() const { return bShowSweeps; }
	bool HasSurvey() const { return Grid.has_value(); }

	// Map points (0..1 across the map) of world points.
	FVector2D MapPointOf(FieldSurveyor::Domain::WorldPoint Point) const;
	FieldSurveyor::Domain::WorldPoint WorldPointOf(const FVector2D& MapPoint) const;
	const FieldSurveyor::Domain::Node* FindNode(const FieldSurveyor::Domain::NodeId& Id) const;
	bool IsPinned(const FieldSurveyor::Domain::Node& Node) const { return Pins.TargetOf(Node.Id).has_value(); }
	// Whether the map draws the node now: shown by the survey and let through by the filters.
	bool Shows(size_t NodeIndex) const;

	// Set by the player.
	FFSMapView View;
	FieldSurveyor::Domain::MapFilter Filter;
	FieldSurveyor::Domain::ResourceSet SweepChoice;
	std::optional<FieldSurveyor::Domain::Tile> SelectedTile;
	std::optional<FieldSurveyor::Domain::NodeId> SelectedNode;

	// Read from the survey.
	std::optional<FieldSurveyor::Domain::SurveyGrid> Grid;
	FieldSurveyor::Domain::ChartedTiles Charted;
	FieldSurveyor::Domain::ResourceSet Scannable;
	FieldSurveyor::Domain::PinBoard Pins;
	std::vector<FieldSurveyor::Domain::Node> Nodes;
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

private:
	bool bShowSweeps = true;
	double SinceSlowRead = 0.0;
	bool bRead = false;
};

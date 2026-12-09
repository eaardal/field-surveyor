#pragma once

#include "CoreMinimal.h"

#include "Domain/ChartedTiles.h"
#include "Domain/Extraction.h"
#include "Domain/FlowsheetDescription.h"
#include "Domain/MapFilter.h"
#include "Domain/MapVisibility.h"
#include "Domain/Node.h"
#include "Domain/PinBoard.h"
#include "Domain/Route.h"
#include "Domain/SurveyGrid.h"
#include "Domain/Sweep.h"
#include "Domain/Tile.h"
#include "Infrastructure/FSCarriedPrints.h"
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
	// Station screens show the sweeps' arms and blips; the Survey Tablet shows only charted tiles.
	explicit FFSMapState(bool bInShowSweeps) : bShowSweeps(bInShowSweeps) {}

	// Reads the survey again: every call for what moves (time, charted tiles, sweeps, what is
	// shown), every half second for the rest (nodes, scannable resources, uplink, stations, pins).
	void Refresh(const UObject* WorldContext, float DeltaSeconds);

	bool ShowsSweeps() const { return bShowSweeps; }
	bool HasSurvey() const { return Grid.has_value(); }

	// Sets the view on the player, at the zoom: where they are not known, the view stays. Heading
	// up turns the map so that the way they face is up; otherwise north is.
	void CentreOnPlayer(double Zoom, bool bHeadingUp = false);

	// Map points (0..1 across the map) of world points.
	FVector2D MapPointOf(FieldSurveyor::Domain::WorldPoint Point) const;
	FieldSurveyor::Domain::WorldPoint WorldPointOf(const FVector2D& MapPoint) const;
	const FieldSurveyor::Domain::Node* FindNode(const FieldSurveyor::Domain::NodeId& Id) const;
	bool IsPinned(const FieldSurveyor::Domain::Node& Node) const { return Pins.TargetOf(Node.Id).has_value(); }
	// Whether the map draws the node now: shown by the survey and let through by the filters.
	bool Shows(size_t NodeIndex) const;

	// --- Field Architect, when installed

	bool HasFieldArchitect() const { return bFieldArchitect; }
	// Whether the installed Field Architect offers Describe a Flowsheet: older versions do not, and
	// without it no print's Flowsheet can be named or listed.
	bool FieldArchitectDescribes() const { return bFieldArchitectDescribes; }
	// What Field Architect last said of the print's Flowsheet.
	FieldSurveyor::Domain::DescribeStatus PrintStatus() const;
	// The Flowsheet of the print in the station's Print tray, as Field Architect describes it.
	const FieldSurveyor::Domain::FlowsheetDescription* PrintDescription() const;
	const FieldSurveyor::Domain::FlowsheetDescription* Described(const FieldSurveyor::Domain::FlowsheetId& Flowsheet) const;
	// The Flowsheet's name, or the start of its id where Field Architect cannot say.
	FString FlowsheetName(const FieldSurveyor::Domain::FlowsheetId& Flowsheet) const;
	// Whether the node's resource is one the print's Flowsheet takes from the world.
	bool IsWantedByPrint(const FieldSurveyor::Domain::Node& Node) const;

	// The fog over the uncharted tile: the game's own map, as far as the player has uncovered it.
	// None while the game has no fog of war (in the editor).
	const FSlateBrush* RevealedFog(FieldSurveyor::Domain::Tile Tile) const;
	// Shows this revealed map instead of the game's, from now on (for specs).
	void UseRevealedMap(const FieldSurveyor::Domain::RevealedMap& Map);

	// What each building that fits the node gets from it, for its tooltip.
	std::vector<FieldSurveyor::Domain::ExtractionRow> ExtractionFor(const FieldSurveyor::Domain::Node& Node) const;

	// Set by the player.
	FFSMapView View;
	FieldSurveyor::Domain::MapFilter Filter;
	FieldSurveyor::Domain::ResourceSet SweepChoice;
	std::optional<FieldSurveyor::Domain::Tile> SelectedTile;
	std::optional<FieldSurveyor::Domain::NodeId> SelectedNode;
	std::optional<FieldSurveyor::Domain::SourceNodeId> SelectedSource;
	// The Flowsheet of the print in the station's tray (set by the station's screen); empty for none.
	FString PrintFlowsheet;
	// The Flowsheet Prints the local player carries, read with the survey.
	TArray<FFSCarriedPrint> CarriedPrints;
	// Lists these as carried from now on (for specs).
	void UseCarriedPrints(const TArray<FFSCarriedPrint>& Prints);
	// A Survey Tablet's route, set by the tablet's screens; empty elsewhere.
	FieldSurveyor::Domain::Route Route;
	// The node marker under the cursor, and the cursor on the map widget (set by the map).
	std::optional<FieldSurveyor::Domain::NodeId> HoveredNode;
	FVector2D HoverAt = FVector2D::ZeroVector;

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
	// Described by Field Architect: the print's Flowsheet and every pinned one.
	std::map<FieldSurveyor::Domain::FlowsheetId, FieldSurveyor::Domain::FlowsheetDescription> Flowsheets;
	// Read from the game once: the buildings that take from nodes, and the purity multipliers.
	std::vector<FieldSurveyor::Domain::Extractor> Extractors;
	FieldSurveyor::Domain::PurityMultipliers Multipliers;

private:
	void DescribeFlowsheets(const UWorld* World);
	void ReadRevealedMap(UWorld* World);

	FFSRevealedMapImage Revealed;
	bool bHasRevealed = false;
	bool bRevealedOverride = false;
	uint32 RevealedCrc = 0;
	double SinceRevealedRead = 0.0;

	mutable std::map<FieldSurveyor::Domain::ResourceId, bool> FluidResources;
	bool bFieldArchitect = false;
	bool bFieldArchitectDescribes = false;
	bool bCarriedOverride = false;
	std::map<FieldSurveyor::Domain::FlowsheetId, FieldSurveyor::Domain::DescribeStatus> DescribeStatuses;
	double SinceDescribed = 0.0;
	bool bShowSweeps = true;
	double SinceSlowRead = 0.0;
	bool bRead = false;
};

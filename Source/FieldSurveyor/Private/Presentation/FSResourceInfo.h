#pragma once

#include "CoreMinimal.h"

#include "Domain/Ids.h"
#include "Domain/Node.h"
#include "Domain/Purity.h"
#include "Domain/Tile.h"

struct FSlateBrush;

// How the survey screens name and draw things: resources by the game's own names and icons, tiles
// by column letter and row number (A1 in the north-west, F6 in the south-east).
namespace FSResourceInfo
{
	// The game's name for the resource; its class name where the game gives none (the editor).
	FText Name(const FieldSurveyor::Domain::ResourceId& Resource);
	// The game's small icon for the resource, or none.
	const FSlateBrush* Icon(const FieldSurveyor::Domain::ResourceId& Resource);
	// The resources sorted by name.
	TArray<FieldSurveyor::Domain::ResourceId> SortedByName(const FieldSurveyor::Domain::ResourceSet& Resources);

	FText PurityName(FieldSurveyor::Domain::Purity Purity);
	FLinearColor PurityColor(FieldSurveyor::Domain::Purity Purity);
	FText KindName(FieldSurveyor::Domain::NodeKind Kind);
	// What a node is, beside its resource's name: its kind, but nothing for a find that its
	// resource already names (a Somersloop, a Power Slug).
	FText KindBeside(FieldSurveyor::Domain::NodeKind Kind);
	// "claimed" or "unclaimed"; for a find, whether it is picked up, or looted.
	FText ClaimName(const FieldSurveyor::Domain::Node& Node);
	FString TileName(FieldSurveyor::Domain::Tile Tile);
	// A distance on the ground as the screens show it: "85 m", "340 m", "1.2 km".
	FText DistanceText(double Cm);
}

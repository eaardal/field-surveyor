#pragma once

#include "CoreMinimal.h"

#include "Domain/Tile.h"

struct FSlateBrush;

// The game's world map image, which charted tiles show: four slices, each holding 3 x 3 tiles of
// the 6 x 6 grid. Loaded once and kept. The starter project's slices are stubs, so the real image
// shows only in the game.
namespace FSMapImage
{
	// The part of the map image under the tile, or none when the game has no image.
	const FSlateBrush* TileBrush(FieldSurveyor::Domain::Tile Tile);
}

#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

#include "Domain/RevealedMap.h"
#include "Domain/Tile.h"

struct FSlateBrush;
class UTexture2D;

// The fog the Survey Map lays over uncharted tiles: dark where the game's own map is still
// hidden, clear where the player has uncovered it. A texture made at runtime from the revealed
// map (no material, so nothing to cook), cut into a brush per tile like the map image.
class FFSRevealedMapImage
{
public:
	// Draws the revealed map into the texture, making it the first time or when the size changes.
	void Update(const FieldSurveyor::Domain::RevealedMap& Map);

	// The fog over the tile; none before the first update.
	const FSlateBrush* TileBrush(FieldSurveyor::Domain::Tile Tile) const;

	// The fog's pixels as last drawn (blue, green, red, alpha), for specs.
	const TArray<FColor>& Pixels() const { return Drawn; }

private:
	TStrongObjectPtr<UTexture2D> Texture;
	TArray<TSharedPtr<FSlateBrush>> Brushes;
	TArray<FColor> Drawn;
	int32 Resolution = 0;
};

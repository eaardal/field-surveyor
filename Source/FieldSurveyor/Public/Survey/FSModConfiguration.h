#pragma once

#include "CoreMinimal.h"
#include "Configuration/ModConfiguration.h"
#include "FSModConfiguration.generated.h"

// The mod's settings in SML's Mods menu. The tile price is one; the grid size is not, because the
// save's charted tiles are numbered by it. In multiplayer the host's settings count: the server
// reads them and the survey subsystem replicates the price.
UCLASS()
class FIELDSURVEYOR_API UFSModConfiguration : public UModConfiguration
{
	GENERATED_BODY()

public:
	UFSModConfiguration();

	static constexpr int32 DefaultTilePrice = 5;
	static const TCHAR* const TilePriceKey;

	// The tile price set in this game's Mods menu, never below 0; the default where there is no
	// configuration (the editor, specs).
	static int32 TilePrice(const UObject* WorldContext);
};

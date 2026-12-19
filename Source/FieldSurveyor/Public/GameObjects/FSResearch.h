#pragma once

#include "CoreMinimal.h"
#include "FGSchematic.h"
#include "Templates/SubclassOf.h"

#include "Domain/Research.h"

#include "FSResearch.generated.h"

// The Field Survey research in the MAM (UFSResearchTree): one subclass per research, each a game
// schematic of the MAM type. None unlocks a recipe: each shows what it changes in an info-only
// unlock, and the survey reads which are bought (AFSSurveySubsystem::Research).
UCLASS(Abstract)
class FIELDSURVEYOR_API UFSResearch : public UFGSchematic
{
	GENERATED_BODY()

public:
	UFSResearch();

	// Names, costs, icons, unlocks and the game's research each waits for: game classes and art,
	// filled in after engine init.
	static void ConfigureDefaults();

	static TSubclassOf<UFSResearch> ClassOf(FieldSurveyor::Domain::Research Research);
	// "Slug Signatures", as the MAM names it.
	static FText NameOf(FieldSurveyor::Domain::Research Research);
	// Every research, in the order of FieldSurveyor::Domain::AllResearch.
	static TArray<TSubclassOf<UFGSchematic>> All();
	// The game's own research that must be bought first: Mercer Sphere Analysis for Mercer
	// Resonance, Somersloop Analysis for Somersloop Resonance.
	static TArray<FString> GameResearchBefore(FieldSurveyor::Domain::Research Research);
};

// Sweeps for Power Slugs.
UCLASS()
class FIELDSURVEYOR_API UFSSlugSignaturesResearch : public UFSResearch
{
	GENERATED_BODY()
};

// Sweeps for crash sites.
UCLASS()
class FIELDSURVEYOR_API UFSCrashSiteTriangulationResearch : public UFSResearch
{
	GENERATED_BODY()
};

// Sweeps for Mercer Spheres.
UCLASS()
class FIELDSURVEYOR_API UFSMercerResonanceResearch : public UFSResearch
{
	GENERATED_BODY()
};

// Sweeps for Somersloops.
UCLASS()
class FIELDSURVEYOR_API UFSSomersloopResonanceResearch : public UFSResearch
{
	GENERATED_BODY()
};

// What stands on a claimed node, on the map.
UCLASS()
class FIELDSURVEYOR_API UFSExtractorTelemetryResearch : public UFSResearch
{
	GENERATED_BODY()
};

// Blips last 2 minutes.
UCLASS()
class FIELDSURVEYOR_API UFSLongPersistencePhosphorResearch : public UFSResearch
{
	GENERATED_BODY()
};

// 20 MW a charted tile.
UCLASS()
class FIELDSURVEYOR_API UFSEfficientUpkeep1Research : public UFSResearch
{
	GENERATED_BODY()
};

// 15 MW a charted tile.
UCLASS()
class FIELDSURVEYOR_API UFSEfficientUpkeep2Research : public UFSResearch
{
	GENERATED_BODY()
};

// Sweeps from the Survey Tablet.
UCLASS()
class FIELDSURVEYOR_API UFSRemoteSweepResearch : public UFSResearch
{
	GENERATED_BODY()
};

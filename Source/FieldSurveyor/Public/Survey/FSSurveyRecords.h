#pragma once

#include "CoreMinimal.h"
#include "FSSurveyRecords.generated.h"

// One pin, as the save and replication keep it: a node by its actor's path name, a Source node by
// its Flowsheet's id and its own.
USTRUCT()
struct FIELDSURVEYOR_API FFSPinRecord
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FString Node;

	UPROPERTY(SaveGame)
	FString Flowsheet;

	UPROPERTY(SaveGame)
	FString SourceNode;
};

// A sweep, as the server tells every player of it: what was swept for, from where and when. Each
// player's screen draws the arm and the blips from that, so node lists never cross the network.
// Not saved: a sweep lasts 40 seconds.
USTRUCT()
struct FIELDSURVEYOR_API FFSSweepRecord
{
	GENERATED_BODY()

	// Resource ids (descriptor class paths).
	UPROPERTY()
	TArray<FString> Resources;

	UPROPERTY()
	FVector2D Origin = FVector2D::ZeroVector;

	// Server time.
	UPROPERTY()
	double StartSeconds = 0.0;
};

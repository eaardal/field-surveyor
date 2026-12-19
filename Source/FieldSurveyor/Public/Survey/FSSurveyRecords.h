#pragma once

#include "CoreMinimal.h"

#include "Domain/Sweep.h"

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

// A sweep, as the server tells every player of it: what was swept for, from where and when, and
// how long its blips last. Each player's screen draws the arm and the blips from that, so node
// lists never cross the network. Not saved: a sweep lasts 40 seconds (130 with Long-Persistence
// Phosphor).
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

	UPROPERTY()
	double BlipSeconds = FieldSurveyor::Domain::Sweep::DefaultBlipSeconds;

	double EndSeconds() const { return StartSeconds + FieldSurveyor::Domain::Sweep::ArmTurnSeconds + BlipSeconds; }
};

// The building on a claimed node, as the server reads it for Extractor Telemetry and tells every
// player: the node by its place in id order, the building by its class (which each player names
// in their own language), and how it is set. Not saved: read again every few seconds.
USTRUCT()
struct FIELDSURVEYOR_API FFSExtractorRecord
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Node = 0;

	UPROPERTY()
	TObjectPtr<UClass> Building = nullptr;

	// 1 at 100%.
	UPROPERTY()
	float Clock = 1.f;

	UPROPERTY()
	uint8 PowerShards = 0;

	UPROPERTY()
	uint8 Somersloops = 0;

	UPROPERTY()
	bool bTakesSomersloops = false;

	UPROPERTY()
	float ProductionBoost = 1.f;

	// For a Resource Well: the extractors on its satellites.
	UPROPERTY()
	uint8 SatelliteExtractors = 0;

	bool operator==(const FFSExtractorRecord& Other) const
	{
		return Node == Other.Node && Building == Other.Building && Clock == Other.Clock && PowerShards == Other.PowerShards
			&& Somersloops == Other.Somersloops && bTakesSomersloops == Other.bTakesSomersloops
			&& ProductionBoost == Other.ProductionBoost && SatelliteExtractors == Other.SatelliteExtractors;
	}
};

// A waypoint on a Survey Tablet's route, as the tablet item keeps it: where it is on the map (the
// world's X and Y), and the node's actor path name, empty for a spot.
USTRUCT()
struct FIELDSURVEYOR_API FFSWaypointRecord
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FVector2D At = FVector2D::ZeroVector;

	UPROPERTY(SaveGame)
	FString Node;
};

// What a Survey Tablet item keeps in its item state, saved with the inventory: its route, in order.
USTRUCT()
struct FIELDSURVEYOR_API FFSTabletItemState
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TArray<FFSWaypointRecord> Route;
};

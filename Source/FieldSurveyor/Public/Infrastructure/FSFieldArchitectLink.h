#pragma once

#include "CoreMinimal.h"

#include "Domain/FlowsheetDescription.h"
#include "Domain/Ids.h"
#include "Domain/Node.h"
#include "Domain/PinBoard.h"

#include <optional>
#include <span>

class AActor;
struct FFGDynamicStruct;
struct FInventoryItem;

// The link with Field Architect, found at run time by class path: there is no link-time
// dependency, so either mod loads alone. Each side offers one function on its world subsystem,
// taking and returning versioned JSON, and the other calls it through reflection
// (Docs/FieldArchitectLink.md):
//   Describe a Flowsheet: AFAFlowsheetSubsystem::DescribeFlowsheet, offered by Field Architect.
//   Pins for a Flowsheet: AFSSurveySubsystem::PinsForFlowsheet, offered here.
class FIELDSURVEYOR_API FFSFieldArchitectLink
{
public:
	static constexpr int32 Version = 1;
	static const TCHAR* const SubsystemClassPath;
	static const TCHAR* const PrintClassPath;
	static const FName DescribeFunction;

	struct FDescribed
	{
		FieldSurveyor::Domain::DescribeStatus Status = FieldSurveyor::Domain::DescribeStatus::Unavailable;
		std::optional<FieldSurveyor::Domain::FlowsheetDescription> Description;
	};

	// Whether Field Architect is loaded at all.
	static bool IsInstalled();
	// Field Architect's world subsystem in this world, if it is loaded.
	static AActor* FindSubsystem(const UWorld* World);
	// Whether Field Architect offers Describe a Flowsheet: older versions do not.
	static bool CanDescribe(const UWorld* World);
	// Asks Field Architect to describe the Flowsheet; Unavailable when it is not installed,
	// lacks the call, or answers what this version cannot read.
	static FDescribed Describe(const UWorld* World, const FieldSurveyor::Domain::FlowsheetId& Flowsheet);

	// Calls a function that takes one FString and returns one, by name through reflection. Unset
	// when the target has no such function, or one of another shape.
	static TOptional<FString> CallJson(UObject* Target, FName Function, const FString& Request);

	// --- The JSON both ways

	// {"version":1,"flowsheet":"<id>"}: both calls take this.
	static FString FlowsheetRequest(const FieldSurveyor::Domain::FlowsheetId& Flowsheet);
	static std::optional<FieldSurveyor::Domain::FlowsheetId> ParseFlowsheetRequest(const FString& Json);
	static FDescribed ParseDescription(const FString& Json, const FieldSurveyor::Domain::FlowsheetId& Asked);
	static FString PinsResponse(const FieldSurveyor::Domain::FlowsheetId& Flowsheet, const FieldSurveyor::Domain::PinBoard& Pins,
	                            std::span<const FieldSurveyor::Domain::Node> Nodes, int64 Revision);
	static FString ErrorResponse(const FString& Error);

	// --- Flowsheet Prints

	static bool IsPrint(const UClass* ItemClass);
	// The Flowsheet a print shows, from its item state (FFAFlowsheetPrintState::Flowsheet).
	static TOptional<FString> FlowsheetOf(const FInventoryItem& Item);
	// A string field of an item state, by name.
	static TOptional<FString> StringField(const FFGDynamicStruct& State, FName Field);
	static TOptional<FString> StringField(const UScriptStruct* Struct, const void* Data, FName Field);
};

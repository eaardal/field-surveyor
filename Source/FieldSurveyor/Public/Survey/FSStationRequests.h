#pragma once

#include "CoreMinimal.h"

#include "Domain/Ids.h"
#include "Domain/PinBoard.h"
#include "Domain/Tile.h"

class AFSSurveyStation;
class APlayerController;

// What a player's screen asks of a station or the survey. Only the server changes them: on the
// server (or in single player) these act at once; on a client they go through the player's
// UFSSurveyRemote, and the change comes back by replication.
//
// A sweep or a charting is paid from what the player carries; TakeBackCredit gives back credit a
// station still holds from builds before payment at the button.
namespace FSStationRequests
{
	FIELDSURVEYOR_API void TakeBackCredit(AFSSurveyStation* Station, APlayerController* Player);
	FIELDSURVEYOR_API void Sweep(AFSSurveyStation* Station, APlayerController* Player, const FieldSurveyor::Domain::ResourceSet& Chosen);
	FIELDSURVEYOR_API void Chart(AFSSurveyStation* Station, APlayerController* Player, FieldSurveyor::Domain::Tile Tile);
	// A print of the Flowsheet the player carries, into the station's Print tray.
	FIELDSURVEYOR_API void InsertPrint(AFSSurveyStation* Station, APlayerController* Player, const FString& Flowsheet);
	FIELDSURVEYOR_API void TakeBackPrint(AFSSurveyStation* Station, APlayerController* Player);
	FIELDSURVEYOR_API void Pin(const UObject* WorldContext, const FieldSurveyor::Domain::NodeId& Node,
	                           const FieldSurveyor::Domain::PinTarget& Target);
	FIELDSURVEYOR_API void Unpin(const UObject* WorldContext, const FieldSurveyor::Domain::NodeId& Node);
}

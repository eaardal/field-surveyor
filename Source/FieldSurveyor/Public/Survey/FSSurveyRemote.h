#pragma once

#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "FSSurveyRemote.generated.h"

class AFSSurveyStation;

// A player's line to the server about the survey: the game makes one per player, and its calls
// travel on the player's own connection. Only the server changes the survey, so a client's
// screens ask through this.
UCLASS()
class FIELDSURVEYOR_API UFSSurveyRemote : public UFGRemoteCallObject
{
	GENERATED_BODY()

public:
	// The local player's; null until the game has made it.
	static UFSSurveyRemote* OfLocalPlayer(const UObject* WorldContext);

	// Credit a station still holds from builds before payment at the button, back to the player.
	UFUNCTION(Server, Reliable)
	void ServerTakeBackCredit(AFSSurveyStation* Station);
	// Paid from what the player carries. Resource ids are descriptor class paths.
	UFUNCTION(Server, Reliable)
	void ServerSweep(AFSSurveyStation* Station, const TArray<FString>& Resources);
	UFUNCTION(Server, Reliable)
	void ServerChart(AFSSurveyStation* Station, int32 Tile);
	// A Survey Tablet's sweep (Remote Sweep), through the station AFSSurveyStation::SweepFromTablet
	// picks for where the player stands.
	UFUNCTION(Server, Reliable)
	void ServerTabletSweep(const TArray<FString>& Resources);
	// Nodes this player's Resource Scanner pinged (node paths): the survey keeps them as seen.
	UFUNCTION(Server, Reliable)
	void ServerSeeNodes(const TArray<FString>& Nodes);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// A remote call object needs a replicated property to replicate at all (SML's has one too).
	UPROPERTY(Replicated)
	int32 Dummy = 0;
};

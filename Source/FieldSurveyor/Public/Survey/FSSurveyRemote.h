#pragma once

#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "FSSurveyRemote.generated.h"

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

	UFUNCTION(Server, Reliable)
	void ServerPin(const FString& Node, const FString& Flowsheet, const FString& SourceNode);
	UFUNCTION(Server, Reliable)
	void ServerUnpin(const FString& Node);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// A remote call object needs a replicated property to replicate at all (SML's has one too).
	UPROPERTY(Replicated)
	int32 Dummy = 0;
};

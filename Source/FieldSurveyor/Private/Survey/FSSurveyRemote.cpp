#include "Survey/FSSurveyRemote.h"

#include "FGPlayerController.h"
#include "Infrastructure/FSText.h"
#include "Net/UnrealNetwork.h"
#include "Survey/FSSurveySubsystem.h"

using namespace FieldSurveyor;

UFSSurveyRemote* UFSSurveyRemote::OfLocalPlayer(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AFGPlayerController* Controller = World ? Cast<AFGPlayerController>(World->GetFirstPlayerController()) : nullptr;
	return Controller ? Controller->GetRemoteCallObjectOfClass<UFSSurveyRemote>() : nullptr;
}

void UFSSurveyRemote::ServerPin_Implementation(const FString& Node, const FString& Flowsheet, const FString& SourceNode)
{
	if (AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this))
	{
		(void)Survey->PinNode(Domain::NodeId{FSText::ToStd(Node)},
		                      Domain::PinTarget{Domain::FlowsheetId{FSText::ToStd(Flowsheet)},
		                                        Domain::SourceNodeId{FSText::ToStd(SourceNode)}});
	}
}

void UFSSurveyRemote::ServerUnpin_Implementation(const FString& Node)
{
	if (AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this))
	{
		(void)Survey->Unpin(Domain::NodeId{FSText::ToStd(Node)});
	}
}

void UFSSurveyRemote::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFSSurveyRemote, Dummy);
}

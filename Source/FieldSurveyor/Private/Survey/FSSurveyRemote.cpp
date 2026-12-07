#include "Survey/FSSurveyRemote.h"

#include "FGCharacterPlayer.h"
#include "FGPlayerController.h"
#include "GameObjects/FSSurveyStation.h"
#include "Infrastructure/FSCarriedPrints.h"
#include "Infrastructure/FSInventoryPurse.h"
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
		(void)Survey->PinToSource(Domain::NodeId{FSText::ToStd(Node)}, Domain::FlowsheetId{FSText::ToStd(Flowsheet)},
		                          Domain::SourceNodeId{FSText::ToStd(SourceNode)});
	}
}

void UFSSurveyRemote::ServerUnpin_Implementation(const FString& Node)
{
	if (AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this))
	{
		(void)Survey->Unpin(Domain::NodeId{FSText::ToStd(Node)});
	}
}

void UFSSurveyRemote::ServerTakeBackCredit_Implementation(AFSSurveyStation* Station)
{
	AFGCharacterPlayer* Player = GetOwnerPlayerCharacter();
	if (Station && Player)
	{
		Station->TakeBackTo(Player->GetInventory());
	}
}

void UFSSurveyRemote::ServerSweep_Implementation(AFSSurveyStation* Station, const TArray<FString>& Resources)
{
	if (!Station)
	{
		return;
	}
	Domain::ResourceSet Chosen;
	for (const FString& Resource : Resources)
	{
		Chosen.insert(Domain::ResourceId{FSText::ToStd(Resource)});
	}
	AFGCharacterPlayer* Player = GetOwnerPlayerCharacter();
	FFSInventoryPurse Payer(Player ? Player->GetInventory() : nullptr);
	(void)Station->Sweep(Chosen, Payer);
}

void UFSSurveyRemote::ServerChart_Implementation(AFSSurveyStation* Station, int32 Tile)
{
	const std::optional<Domain::Tile> Chosen = Domain::Tile::FromIndex(Tile);
	AFGCharacterPlayer* Player = GetOwnerPlayerCharacter();
	if (Station && Chosen)
	{
		FFSInventoryPurse Payer(Player ? Player->GetInventory() : nullptr);
		(void)Station->Chart(*Chosen, Payer);
	}
}

void UFSSurveyRemote::ServerInsertPrint_Implementation(AFSSurveyStation* Station, const FString& Flowsheet)
{
	AFGCharacterPlayer* Player = GetOwnerPlayerCharacter();
	if (Station && Player)
	{
		(void)Station->InsertPrintFrom(FSCarriedPrints::InventoriesOf(Player), Flowsheet);
	}
}

void UFSSurveyRemote::ServerTakeBackPrint_Implementation(AFSSurveyStation* Station)
{
	AFGCharacterPlayer* Player = GetOwnerPlayerCharacter();
	if (Station && Player)
	{
		(void)Station->TakePrintBackTo(Player->GetInventory());
	}
}

void UFSSurveyRemote::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFSSurveyRemote, Dummy);
}

void UFSSurveyRemote::ServerSeeNodes_Implementation(const TArray<FString>& Nodes)
{
	AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this);
	if (!Survey)
	{
		return;
	}
	std::vector<Domain::NodeId> Seen;
	Seen.reserve(Nodes.Num());
	for (const FString& Node : Nodes)
	{
		Seen.push_back(Domain::NodeId{FSText::ToStd(Node)});
	}
	(void)Survey->SeeNodes(Seen);
}

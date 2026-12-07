#include "Survey/FSStationRequests.h"

#include "FGCharacterPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameObjects/FSSurveyStation.h"
#include "Infrastructure/FSText.h"
#include "Survey/FSSurveyRemote.h"
#include "Survey/FSSurveySubsystem.h"

using namespace FieldSurveyor;

namespace
{
	UFGInventoryComponent* InventoryOf(APlayerController* Player)
	{
		AFGCharacterPlayer* Character = Player ? Cast<AFGCharacterPlayer>(Player->GetPawn()) : nullptr;
		return Character ? Character->GetInventory() : nullptr;
	}

	bool IsServer(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		return World && World->GetNetMode() != NM_Client;
	}
}

namespace FSStationRequests
{
	void InsertCredit(AFSSurveyStation* Station, APlayerController* Player)
	{
		if (!Station)
		{
			return;
		}
		if (IsServer(Station))
		{
			Station->InsertFrom(InventoryOf(Player));
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(Station))
		{
			Remote->ServerInsertCredit(Station);
		}
	}

	void TakeBackCredit(AFSSurveyStation* Station, APlayerController* Player)
	{
		if (!Station)
		{
			return;
		}
		if (IsServer(Station))
		{
			Station->TakeBackTo(InventoryOf(Player));
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(Station))
		{
			Remote->ServerTakeBackCredit(Station);
		}
	}

	void Sweep(AFSSurveyStation* Station, APlayerController* Player, const Domain::ResourceSet& Chosen)
	{
		if (!Station)
		{
			return;
		}
		if (IsServer(Station))
		{
			(void)Station->Sweep(Chosen);
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(Station))
		{
			TArray<FString> Resources;
			for (const Domain::ResourceId& Resource : Chosen)
			{
				Resources.Add(FSText::From(Resource.Value()));
			}
			Remote->ServerSweep(Station, Resources);
		}
	}

	void Chart(AFSSurveyStation* Station, APlayerController* Player, Domain::Tile Tile)
	{
		if (!Station)
		{
			return;
		}
		if (IsServer(Station))
		{
			(void)Station->Chart(Tile);
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(Station))
		{
			Remote->ServerChart(Station, Tile.Index());
		}
	}

	void InsertPrint(AFSSurveyStation* Station, APlayerController* Player)
	{
		if (!Station)
		{
			return;
		}
		if (IsServer(Station))
		{
			(void)Station->InsertPrintFrom(InventoryOf(Player));
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(Station))
		{
			Remote->ServerInsertPrint(Station);
		}
	}

	void TakeBackPrint(AFSSurveyStation* Station, APlayerController* Player)
	{
		if (!Station)
		{
			return;
		}
		if (IsServer(Station))
		{
			(void)Station->TakePrintBackTo(InventoryOf(Player));
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(Station))
		{
			Remote->ServerTakeBackPrint(Station);
		}
	}

	void Pin(const UObject* WorldContext, const Domain::NodeId& Node, const Domain::PinTarget& Target)
	{
		if (IsServer(WorldContext))
		{
			if (AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(WorldContext))
			{
				(void)Survey->PinToSource(Node, Target.Flowsheet, Target.Source);
			}
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(WorldContext))
		{
			Remote->ServerPin(FSText::From(Node.Value()), FSText::From(Target.Flowsheet.Value()), FSText::From(Target.Source.Value()));
		}
	}

	void Unpin(const UObject* WorldContext, const Domain::NodeId& Node)
	{
		if (IsServer(WorldContext))
		{
			if (AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(WorldContext))
			{
				(void)Survey->Unpin(Node);
			}
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(WorldContext))
		{
			Remote->ServerUnpin(FSText::From(Node.Value()));
		}
	}
}

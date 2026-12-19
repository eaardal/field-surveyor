#include "Survey/FSStationRequests.h"

#include "FGCharacterPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameObjects/FSSurveyStation.h"
#include "Infrastructure/FSInventoryPurse.h"
#include "Infrastructure/FSText.h"
#include "Survey/FSSurveyRemote.h"
#include "Survey/FSSurveySubsystem.h"

using namespace FieldSurveyor;

namespace
{
	UFGInventoryComponent* InventoryOf(const APlayerController* Player)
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
			FFSInventoryPurse Payer = FFSInventoryPurse::Of(Player);
			(void)Station->Sweep(Chosen, Payer);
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
			FFSInventoryPurse Payer = FFSInventoryPurse::Of(Player);
			(void)Station->Chart(Tile, Payer);
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(Station))
		{
			Remote->ServerChart(Station, Tile.Index());
		}
	}

	void TabletSweep(APlayerController* Player, const Domain::ResourceSet& Chosen)
	{
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Pawn)
		{
			return;
		}
		if (IsServer(Player))
		{
			FFSInventoryPurse Payer = FFSInventoryPurse::Of(Player);
			(void)AFSSurveyStation::SweepFromTablet(Player->GetWorld(), Chosen,
			                                        {Pawn->GetActorLocation().X, Pawn->GetActorLocation().Y}, Payer);
		}
		else if (UFSSurveyRemote* Remote = UFSSurveyRemote::OfLocalPlayer(Player))
		{
			TArray<FString> Resources;
			for (const Domain::ResourceId& Resource : Chosen)
			{
				Resources.Add(FSText::From(Resource.Value()));
			}
			Remote->ServerTabletSweep(Resources);
		}
	}
}

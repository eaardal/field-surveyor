#include "Infrastructure/FSDismantling.h"

#include "Equipment/FGBuildGun.h"
#include "Equipment/FGBuildGunDismantle.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "FieldSurveyor.h"

#if !WITH_EDITOR
#include "Patching/NativeHookManager.h"
#endif

namespace
{
	// Only the game thread dismantles, inside the server's RPC.
	bool GDismantlingNow = false;
	TWeakObjectPtr<UFGInventoryComponent> GDismantlingInventory;
	TWeakObjectPtr<AFGCharacterPlayer> GDismantlingPlayer;
}

void FFSDismantling::Listen()
{
#if !WITH_EDITOR
	SUBSCRIBE_METHOD_VIRTUAL(UFGBuildGunStateDismantle::Server_DismantleActors_Implementation,
	                         GetMutableDefault<UFGBuildGunStateDismantle>(),
		[](auto& Call, UFGBuildGunStateDismantle* Self, const TArray<AActor*>& Actors,
		   const TArray<FDismantleLightweightBundle>& Bundles)
		{
			// The refund goes to the build gun's inventory: its player's.
			AFGBuildGun* Gun = Self ? Self->GetBuildGun() : nullptr;
			const FScope Dismantling(Gun ? Gun->GetInventory() : nullptr,
			                         Gun ? Cast<AFGCharacterPlayer>(Gun->GetInstigator()) : nullptr);
			Call(Self, Actors, Bundles);
		});
	UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor: watching dismantles, to hand a station's print back whole"));
#endif
}

bool FFSDismantling::IsDismantling()
{
	return GDismantlingNow;
}

UFGInventoryComponent* FFSDismantling::Inventory()
{
	return GDismantlingNow ? GDismantlingInventory.Get() : nullptr;
}

AFGCharacterPlayer* FFSDismantling::Player()
{
	return GDismantlingNow ? GDismantlingPlayer.Get() : nullptr;
}

FFSDismantling::FScope::FScope(UFGInventoryComponent* Inventory, AFGCharacterPlayer* Player)
	: bWasDismantling(GDismantlingNow), OuterInventory(GDismantlingInventory), OuterPlayer(GDismantlingPlayer)
{
	GDismantlingNow = true;
	GDismantlingInventory = Inventory;
	GDismantlingPlayer = Player;
}

FFSDismantling::FScope::~FScope()
{
	GDismantlingNow = bWasDismantling;
	GDismantlingInventory = OuterInventory;
	GDismantlingPlayer = OuterPlayer;
}

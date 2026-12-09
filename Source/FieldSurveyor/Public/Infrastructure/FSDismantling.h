#pragma once

#include "CoreMinimal.h"

class AFGCharacterPlayer;
class UFGInventoryComponent;

// Who is dismantling, while the server's build gun dismantles (UFGBuildGunStateDismantle's
// Server_DismantleActors). The game takes each actor's refund, then hands it to the player's
// inventory; what does not fit goes in a crate rebuilt from item class and count alone, which
// loses an item's state, such as the Flowsheet a Flowsheet Print shows. So a Survey Station being
// dismantled hands its print over itself, whole, to this player (AFSSurveyStation::HandPrintOver).
// The hook goes through SML, which hooks only in the packaged game: in the editor no one is ever
// dismantling, unless a spec says so with a Scope.
class FIELDSURVEYOR_API FFSDismantling
{
public:
	static void Listen();

	// Whether the server's build gun is dismantling now (not when a refund is only previewed).
	static bool IsDismantling();
	// The inventory the refund goes to, and the player dismantling; null when unknown.
	static UFGInventoryComponent* Inventory();
	static AFGCharacterPlayer* Player();

	// Marks a dismantle under way until it goes out of scope.
	class FIELDSURVEYOR_API FScope
	{
	public:
		FScope(UFGInventoryComponent* Inventory, AFGCharacterPlayer* Player);
		~FScope();
		FScope(const FScope&) = delete;
		FScope& operator=(const FScope&) = delete;

	private:
		bool bWasDismantling;
		TWeakObjectPtr<UFGInventoryComponent> OuterInventory;
		TWeakObjectPtr<AFGCharacterPlayer> OuterPlayer;
	};
};

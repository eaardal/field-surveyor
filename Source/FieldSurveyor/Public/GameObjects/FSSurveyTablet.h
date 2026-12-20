#pragma once

#include "CoreMinimal.h"
#include "Equipment/FGEquipment.h"
#include "Presentation/FSHandSway.h"
#include "Survey/FSSurveyRecords.h"

#include "Domain/Route.h"

#include "FSSurveyTablet.generated.h"

class FFSTabletLiveScreen;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

// The Survey Tablet in the hand: a round CRT scope on a grip, held upright before the camera, low and
// to the right, its grip running down out of the view (the game's arms are not drawn holding
// equipment made only in C++, as with Field Architect's Flowsheet Print). Its round screen shows
// the Survey Map round the player,
// live (FFSTabletLiveScreen), and it sways with the player's walk (FFSHandSway), in step with the
// footfalls the game plays. Primary fire opens the same map fullscreen (UFSSurveyTabletWidget):
// charted tiles, their nodes and the player. It cannot sweep or chart; blips from a running sweep
// do not show.
//
// It keeps a route, which its item saves (its item state, as the game's Resource Scanner keeps
// what it scans for): waypoints at nodes or any spot, set on the opened map and followed in order.
// Its screen draws a dotted line along it. The server holds the route and replicates it to the
// owner, who asks the server to change it. Coming within twice the size of the next waypoint's
// ring on the screen drops it.
UCLASS()
class FIELDSURVEYOR_API AFSSurveyTablet : public AFGEquipment
{
	GENERATED_BODY()

	friend class FFSSurveyTabletSpec;

public:
	AFSSurveyTablet();

	// The art on the class defaults, once after engine init.
	static void ConfigureDefaults();

	// Opens the map on the local player's screen.
	void OpenMap();

	// The game played a footfall of the player holding it (FFSFootsteps).
	void FootDown();
	const FFSHandSway& Sway() const { return HandSway; }
	// Where the tablet sits before the eye, with the sway as it is now.
	FTransform HeldTransform() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- The route

	// As the server last sent it, on the owner's machine.
	FieldSurveyor::Domain::Route CurrentRoute() const;
	// Changes the route on the server, at once there and through the server from the owner's
	// machine. A node already on the route, or a 21st waypoint, is left out.
	void AddWaypoint(const FieldSurveyor::Domain::Waypoint& Waypoint);
	void RemoveWaypoint(int32 Index);
	void ClearRoute();
	// On the server: drops the waypoints the player stands within reach of (Domain::Route::Arrive):
	// twice the size of the waypoint's ring on the tablet's screen (FFSTabletLiveScreen::ArrivalReach).
	void ArriveAt(FieldSurveyor::Domain::WorldPoint Player);

	// What the item keeps, and the route from what it kept.
	FFSTabletItemState ItemState() const;
	void UseItemState(const FFSTabletItemState& State);

protected:
	virtual void HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction Action,
	                                               EDefaultEquipmentActionEvent ActionEvent) override;
	virtual void WasEquipped_Implementation() override;
	virtual void WasUnEquipped_Implementation() override;
	virtual void LoadFromItemState_Implementation(const FFGDynamicStruct& State) override;
	virtual FFGDynamicStruct SaveToItemState_Implementation() const override;

	UPROPERTY(VisibleAnywhere, Category = "Survey Tablet")
	TObjectPtr<USceneComponent> Root;

	// The tablet held before the local player's camera.
	UPROPERTY(VisibleAnywhere, Category = "Survey Tablet")
	TObjectPtr<UStaticMeshComponent> Held;


	// The glass's material, showing the live screen's picture: as a display, or as lit glass
	// (bScreenLit), as FS.TabletScreenLit says.
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScreenMaterial;
	bool bScreenLit = false;
	// The camera's exposure last logged, to log again only when it has changed a good deal.
	float LoggedExposure = 0.f;

private:
	void StartScreen();
	void DrawScreen();
	// Gives the glass the material FS.TabletScreenLit asks for, when it has none or another.
	void DressScreen();

	UFUNCTION(Server, Reliable)
	void Server_AddWaypoint(const FFSWaypointRecord& Waypoint);
	UFUNCTION(Server, Reliable)
	void Server_RemoveWaypoint(int32 Index);
	UFUNCTION(Server, Reliable)
	void Server_ClearRoute();

	// On the server: keeps the route, and saves it into the item when it is held.
	void KeepRoute(const FieldSurveyor::Domain::Route& Route);
	// On the server, every quarter second: the waypoints the holder has reached.
	void CheckArrival();

	// The route, in order; replicated to the owner only.
	UPROPERTY(Replicated)
	TArray<FFSWaypointRecord> mRoute;
	FTimerHandle ArrivalTimer;

	FFSHandSway HandSway;
	TSharedPtr<FFSTabletLiveScreen> LiveScreen;
	FTimerHandle ScreenTimer;
};

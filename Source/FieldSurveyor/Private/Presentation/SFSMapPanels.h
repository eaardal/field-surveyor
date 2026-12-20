#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

#include "Application/StationCommands.h"
#include "Domain/Ids.h"
#include "Domain/Route.h"

class FFSMapState;
class SFSPaymentDialog;
class SVerticalBox;

// One group of what the player can scan for, rebuilt when that changes (as research comes in): the
// resources, or the collectibles (the finds: Power Slugs, Somersloops, Mercer Spheres, crash
// sites). Its heading, with its own Select all and Unselect all, and a row each, which the row
// maker draws. The collectibles show only once there are any.
class SFSResourceList : public SCompoundWidget
{
public:
	DECLARE_DELEGATE_RetVal_OneParam(TSharedRef<SWidget>, FMakeRow, const FieldSurveyor::Domain::ResourceId&);
	DECLARE_DELEGATE_OneParam(FOnSelect, const FieldSurveyor::Domain::ResourceSet&);

	SLATE_BEGIN_ARGS(SFSResourceList) : _bCollectibles(false) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
		SLATE_ARGUMENT(bool, bCollectibles)
		// At the right of the heading (the map filter's purity toggles).
		SLATE_ARGUMENT(TSharedPtr<SWidget>, HeadingExtra)
		// With what the group lists.
		SLATE_EVENT(FOnSelect, OnSelectAll)
		SLATE_EVENT(FOnSelect, OnUnselectAll)
		SLATE_EVENT(FMakeRow, MakeRow)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	void Rebuild();

	TSharedPtr<FFSMapState> State;
	bool bCollectibles = false;
	FMakeRow MakeRow;
	TSharedPtr<SVerticalBox> Rows;
	FieldSurveyor::Domain::ResourceSet Listed;
	bool bListed = false;
};

// The map's filters: claimed and unclaimed, and a toggle per resource with the count of its nodes
// on the map by purity.
class SFSMapFilterPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSMapFilterPanel) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> MakeRow(const FieldSurveyor::Domain::ResourceId& Resource);

	TSharedPtr<FFSMapState> State;
};

// What is selected on the map: the tile, and the node with its purity, claimed state and
// satellites.
class SFSSelectionPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSSelectionPanel) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	FText TileText() const;
	FText NodeText() const;

private:
	TSharedPtr<FFSMapState> State;
};

// A Survey Tablet's route: each waypoint in order, how far along the route from the player it
// lies, and a button that removes it; how long the whole route is, and a button that clears it.
// The rows are made again when the route changes.
class SFSRoutePanel : public SCompoundWidget
{
public:
	DECLARE_DELEGATE_OneParam(FOnRemove, int32);

	SLATE_BEGIN_ARGS(SFSRoutePanel) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
		SLATE_EVENT(FOnRemove, OnRemove)
		SLATE_EVENT(FSimpleDelegate, OnClear)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	// A waypoint as the list names it: a node's resource and purity, or the tile a spot is in.
	FText WaypointName(const FieldSurveyor::Domain::Waypoint& Waypoint) const;
	// How far along the route from the player the waypoint lies; empty where the player is not known.
	FText DistanceTo(int32 Index) const;
	// Remakes the rows when the route has changed.
	void Rebuild();

private:
	TSharedPtr<FFSMapState> State;
	FOnRemove OnRemove;
	FSimpleDelegate OnClear;
	TSharedPtr<SVerticalBox> Rows;
	FieldSurveyor::Domain::Route Listed;
	bool bListed = false;
};

// What to sweep for: a box for each resource and find the player can sweep for, and the button
// that opens payment, with what a sweep costs or why it is off under it. The Survey Station's
// screen has it, and the Survey Tablet's with Remote Sweep.
class SFSSweepPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSSweepPanel) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
		SLATE_ATTRIBUTE(bool, CanOpen)
		SLATE_ATTRIBUTE(FText, Note)
		SLATE_EVENT(FSimpleDelegate, OnOpen)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	// What a sweep would get, as the note under the button says it.
	static FText NoteFor(FieldSurveyor::Application::SweepResult Result);
	// The payment step for a sweep of the resources: Power Shards from what the player carries, and
	// the power a station draws while its arm turns (PowerFrom says which).
	static TSharedRef<SFSPaymentDialog> Payment(const FieldSurveyor::Domain::ResourceSet& Chosen,
	                                            const TAttribute<int32>& CarriedShards, const FText& PowerFrom,
	                                            const TAttribute<bool>& CanPay, const TAttribute<FText>& Note,
	                                            const FSimpleDelegate& OnPay, const FSimpleDelegate& OnCancel);

private:
	TSharedRef<SWidget> MakeRow(const FieldSurveyor::Domain::ResourceId& Resource);

	TSharedPtr<FFSMapState> State;
};

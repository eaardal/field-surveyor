#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

#include "Domain/Ids.h"
#include "Domain/Route.h"

class FFSMapState;
class SVerticalBox;

// A list with a row per resource the player can scan for, rebuilt when that list changes (as
// research comes in). The row maker draws each row.
class SFSResourceList : public SCompoundWidget
{
public:
	DECLARE_DELEGATE_RetVal_OneParam(TSharedRef<SWidget>, FMakeRow, const FieldSurveyor::Domain::ResourceId&);

	SLATE_BEGIN_ARGS(SFSResourceList) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
		SLATE_EVENT(FMakeRow, MakeRow)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	void Rebuild();

	TSharedPtr<FFSMapState> State;
	FMakeRow MakeRow;
	TSharedPtr<SVerticalBox> Rows;
	FieldSurveyor::Domain::ResourceSet Listed;
	bool bListed = false;
};

// The map's filters: claimed, unclaimed and pinned, and a toggle per resource with the count of
// its nodes on the map by purity.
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

// What is selected on the map: the tile, and the node with its purity, claimed state, satellites
// and pin.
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

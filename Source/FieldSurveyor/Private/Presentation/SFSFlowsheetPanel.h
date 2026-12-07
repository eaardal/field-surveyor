#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

#include "Application/PinCommands.h"

#include <optional>

class AFSSurveyStation;
class APlayerController;
class FFSMapState;
class SVerticalBox;

// The station's link to Field Architect: the Print tray, the print's Flowsheet with its Source
// nodes, and pinning the selected node to the selected Source node. Hidden without Field
// Architect installed and enabled.
class SFSFlowsheetPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSFlowsheetPanel) : _Player(nullptr) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
		SLATE_ATTRIBUTE(AFSSurveyStation*, Station)
		SLATE_ARGUMENT(APlayerController*, Player)
		// Insert print: the screen opens the chooser of the prints the player carries.
		SLATE_EVENT(FSimpleDelegate, OnInsertPrint)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	// Collapsed without Field Architect.
	EVisibility SectionVisibility() const;
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	// What pinning the selected node to the selected Source node would give; unset when either
	// is missing.
	std::optional<FieldSurveyor::Application::PinToSourceResult> CheckPin() const;
	FText PinText() const;
	// What the panel says of the print in the tray: its Flowsheet's name, or why there is none.
	FText TrayText() const;
	bool IsTrayProblem() const;

private:
	void RebuildSources();
	TSharedRef<SWidget> MakeSourceRow(const FieldSurveyor::Domain::SourceNodeId& Source);

	TSharedPtr<FFSMapState> State;
	TAttribute<AFSSurveyStation*> Station;
	TWeakObjectPtr<APlayerController> Player;
	FSimpleDelegate OnInsertPrint;
	TSharedPtr<SVerticalBox> SourceRows;
	// What the rows were built for: the Flowsheet and its Source node ids.
	FString Listed;
};

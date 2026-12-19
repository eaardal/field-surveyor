#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "Domain/Ids.h"
#include "Domain/Node.h"

#include <optional>

class FFSMapState;
class SBox;

// The card beside the cursor over a node marker: the node's resource, kind, purity and claim, and
// what each building that fits it gets from it at 100% and at 250% (Domain::ExtractionTable). For
// a find, only what it is and whether it is still there.
// It lies over the Survey Map, the same size, and lets every click through.
class SFSNodeTooltip : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFSNodeTooltip) {}
		SLATE_ARGUMENT(TSharedPtr<FFSMapState>, State)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	// The node the card shows; none while it is hidden.
	const std::optional<FieldSurveyor::Domain::NodeId>& ShownNode() const { return Shown; }

private:
	TSharedRef<SWidget> MakeCard(const FieldSurveyor::Domain::Node& Node) const;
	static TSharedRef<SWidget> Framed(const TSharedRef<SWidget>& Card);
	FVector2D CardPosition() const;
	FVector2D CardSize() const;

	TSharedPtr<FFSMapState> State;
	TSharedPtr<SBox> CardHost;
	std::optional<FieldSurveyor::Domain::NodeId> Shown;
};

#include "Presentation/SFSFlowsheetPanel.h"

#include "GameFramework/PlayerController.h"
#include "GameObjects/FSSurveyStation.h"
#include "Infrastructure/FSText.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSResourceInfo.h"
#include "Presentation/FSUiStyle.h"
#include "Presentation/FSUiWidgets.h"
#include "Survey/FSStationRequests.h"

#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using namespace FieldSurveyor;

namespace
{
	constexpr float SourceIconSize = 20.f;

	FString SourceSummary(const Domain::SourceNode& Source, int32 Pinned)
	{
		return FString::Printf(TEXT("%s, %s, %s machines, %s/min, %d pinned"),
		                       Source.ExtractorName.empty() ? TEXT("extractor") : *FSText::From(Source.ExtractorName),
		                       *FSResourceInfo::PurityName(Source.PlannedPurity).ToString(),
		                       *FText::AsNumber(Source.Machines).ToString(), *FText::AsNumber(Source.Rate).ToString(), Pinned);
	}
}

void SFSFlowsheetPanel::Construct(const FArguments& InArgs)
{
	State = InArgs._State;
	Station = InArgs._Station;
	Player = InArgs._Player;
	OnInsertPrint = InArgs._OnInsertPrint;
	TSharedPtr<FFSMapState> Shared = State;

	auto Installed = [Shared]() { return Shared->HasFieldArchitect() ? EVisibility::Visible : EVisibility::Collapsed; };
	auto NotInstalled = [Shared]() { return Shared->HasFieldArchitect() ? EVisibility::Collapsed : EVisibility::Visible; };

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("FlowsheetHeading", "FLOWSHEET"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(SBox)
			.Visibility_Lambda(NotInstalled)
			[
				FSUi::Note(LOCTEXT("NoFieldArchitect", "With Field Architect installed, put a Flowsheet Print in the tray "
				                                       "to pin nodes to its Source nodes."))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(SVerticalBox)
			.Visibility_Lambda(Installed)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Text(TAttribute<FText>::CreateSP(this, &SFSFlowsheetPanel::TrayText))
				.Font_Lambda([this]() { return FSUiStyle::Font(IsTrayProblem() ? 10 : 11, !IsTrayProblem()); })
				.ColorAndOpacity_Lambda([this]() { return FSlateColor(IsTrayProblem() ? FSUiStyle::Warning : FSUiStyle::Phosphor); })
				.AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 4.f, 0.f)
				[
					FSUi::Button(LOCTEXT("InsertPrint", "Insert print..."), FOnClicked::CreateLambda([this]()
					{
						OnInsertPrint.ExecuteIfBound();
						return FReply::Handled();
					}))
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(4.f, 0.f, 0.f, 0.f)
				[
					FSUi::Button(LOCTEXT("TakePrint", "Take print"),
					             FOnClicked::CreateLambda([this]()
					             {
						             FSStationRequests::TakeBackPrint(Station.Get(), Player.Get());
						             return FReply::Handled();
					             }),
					             TAttribute<bool>::CreateLambda([this]() { return Station.Get() && Station.Get()->HasPrint(); }))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
			[
				SAssignNew(SourceRows, SVerticalBox)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 4.f, 0.f)
				[
					FSUi::Button(LOCTEXT("PinNode", "Pin node"),
					             FOnClicked::CreateLambda([this]()
					             {
						             const Domain::FlowsheetDescription* Print = State->PrintDescription();
						             if (Print && State->SelectedNode && State->SelectedSource)
						             {
							             FSStationRequests::Pin(Station.Get(), *State->SelectedNode,
							                                    Domain::PinTarget{Print->Id, *State->SelectedSource});
						             }
						             return FReply::Handled();
					             }),
					             TAttribute<bool>::CreateLambda([this]()
					             {
						             const std::optional<Application::PinToSourceResult> Check = CheckPin();
						             return Check == Application::PinToSourceResult::Pinned
							             || Check == Application::PinToSourceResult::Moved;
					             }))
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(4.f, 0.f, 0.f, 0.f)
				[
					FSUi::Button(LOCTEXT("UnpinNode", "Unpin node"),
					             FOnClicked::CreateLambda([this]()
					             {
						             if (State->SelectedNode)
						             {
							             FSStationRequests::Unpin(Station.Get(), *State->SelectedNode);
						             }
						             return FReply::Handled();
					             }),
					             TAttribute<bool>::CreateLambda([this]()
					             {
						             return State->SelectedNode && State->Pins.TargetOf(*State->SelectedNode).has_value();
					             }))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
			[
				FSUi::Note(TAttribute<FText>::CreateSP(this, &SFSFlowsheetPanel::PinText))
			]
		]
	];
	RebuildSources();
}

void SFSFlowsheetPanel::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	FString Now;
	if (const Domain::FlowsheetDescription* Print = State->PrintDescription())
	{
		Now = FSText::From(Print->Id.Value());
		for (const Domain::SourceNode& Source : Print->Sources)
		{
			Now += TEXT("|") + FSText::From(Source.Id.Value());
		}
	}
	if (Now != Listed)
	{
		RebuildSources();
	}
}

void SFSFlowsheetPanel::RebuildSources()
{
	SourceRows->ClearChildren();
	Listed.Reset();
	const Domain::FlowsheetDescription* Print = State->PrintDescription();
	if (!Print)
	{
		return;
	}
	Listed = FSText::From(Print->Id.Value());
	for (const Domain::SourceNode& Source : Print->Sources)
	{
		Listed += TEXT("|") + FSText::From(Source.Id.Value());
		SourceRows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			MakeSourceRow(Source.Id)
		];
	}
	if (Print->Sources.empty())
	{
		SourceRows->AddSlot().AutoHeight()
		[
			FSUi::Note(LOCTEXT("NoSources", "This Flowsheet has no Source nodes."))
		];
	}
}

TSharedRef<SWidget> SFSFlowsheetPanel::MakeSourceRow(const Domain::SourceNodeId& SourceId)
{
	TSharedPtr<FFSMapState> Shared = State;
	auto Find = [Shared, SourceId]() -> const Domain::SourceNode*
	{
		const Domain::FlowsheetDescription* Print = Shared->PrintDescription();
		return Print ? Print->FindSource(SourceId) : nullptr;
	};
	const Domain::SourceNode* Source = Find();
	const Domain::ResourceId Resource = Source ? Source->Resource : Domain::ResourceId{};
	const FSlateBrush* Icon = FSResourceInfo::Icon(Resource);
	auto IsSelected = [Shared, SourceId]() { return Shared->SelectedSource && *Shared->SelectedSource == SourceId; };
	return SNew(SButton)
		.ButtonStyle(&FSUiStyle::Button())
		.OnClicked_Lambda([Shared, SourceId]()
		{
			Shared->SelectedSource = SourceId;
			return FReply::Handled();
		})
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
			[
				SNew(SBox)
				.WidthOverride(SourceIconSize)
				.HeightOverride(SourceIconSize)
				[
					SNew(SImage).Image(Icon ? Icon : FSUiStyle::Fill()).ColorAndOpacity(Icon ? FLinearColor::White : FSUiStyle::Faint)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(FSResourceInfo::Name(Resource))
					.Font(FSUiStyle::Font(10, true))
					.ColorAndOpacity_Lambda([IsSelected]() { return FSlateColor(IsSelected() ? FSUiStyle::Selection : FSUiStyle::Phosphor); })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([Shared, Find]()
					{
						const Domain::SourceNode* Now = Find();
						const Domain::FlowsheetDescription* Print = Shared->PrintDescription();
						if (!Now || !Print)
						{
							return FText();
						}
						const int32 Pinned = static_cast<int32>(Shared->Pins.NodesPinnedTo(Domain::PinTarget{Print->Id, Now->Id}).size());
						return FText::FromString(SourceSummary(*Now, Pinned));
					})
					.Font(FSUiStyle::Font(9))
					.ColorAndOpacity(FSUiStyle::Dim)
					.AutoWrapText(true)
				]
			]
		];
}

std::optional<Application::PinToSourceResult> SFSFlowsheetPanel::CheckPin() const
{
	const Domain::FlowsheetDescription* Print = State->PrintDescription();
	const Domain::Node* Node = State->SelectedNode ? State->FindNode(*State->SelectedNode) : nullptr;
	if (!Print || !Node || !State->SelectedSource)
	{
		return std::nullopt;
	}
	Domain::PinBoard Trial = State->Pins;
	return Application::PinToSource(Trial, *Node, *Print, *State->SelectedSource);
}

FText SFSFlowsheetPanel::PinText() const
{
	const AFSSurveyStation* Held = Station.Get();
	if (!Held || !Held->HasPrint())
	{
		return LOCTEXT("PinNeedsPrint", "Insert a Flowsheet Print to pin nodes to its Source nodes.");
	}
	if (!State->PrintDescription())
	{
		return LOCTEXT("PinWaits", "Waiting for Field Architect to describe the Flowsheet.");
	}
	if (!State->SelectedSource)
	{
		return LOCTEXT("PinPickSource", "Select a Source node above, and a node on the map.");
	}
	const std::optional<Application::PinToSourceResult> Check = CheckPin();
	if (!Check)
	{
		return LOCTEXT("PinPickNode", "Select a node on the map to pin to it.");
	}
	switch (*Check)
	{
	case Application::PinToSourceResult::Pinned: return LOCTEXT("PinReady", "Pins the node. The Flowsheet itself does not change.");
	case Application::PinToSourceResult::Moved: return LOCTEXT("PinMoves", "Moves the node's pin here: a node holds one pin.");
	case Application::PinToSourceResult::Unchanged: return LOCTEXT("PinDone", "Pinned here.");
	case Application::PinToSourceResult::WrongResource: return LOCTEXT("PinWrong", "This node is not of the Source node's resource.");
	case Application::PinToSourceResult::NoSuchSource: return LOCTEXT("PinGone", "The Flowsheet no longer has this Source node.");
	}
	return FText();
}

FText SFSFlowsheetPanel::TrayText() const
{
	const AFSSurveyStation* Held = Station.Get();
	if (!Held || !Held->HasPrint())
	{
		return LOCTEXT("TrayEmpty", "The Print tray is empty.");
	}
	if (const Domain::FlowsheetDescription* Print = State->PrintDescription())
	{
		return FText::FromString(FSText::From(Print->Name));
	}
	if (!State->FieldArchitectDescribes())
	{
		return LOCTEXT("PrintNoLink", "This version of Field Architect can't share its Flowsheets with Field Surveyor yet, "
		                              "so the print's Flowsheet can't be named or its Source nodes listed.");
	}
	return State->PrintStatus() == Domain::DescribeStatus::Missing
		? LOCTEXT("PrintMissing", "This print's Flowsheet is no longer in this save.")
		: LOCTEXT("PrintAsking", "Asking Field Architect about this print's Flowsheet...");
}

bool SFSFlowsheetPanel::IsTrayProblem() const
{
	const AFSSurveyStation* Held = Station.Get();
	return Held && Held->HasPrint() && !State->PrintDescription();
}

#undef LOCTEXT_NAMESPACE

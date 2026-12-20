#include "Presentation/SFSMapPanels.h"

#include "Domain/Bearing.h"
#include "GameObjects/FSItems.h"
#include "GameObjects/FSSurveyStation.h"
#include "Infrastructure/FSText.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSResourceInfo.h"
#include "Presentation/FSUiStyle.h"
#include "Presentation/FSUiWidgets.h"
#include "Presentation/SFSPaymentDialog.h"

#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using namespace FieldSurveyor;

namespace
{
	constexpr float ListIconSize = 20.f;
	constexpr float SweepIconSize = 18.f;
	constexpr float CountColumnWidth = 36.f;
	// A count in a purity toggled off.
	constexpr float HiddenPurityOpacity = 0.3f;

	TSharedRef<SWidget> CountCell(const TAttribute<FText>& Text, const TAttribute<FSlateColor>& Color)
	{
		return SNew(SBox)
			.WidthOverride(CountColumnWidth)
			.HAlign(HAlign_Right)
			[
				SNew(STextBlock).Text(Text).Font(FSUiStyle::Font(10, true)).ColorAndOpacity(Color)
			];
	}

	// A purity column's colour, faint while the purity is toggled off.
	TAttribute<FSlateColor> PurityColumnColor(const TSharedPtr<FFSMapState>& Shared, Domain::Purity Purity, const FLinearColor& Color)
	{
		return TAttribute<FSlateColor>::CreateLambda([Shared, Purity, Color]()
		{
			return FSlateColor(Shared->Filter.ShowsPurity(Purity) ? Color : Color.CopyWithNewOpacity(HiddenPurityOpacity));
		});
	}

	// A purity column's heading: its letter, with a box that shows or hides the purity on the map.
	TSharedRef<SWidget> PurityColumnToggle(const TSharedPtr<FFSMapState>& Shared, Domain::Purity Purity, const FText& Letter,
	                                       const FLinearColor& Color)
	{
		return SNew(SBox)
			.WidthOverride(CountColumnWidth)
			.HAlign(HAlign_Right)
			[
				SNew(SCheckBox)
				.ToolTipText(FText::Format(LOCTEXT("PurityToggleTip", "Show {0} nodes on the map"), FSResourceInfo::PurityName(Purity)))
				.IsChecked_Lambda([Shared, Purity]()
				{
					return Shared->Filter.ShowsPurity(Purity) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
				})
				.OnCheckStateChanged_Lambda([Shared, Purity](ECheckBoxState Checked)
				{
					Shared->Filter.ShowPurity(Purity, Checked == ECheckBoxState::Checked);
				})
				[
					SNew(STextBlock).Text(Letter).Font(FSUiStyle::Font(10, true)).ColorAndOpacity(Color)
				]
			];
	}
}

namespace
{
	// Shows or hides a group's resources on the map, leaving the rest as they are.
	void ShowOnMap(FFSMapState& State, const Domain::ResourceSet& Group, bool bShow)
	{
		for (const Domain::ResourceId& Resource : Group)
		{
			if (bShow)
			{
				State.Filter.Hidden.erase(Resource);
			}
			else
			{
				State.Filter.Hidden.insert(Resource);
			}
		}
	}

	// Ticks or unticks a group's resources to sweep for, leaving the rest as they are.
	void ChooseToSweep(FFSMapState& State, const Domain::ResourceSet& Group, bool bChoose)
	{
		for (const Domain::ResourceId& Resource : Group)
		{
			if (bChoose)
			{
				State.SweepChoice.insert(Resource);
			}
			else
			{
				State.SweepChoice.erase(Resource);
			}
		}
	}
}

// --- SFSResourceList

void SFSResourceList::Construct(const FArguments& InArgs)
{
	State = InArgs._State;
	bCollectibles = InArgs._bCollectibles;
	MakeRow = InArgs._MakeRow;
	const TSharedPtr<FFSMapState> Shared = State;
	const bool bGroup = bCollectibles;
	const FOnSelect OnSelectAll = InArgs._OnSelectAll;
	const FOnSelect OnUnselectAll = InArgs._OnUnselectAll;
	auto Act = [Shared, bGroup](const FOnSelect& Event)
	{
		return [Shared, bGroup, Event]()
		{
			if (Shared)
			{
				Event.ExecuteIfBound(Shared->ScannableOf(bGroup));
			}
		};
	};
	TSharedRef<SHorizontalBox> Heading = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			FSUi::Heading(bCollectibles ? LOCTEXT("Collectibles", "COLLECTIBLES") : LOCTEXT("Resources", "RESOURCES"))
		];
	if (InArgs._HeadingExtra)
	{
		Heading->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			InArgs._HeadingExtra.ToSharedRef()
		];
	}
	ChildSlot
	[
		SNew(SVerticalBox)
		// The collectibles, once there are any.
		.Visibility_Lambda([this]()
		{
			return bCollectibles && Listed.empty() ? EVisibility::Collapsed : EVisibility::Visible;
		})
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
		[
			Heading
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			FSUi::SelectAllRow(Act(OnSelectAll), Act(OnUnselectAll))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SAssignNew(Rows, SVerticalBox)
		]
	];
	Rebuild();
}

void SFSResourceList::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	if (State && (!bListed || State->ScannableOf(bCollectibles) != Listed))
	{
		Rebuild();
	}
}

void SFSResourceList::Rebuild()
{
	Rows->ClearChildren();
	if (!State)
	{
		return;
	}
	Listed = State->ScannableOf(bCollectibles);
	bListed = true;
	if (Listed.empty())
	{
		Rows->AddSlot().AutoHeight()
		[
			FSUi::Note(LOCTEXT("NothingScannable", "Nothing to scan for yet."))
		];
		return;
	}
	if (!MakeRow.IsBound())
	{
		return;
	}
	for (const Domain::ResourceId& Resource : FSResourceInfo::SortedByName(Listed))
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 1.f)
		[
			MakeRow.Execute(Resource)
		];
	}
}

// --- SFSMapFilterPanel

void SFSMapFilterPanel::Construct(const FArguments& InArgs)
{
	State = InArgs._State;
	TSharedPtr<FFSMapState> Shared = State;
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("OnTheMap", "ON THE MAP"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
			[
				FSUi::Toggle(LOCTEXT("Unclaimed", "Unclaimed"),
				             [Shared]() { return Shared->Filter.ShowUnclaimed; },
				             [Shared](bool bOn) { Shared->Filter.ShowUnclaimed = bOn; })
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				FSUi::Toggle(LOCTEXT("Claimed", "Claimed"),
				             [Shared]() { return Shared->Filter.ShowClaimed; },
				             [Shared](bool bOn) { Shared->Filter.ShowClaimed = bOn; })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
		[
			SNew(SFSResourceList)
			.State(State)
			.HeadingExtra(SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					PurityColumnToggle(Shared, Domain::Purity::Impure, LOCTEXT("ImpureShort", "I"), FSUiStyle::Impure)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					PurityColumnToggle(Shared, Domain::Purity::Normal, LOCTEXT("NormalShort", "N"), FSUiStyle::Normal)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					PurityColumnToggle(Shared, Domain::Purity::Pure, LOCTEXT("PureShort", "P"), FSUiStyle::Pure)
				])
			.OnSelectAll_Lambda([Shared](const Domain::ResourceSet& Group) { ShowOnMap(*Shared, Group, true); })
			.OnUnselectAll_Lambda([Shared](const Domain::ResourceSet& Group) { ShowOnMap(*Shared, Group, false); })
			.MakeRow(SFSResourceList::FMakeRow::CreateSP(this, &SFSMapFilterPanel::MakeRow))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
		[
			SNew(SFSResourceList)
			.State(State)
			.bCollectibles(true)
			.OnSelectAll_Lambda([Shared](const Domain::ResourceSet& Group) { ShowOnMap(*Shared, Group, true); })
			.OnUnselectAll_Lambda([Shared](const Domain::ResourceSet& Group) { ShowOnMap(*Shared, Group, false); })
			.MakeRow(SFSResourceList::FMakeRow::CreateSP(this, &SFSMapFilterPanel::MakeRow))
		]
	];
}

TSharedRef<SWidget> SFSMapFilterPanel::MakeRow(const Domain::ResourceId& Resource)
{
	TSharedPtr<FFSMapState> Shared = State;
	auto Count = [Shared, Resource](Domain::Purity Purity)
	{
		return TAttribute<FText>::CreateLambda([Shared, Resource, Purity]()
		{
			const auto Found = Shared->Counts.find(Resource);
			if (Found == Shared->Counts.end())
			{
				return FText::FromString(TEXT("-"));
			}
			const Domain::PurityCounts& Counts = Found->second;
			const int32 Value = Purity == Domain::Purity::Impure ? Counts.Impure
			                  : Purity == Domain::Purity::Normal ? Counts.Normal
			                                                     : Counts.Pure;
			return Value > 0 ? FText::AsNumber(Value) : FText::FromString(TEXT("-"));
		});
	};
	// A find has no purity: one count, of all on the map.
	auto Total = TAttribute<FText>::CreateLambda([Shared, Resource]()
	{
		const auto Found = Shared->Counts.find(Resource);
		const int32 Value = Found == Shared->Counts.end() ? 0 : Found->second.Total();
		return Value > 0 ? FText::AsNumber(Value) : FText::FromString(TEXT("-"));
	});
	const FSlateBrush* Icon = FSResourceInfo::Icon(Resource);
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(SCheckBox)
			.IsChecked_Lambda([Shared, Resource]()
			{
				return Shared->Filter.Hidden.contains(Resource) ? ECheckBoxState::Unchecked : ECheckBoxState::Checked;
			})
			.OnCheckStateChanged_Lambda([Shared, Resource](ECheckBoxState Checked)
			{
				if (Checked == ECheckBoxState::Checked)
				{
					Shared->Filter.Hidden.erase(Resource);
				}
				else
				{
					Shared->Filter.Hidden.insert(Resource);
				}
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
				[
					SNew(SBox)
					.WidthOverride(ListIconSize)
					.HeightOverride(ListIconSize)
					[
						SNew(SImage).Image(Icon ? Icon : FSUiStyle::Fill()).ColorAndOpacity(Icon ? FLinearColor::White : FSUiStyle::Faint)
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(FSResourceInfo::Name(Resource)).Font(FSUiStyle::Font(10)).ColorAndOpacity(FSUiStyle::Phosphor)
				]
			]
		];
	if (State->IsFind(Resource))
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(CountColumnWidth * 2.f)
		];
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			CountCell(Total, FSlateColor(FSUiStyle::Find))
		];
		return Row;
	}
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		CountCell(Count(Domain::Purity::Impure), PurityColumnColor(Shared, Domain::Purity::Impure, FSUiStyle::Impure))
	];
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		CountCell(Count(Domain::Purity::Normal), PurityColumnColor(Shared, Domain::Purity::Normal, FSUiStyle::Normal))
	];
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		CountCell(Count(Domain::Purity::Pure), PurityColumnColor(Shared, Domain::Purity::Pure, FSUiStyle::Pure))
	];
	return Row;
}

// --- SFSSelectionPanel

void SFSSelectionPanel::Construct(const FArguments& InArgs)
{
	State = InArgs._State;
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("Selected", "SELECTED"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Text(this, &SFSSelectionPanel::TileText)
			.Font(FSUiStyle::Font(11, true))
			.ColorAndOpacity(FSUiStyle::Phosphor)
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Text(this, &SFSSelectionPanel::NodeText)
			.Font(FSUiStyle::Font(10))
			.ColorAndOpacity(FSUiStyle::Phosphor)
			.AutoWrapText(true)
		]
	];
}

FText SFSSelectionPanel::TileText() const
{
	if (!State || !State->SelectedTile)
	{
		return LOCTEXT("NothingSelected", "Nothing selected");
	}
	const Domain::Tile Tile = *State->SelectedTile;
	return FText::Format(State->Charted.IsCharted(Tile) ? LOCTEXT("TileCharted", "Tile {0}: charted")
	                                                    : LOCTEXT("TileUncharted", "Tile {0}: uncharted"),
	                     FText::FromString(FSResourceInfo::TileName(Tile)));
}

FText SFSSelectionPanel::NodeText() const
{
	const Domain::Node* Node = State && State->SelectedNode ? State->FindNode(*State->SelectedNode) : nullptr;
	if (!Node)
	{
		return FText();
	}
	auto Claimed = [](bool bClaimed)
	{
		return bClaimed ? LOCTEXT("ClaimedState", "claimed") : LOCTEXT("UnclaimedState", "unclaimed");
	};
	FTextBuilder Text;
	Text.AppendLine(FSResourceInfo::Name(Node->Resource));
	if (Domain::IsFind(Node->Kind))
	{
		const FText Kind = FSResourceInfo::KindBeside(Node->Kind);
		Text.AppendLine(Kind.IsEmpty() ? FSResourceInfo::ClaimName(*Node)
		                               : FText::Format(LOCTEXT("FindSummary", "{0}, {1}"), Kind, FSResourceInfo::ClaimName(*Node)));
		return Text.ToText();
	}
	Text.AppendLine(FText::Format(LOCTEXT("NodeSummary", "{0}, {1}, {2}"), FSResourceInfo::KindName(Node->Kind),
	                              FSResourceInfo::PurityName(Node->Purity), Claimed(Node->Claimed)));
	// The building on it, with Extractor Telemetry.
	if (const Domain::ExtractorReading* Reading = State->ReadingOf(*Node))
	{
		Text.AppendLine(FText::Format(LOCTEXT("BuiltAt", "{0} at {1}"), FText::FromString(UTF8_TO_TCHAR(Reading->Building.c_str())),
		                              FSResourceInfo::ClockText(Reading->Clock)));
		Text.AppendLine(Reading->TakesSomersloops
			? FText::Format(LOCTEXT("ShardsAndSloops", "Power Shards {0}, Somersloops {1}"), FText::AsNumber(Reading->PowerShards),
			                FText::AsNumber(Reading->Somersloops))
			: FText::Format(LOCTEXT("ShardsOnly", "Power Shards {0}"), FText::AsNumber(Reading->PowerShards)));
		if (const std::optional<Domain::Output> Output = State->OutputOf(*Node))
		{
			Text.AppendLine(FText::Format(LOCTEXT("OutputNow", "Output {0}"), FSResourceInfo::RateText(Output->Rate, Output->Unit)));
		}
	}
	if (!Node->Satellites.empty())
	{
		Text.AppendLine(FText::Format(LOCTEXT("Satellites", "{0} satellite nodes:"), FText::AsNumber(static_cast<int32>(Node->Satellites.size()))));
		for (const Domain::WellSatellite& Satellite : Node->Satellites)
		{
			Text.AppendLine(FText::Format(LOCTEXT("Satellite", "  {0}, {1}"), FSResourceInfo::PurityName(Satellite.Purity),
			                              Claimed(Satellite.Claimed)));
		}
	}
	return Text.ToText();
}

void SFSRoutePanel::Construct(const FArguments& InArgs)
{
	State = InArgs._State;
	OnRemove = InArgs._OnRemove;
	OnClear = InArgs._OnClear;
	const TSharedPtr<FFSMapState> Shared = State;
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("Route", "ROUTE"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SAssignNew(Rows, SVerticalBox)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Font(FSUiStyle::Font(10, true))
				.ColorAndOpacity(FSUiStyle::Dim)
				.Text_Lambda([Shared]()
				{
					if (!Shared || Shared->Route.IsEmpty() || !Shared->Player)
					{
						return FText();
					}
					return FText::Format(LOCTEXT("RouteLength", "{0} in all"), FSResourceInfo::DistanceText(Shared->Route.LengthFrom(*Shared->Player)));
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				FSUi::Button(LOCTEXT("ClearRoute", "Clear route"), FOnClicked::CreateLambda([this]()
				{
					OnClear.ExecuteIfBound();
					return FReply::Handled();
				}), TAttribute<bool>::CreateLambda([Shared]() { return Shared && !Shared->Route.IsEmpty(); }))
			]
		]
	];
	Rebuild();
}

void SFSRoutePanel::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	Rebuild();
}

void SFSRoutePanel::Rebuild()
{
	if (!State || !Rows || (bListed && Listed == State->Route))
	{
		return;
	}
	Listed = State->Route;
	bListed = true;
	Rows->ClearChildren();
	if (Listed.IsEmpty())
	{
		Rows->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("NoWaypoints", "No waypoints")).Font(FSUiStyle::Font(10)).ColorAndOpacity(FSUiStyle::Phosphor)
		];
		return;
	}
	for (int32 Index = 0; Index < static_cast<int32>(Listed.Count()); ++Index)
	{
		const FLinearColor Color = Index == 0 ? FSUiStyle::Selection : FSUiStyle::Phosphor;
		Rows->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SBox).WidthOverride(18.f)
				[
					SNew(STextBlock).Text(FText::AsNumber(Index + 1)).Font(FSUiStyle::Font(11, true)).ColorAndOpacity(Color)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(WaypointName(Listed.Waypoints()[Index])).Font(FSUiStyle::Font(10)).ColorAndOpacity(Color)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f)
			[
				SNew(STextBlock)
				.Text_Lambda([this, Index]() { return DistanceTo(Index); })
				.Font(FSUiStyle::Font(10, true))
				.ColorAndOpacity(FSUiStyle::Dim)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SButton)
				.ButtonStyle(&FSUiStyle::Button())
				.ToolTipText(LOCTEXT("RemoveWaypoint", "Remove this waypoint"))
				.OnClicked_Lambda([this, Index]()
				{
					OnRemove.ExecuteIfBound(Index);
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("\u00D7"))).Font(FSUiStyle::Font(10, true)).ColorAndOpacity(FSUiStyle::Phosphor)
				]
			]
		];
	}
}

FText SFSRoutePanel::WaypointName(const Domain::Waypoint& Waypoint) const
{
	if (Waypoint.IsNode())
	{
		const Domain::Node* Node = State ? State->FindNode(Waypoint.Node) : nullptr;
		return Node ? FText::Format(LOCTEXT("NodeWaypoint", "{0}, {1}"), FSResourceInfo::Name(Node->Resource),
		                            FSResourceInfo::PurityName(Node->Purity))
		            : LOCTEXT("UnknownNodeWaypoint", "A node");
	}
	const std::optional<Domain::Tile> Tile = State && State->Grid ? State->Grid->TileAt(Waypoint.At) : std::nullopt;
	return Tile ? FText::Format(LOCTEXT("SpotWaypoint", "A spot in {0}"), FText::FromString(FSResourceInfo::TileName(*Tile)))
	            : LOCTEXT("SpotWaypointOffMap", "A spot");
}

FText SFSRoutePanel::DistanceTo(int32 Index) const
{
	if (!State || !State->Player || Index < 0 || Index >= static_cast<int32>(State->Route.Count()))
	{
		return FText();
	}
	double Along = 0.0;
	Domain::WorldPoint From = *State->Player;
	for (int32 Leg = 0; Leg <= Index; ++Leg)
	{
		const Domain::WorldPoint To = State->Route.Waypoints()[Leg].At;
		Along += Domain::DistanceCm(From, To);
		From = To;
	}
	return FSResourceInfo::DistanceText(Along);
}

// --- SFSSweepPanel

void SFSSweepPanel::Construct(const FArguments& InArgs)
{
	State = InArgs._State;
	const TSharedPtr<FFSMapState> Shared = State;
	const FSimpleDelegate OnOpen = InArgs._OnOpen;
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FSUi::Heading(LOCTEXT("SweepHeading", "SWEEP FOR"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
		[
			SNew(SFSResourceList)
			.State(State)
			.OnSelectAll_Lambda([Shared](const Domain::ResourceSet& Group) { ChooseToSweep(*Shared, Group, true); })
			.OnUnselectAll_Lambda([Shared](const Domain::ResourceSet& Group) { ChooseToSweep(*Shared, Group, false); })
			.MakeRow(SFSResourceList::FMakeRow::CreateSP(this, &SFSSweepPanel::MakeRow))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
		[
			SNew(SFSResourceList)
			.State(State)
			.bCollectibles(true)
			.OnSelectAll_Lambda([Shared](const Domain::ResourceSet& Group) { ChooseToSweep(*Shared, Group, true); })
			.OnUnselectAll_Lambda([Shared](const Domain::ResourceSet& Group) { ChooseToSweep(*Shared, Group, false); })
			.MakeRow(SFSResourceList::FMakeRow::CreateSP(this, &SFSSweepPanel::MakeRow))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			FSUi::Button(LOCTEXT("Sweep", "Sweep..."),
			             FOnClicked::CreateLambda([OnOpen]()
			             {
				             OnOpen.ExecuteIfBound();
				             return FReply::Handled();
			             }),
			             InArgs._CanOpen)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			FSUi::Note(InArgs._Note)
		]
	];
}

TSharedRef<SWidget> SFSSweepPanel::MakeRow(const Domain::ResourceId& Resource)
{
	TSharedPtr<FFSMapState> Shared = State;
	const FSlateBrush* Icon = FSResourceInfo::Icon(Resource);
	return SNew(SCheckBox)
		.IsChecked_Lambda([Shared, Resource]()
		{
			return Shared->SweepChoice.contains(Resource) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
		})
		.OnCheckStateChanged_Lambda([Shared, Resource](ECheckBoxState Checked)
		{
			if (Checked == ECheckBoxState::Checked)
			{
				Shared->SweepChoice.insert(Resource);
			}
			else
			{
				Shared->SweepChoice.erase(Resource);
			}
		})
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
			[
				SNew(SBox)
				.WidthOverride(SweepIconSize)
				.HeightOverride(SweepIconSize)
				[
					SNew(SImage).Image(Icon ? Icon : FSUiStyle::Fill()).ColorAndOpacity(Icon ? FLinearColor::White : FSUiStyle::Faint)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FSResourceInfo::Name(Resource)).Font(FSUiStyle::Font(10)).ColorAndOpacity(FSUiStyle::Phosphor)
			]
		];
}

FText SFSSweepPanel::NoteFor(Application::SweepResult Result)
{
	switch (Result)
	{
	case Application::SweepResult::Started:
		return FText::Format(LOCTEXT("SweepCost", "{0} Power {0}|plural(one=Shard,other=Shards), +{1} MW for {2} s"),
		                     FText::AsNumber(Domain::Sweep::PowerShardCost), FText::AsNumber(AFSSurveyStation::SweepPowerMW),
		                     FText::AsNumber(Domain::Sweep::ArmTurnSeconds));
	case Application::SweepResult::NothingChosen: return FText();
	case Application::SweepResult::NotScannable: return LOCTEXT("SweepNotScannable", "Something ticked can't be swept for yet");
	case Application::SweepResult::NoStation: return LOCTEXT("SweepNoStation", "No Survey Station");
	case Application::SweepResult::NoUplink: return LOCTEXT("SweepNoUplink", "No uplink");
	case Application::SweepResult::NoPower: return LOCTEXT("SweepNoPower", "No power");
	case Application::SweepResult::ArmStillTurning: return LOCTEXT("SweepTurning", "Sweeping...");
	case Application::SweepResult::NoPowerShard:
		return FText::Format(LOCTEXT("SweepNoShard", "{0} Power {0}|plural(one=Shard,other=Shards); you carry none"),
		                     FText::AsNumber(Domain::Sweep::PowerShardCost));
	}
	return FText();
}

TSharedRef<SFSPaymentDialog> SFSSweepPanel::Payment(const Domain::ResourceSet& Chosen, const TAttribute<int32>& CarriedShards,
                                                    const FText& PowerFrom, const TAttribute<bool>& CanPay,
                                                    const TAttribute<FText>& Note, const FSimpleDelegate& OnPay,
                                                    const FSimpleDelegate& OnCancel)
{
	UClass* Shard = FSItems::PowerShard();
	const FSlateBrush* ShardIcon = Shard ? FSResourceInfo::Icon(Domain::ResourceId{FSText::ToStd(Shard->GetPathName())}) : nullptr;
	TArray<FFSPaymentLine> Lines;
	Lines.Add(FFSPaymentLine{
		.Item = LOCTEXT("PayShards", "Power Shards"),
		.Icon = ShardIcon,
		.Cost = FText::AsNumber(Domain::Sweep::PowerShardCost),
		.Carried = CarriedShards,
		.Paid = TAttribute<bool>::CreateLambda([CarriedShards]() { return CarriedShards.Get(0) >= Domain::Sweep::PowerShardCost; }),
		.Short = TAttribute<bool>::CreateLambda([CarriedShards]() { return CarriedShards.Get(0) < Domain::Sweep::PowerShardCost; }),
	});
	Lines.Add(FFSPaymentLine{
		.Item = FText::Format(LOCTEXT("PaySweepPower", "Power, for {0} s"), FText::AsNumber(Domain::Sweep::ArmTurnSeconds)),
		.Cost = FText::Format(LOCTEXT("PaySweepPowerCost", "+{0} MW"), FText::AsNumber(AFSSurveyStation::SweepPowerMW)),
		.CarriedText = PowerFrom,
		.Paid = true,
	});
	TArray<FString> Names;
	for (const Domain::ResourceId& Resource : FSResourceInfo::SortedByName(Chosen))
	{
		Names.Add(FSResourceInfo::Name(Resource).ToString());
	}
	return SNew(SFSPaymentDialog)
		.Title(LOCTEXT("PaySweepTitle", "PAY TO SWEEP"))
		.Description(FText::Format(LOCTEXT("PaySweepWhat", "Sweeps the planet for {0}."), FText::FromString(FString::Join(Names, TEXT(", ")))))
		.CostHeading(LOCTEXT("PaySweepHeading", "ITEM"))
		.Lines(Lines)
		.Note(Note)
		.PayLabel(LOCTEXT("PaySweep", "Pay and sweep"))
		.CanPay(CanPay)
		.OnPay(OnPay)
		.OnCancel(OnCancel);
}

#undef LOCTEXT_NAMESPACE

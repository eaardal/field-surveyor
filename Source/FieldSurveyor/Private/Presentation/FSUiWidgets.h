#pragma once

#include "CoreMinimal.h"
#include "Presentation/FSUiStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

// The survey screens' small building blocks, in the CRT theme.
namespace FSUi
{
	inline TSharedRef<SWidget> Heading(const FText& Text)
	{
		return SNew(STextBlock).Text(Text).Font(FSUiStyle::HeadingFont()).ColorAndOpacity(FSUiStyle::Dim);
	}

	inline TSharedRef<SWidget> Button(const TAttribute<FText>& Text, FOnClicked OnClicked,
	                                  const TAttribute<bool>& Enabled = true)
	{
		return SNew(SButton)
			.ButtonStyle(&FSUiStyle::Button())
			.HAlign(HAlign_Center)
			.IsEnabled(Enabled)
			.OnClicked(OnClicked)
			[
				SNew(STextBlock).Text(Text).Font(FSUiStyle::Font(11, true)).ColorAndOpacity(FSUiStyle::Phosphor)
			];
	}

	// "Select all" and "Unselect all", above a list of toggles.
	inline TSharedRef<SWidget> SelectAllRow(TFunction<void()> SelectAll, TFunction<void()> UnselectAll)
	{
		auto Small = [](const FText& Text, TFunction<void()> Act)
		{
			return SNew(SButton)
				.ButtonStyle(&FSUiStyle::Button())
				.HAlign(HAlign_Center)
				.OnClicked_Lambda([Act]()
				{
					Act();
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text(Text).Font(FSUiStyle::Font(9, true)).ColorAndOpacity(FSUiStyle::Phosphor)
				];
		};
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 3.f, 0.f)
			[
				Small(NSLOCTEXT("FieldSurveyor", "SelectAll", "Select all"), SelectAll)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(3.f, 0.f, 0.f, 0.f)
			[
				Small(NSLOCTEXT("FieldSurveyor", "UnselectAll", "Unselect all"), UnselectAll)
			];
	}

	// A line of small text that wraps, for hints and reasons.
	inline TSharedRef<SWidget> Note(const TAttribute<FText>& Text, const TAttribute<FSlateColor>& Color = FSlateColor(FSUiStyle::Dim))
	{
		return SNew(STextBlock).Text(Text).Font(FSUiStyle::Font(9)).ColorAndOpacity(Color).AutoWrapText(true);
	}

	inline TSharedRef<SWidget> Toggle(const FText& Text, TFunction<bool()> IsOn, TFunction<void(bool)> Set)
	{
		return SNew(SCheckBox)
			.IsChecked_Lambda([IsOn]() { return IsOn() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Set](ECheckBoxState State) { Set(State == ECheckBoxState::Checked); })
			[
				SNew(STextBlock).Text(Text).Font(FSUiStyle::Font(10)).ColorAndOpacity(FSUiStyle::Phosphor)
			];
	}

	// A panel beside the map, scrolling when it runs long.
	inline TSharedRef<SWidget> SidePanel(float Width, const TSharedRef<SWidget>& Content)
	{
		return SNew(SBox)
			.WidthOverride(Width)
			[
				SNew(SBorder)
				.BorderImage(FSUiStyle::Fill())
				.BorderBackgroundColor(FSUiStyle::Panel)
				.Padding(14.f)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot()
					[
						Content
					]
				]
			];
	}

	// The screen's title, the map's controls, and a Close button.
	inline TSharedRef<SWidget> TitleBar(const FText& Title, FSimpleDelegate OnClose,
	                                    const FText& Controls = NSLOCTEXT("FieldSurveyor", "MapControls",
	                                                                      "Wheel to zoom, drag to pan, click to select."))
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(Title).Font(FSUiStyle::HeadingFont(16)).ColorAndOpacity(FSUiStyle::Phosphor)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 16.f, 0.f)
			[
				Note(Controls)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Button(NSLOCTEXT("FieldSurveyor", "Close", "Close"), FOnClicked::CreateLambda([OnClose]()
				{
					OnClose.ExecuteIfBound();
					return FReply::Handled();
				}))
			];
	}

	inline constexpr float FilterPanelWidth = 270.f;
	inline constexpr float InfoPanelWidth = 310.f;
}

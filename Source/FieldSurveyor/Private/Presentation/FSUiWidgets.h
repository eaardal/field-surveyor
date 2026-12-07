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
	inline TSharedRef<SWidget> TitleBar(const FText& Title, FSimpleDelegate OnClose)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(Title).Font(FSUiStyle::HeadingFont(16)).ColorAndOpacity(FSUiStyle::Phosphor)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 16.f, 0.f)
			[
				Note(NSLOCTEXT("FieldSurveyor", "MapControls", "Wheel to zoom, drag to pan, click to select."))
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

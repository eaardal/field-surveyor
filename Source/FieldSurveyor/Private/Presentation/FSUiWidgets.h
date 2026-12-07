#pragma once

#include "CoreMinimal.h"
#include "Presentation/FSUiStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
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
}

#pragma once

#include "CoreMinimal.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"

// The CRT theme: green phosphor on a near-black screen, every colour, size and font the survey
// screens use, in one place.
namespace FSUiStyle
{
	inline FLinearColor Srgb(uint8 R, uint8 G, uint8 B, float Alpha = 1.f)
	{
		FLinearColor Color = FLinearColor::FromSRGBColor(FColor(R, G, B));
		Color.A = Alpha;
		return Color;
	}

	// Tokens
	inline const FLinearColor Screen = Srgb(0x03, 0x0E, 0x08, 0.98f);   // the tube, unlit
	inline const FLinearColor Phosphor = Srgb(0x6B, 0xFF, 0x9A);         // lit text and lines
	inline const FLinearColor Dim = Srgb(0x3E, 0xB8, 0x6A);              // secondary text
	inline const FLinearColor Faint = Srgb(0x6B, 0xFF, 0x9A, 0.18f);     // grid lines, outlines at rest
	inline const FLinearColor Panel = Srgb(0x06, 0x1C, 0x10, 0.96f);     // side panels
	inline const FLinearColor Hover = Srgb(0x0F, 0x3A, 0x22);            // a button under the cursor
	inline const FLinearColor Warning = Srgb(0xFF, 0xC2, 0x4A);          // amber: something is missing
	inline const FLinearColor Danger = Srgb(0xFF, 0x6B, 0x6B);
	inline const FLinearColor Selection = Srgb(0xC8, 0xFF, 0xDA);        // the selected tile or node
	// Uncharted tiles: the dark grid over a darkened map.
	inline const FLinearColor Uncharted = Srgb(0x02, 0x0A, 0x05, 0.92f);
	// Scanlines and the tube's dark edge.
	inline const FLinearColor Scanline(0.f, 0.f, 0.f, 0.22f);
	inline const FLinearColor Vignette(0.f, 0.f, 0.f, 0.55f);
	// Behind a dialog: the screen, dimmed.
	inline const FLinearColor Backdrop(0.f, 0.f, 0.f, 0.62f);

	// Purity, on markers and in counts.
	inline const FLinearColor Impure = Srgb(0xFF, 0x8A, 0x5C);
	inline const FLinearColor Normal = Srgb(0xFF, 0xE0, 0x6B);
	inline const FLinearColor Pure = Srgb(0x6B, 0xFF, 0x9A);
	// Finds (Power Slugs, Somersloops, Mercer Spheres, crash sites), which have no purity.
	inline const FLinearColor Find = Srgb(0x7A, 0xD6, 0xFF);

	inline constexpr float Corner = 2.f;

	inline const FSlateBrush* Fill() { return FCoreStyle::Get().GetBrush("WhiteBrush"); }

	inline FSlateFontInfo Font(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	// Headings: spaced-out capitals, like the lettering on an old instrument panel.
	inline FSlateFontInfo HeadingFont(int32 Size = 11)
	{
		FSlateFontInfo Info = Font(Size, true);
		Info.LetterSpacing = 200;
		return Info;
	}

	// Flat, outlined buttons in phosphor green.
	inline const FButtonStyle& Button()
	{
		static const FButtonStyle Style = []()
		{
			FButtonStyle Made = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
			const FSlateBrush* White = Fill();
			FSlateBrush AtRest = *White;
			AtRest.TintColor = FSlateColor(Panel);
			AtRest.DrawAs = ESlateBrushDrawType::RoundedBox;
			AtRest.OutlineSettings = FSlateBrushOutlineSettings(Corner, FSlateColor(Faint), 1.f);
			FSlateBrush UnderCursor = AtRest;
			UnderCursor.TintColor = FSlateColor(Hover);
			UnderCursor.OutlineSettings = FSlateBrushOutlineSettings(Corner, FSlateColor(Phosphor), 1.f);
			FSlateBrush PressedDown = UnderCursor;
			PressedDown.TintColor = FSlateColor(Faint);
			FSlateBrush Unavailable = AtRest;
			Unavailable.TintColor = FSlateColor(Srgb(0x04, 0x12, 0x0A, 0.9f));
			Made.SetNormal(AtRest).SetHovered(UnderCursor).SetPressed(PressedDown).SetDisabled(Unavailable);
			Made.SetNormalPadding(FMargin(10.f, 5.f)).SetPressedPadding(FMargin(10.f, 6.f, 10.f, 4.f));
			return Made;
		}();
		return Style;
	}

	// A dialog's panel: the side panels' green-black, outlined in lit phosphor.
	inline const FSlateBrush& DialogBrush()
	{
		static const FSlateBrush Brush = []()
		{
			FSlateBrush Made = *Fill();
			Made.TintColor = FSlateColor(Srgb(0x05, 0x18, 0x0D));
			Made.DrawAs = ESlateBrushDrawType::RoundedBox;
			Made.OutlineSettings = FSlateBrushOutlineSettings(Corner * 2.f, FSlateColor(Phosphor), 1.5f);
			return Made;
		}();
		return Brush;
	}

	inline const FCheckBoxStyle& CheckBox()
	{
		static const FCheckBoxStyle Style = FCoreStyle::Get().GetWidgetStyle<FCheckBoxStyle>("Checkbox");
		return Style;
	}
}

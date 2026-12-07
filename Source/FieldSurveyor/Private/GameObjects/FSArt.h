#pragma once

#include "CoreMinimal.h"
#include "UObject/UObjectGlobals.h"

// Loads an art asset (the mod's own, or one of the game's or the engine's) and keeps it loaded
// for the rest of the game.
//
// Class defaults are made at startup, and in the cooked game that puts them in the garbage
// collector's disregard pool, whose references it never follows: an asset only a class default
// points at would be freed by the first collection (CLAUDE.md; Field Architect's FAArt).
namespace FSArt
{
	template <typename T>
	T* Load(const TCHAR* Path)
	{
		T* Asset = LoadObject<T>(nullptr, Path);
		if (Asset)
		{
			Asset->AddToRoot();
		}
		return Asset;
	}
}

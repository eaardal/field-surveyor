#include "Presentation/FSMapImage.h"

#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "GameObjects/FSArt.h"

using namespace FieldSurveyor;

namespace
{
	constexpr int32 SlicesPerSide = 2;
	constexpr int32 TilesPerSlice = Domain::GridSize / SlicesPerSide;
	constexpr float SlicePixels = 2048.f;

	// The game's slices are named Map_A-B; A is taken as the column (west to east) and B as the
	// row (north to south). To check in the game: if the map shows its quarters swapped across
	// the diagonal, swap the two here.
	FString SlicePath(int32 SliceColumn, int32 SliceRow)
	{
		const FString Name = FString::Printf(TEXT("Map_%d-%d"), SliceColumn, SliceRow);
		return FString::Printf(TEXT("/Game/FactoryGame/Interface/UI/Assets/MapTest/SlicedMap/%s.%s"), *Name, *Name);
	}

	struct FTileBrushes
	{
		TArray<TSharedPtr<FSlateBrush>> Brushes;

		FTileBrushes()
		{
			Brushes.SetNum(Domain::TileCount);
			for (int32 SliceRow = 0; SliceRow < SlicesPerSide; ++SliceRow)
			{
				for (int32 SliceColumn = 0; SliceColumn < SlicesPerSide; ++SliceColumn)
				{
					UTexture2D* Slice = FSArt::Load<UTexture2D>(*SlicePath(SliceColumn, SliceRow));
					if (!Slice)
					{
						continue;
					}
					for (int32 Row = 0; Row < TilesPerSlice; ++Row)
					{
						for (int32 Column = 0; Column < TilesPerSlice; ++Column)
						{
							const std::optional<Domain::Tile> Tile =
								Domain::Tile::At(SliceColumn * TilesPerSlice + Column, SliceRow * TilesPerSlice + Row);
							TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateImageBrush>(Slice, FVector2D(SlicePixels, SlicePixels));
							const float Step = 1.f / TilesPerSlice;
							Brush->SetUVRegion(FBox2f(FVector2f(Column * Step, Row * Step), FVector2f((Column + 1) * Step, (Row + 1) * Step)));
							Brushes[Tile->Index()] = Brush;
						}
					}
				}
			}
		}
	};
}

namespace FSMapImage
{
	const FSlateBrush* TileBrush(Domain::Tile Tile)
	{
		static const FTileBrushes Loaded;
		return Loaded.Brushes[Tile.Index()].Get();
	}
}

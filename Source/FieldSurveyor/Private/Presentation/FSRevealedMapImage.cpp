#include "Presentation/FSRevealedMapImage.h"

#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "Presentation/FSUiStyle.h"
#include "Rendering/Texture2DResource.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

using namespace FieldSurveyor;

namespace
{
	// The fog's colour: the uncharted tiles' dark green-black.
	const FColor FogColour = FSUiStyle::Uncharted.ToFColor(true);
}

void FFSRevealedMapImage::Update(const Domain::RevealedMap& Map)
{
	if (Map.Resolution <= 0)
	{
		return;
	}
	Drawn.SetNumUninitialized(Map.Resolution * Map.Resolution);
	for (int32 Index = 0; Index < Drawn.Num(); ++Index)
	{
		Drawn[Index] = FColor(FogColour.R, FogColour.G, FogColour.B, 255 - Map.Revealed[Index]);
	}

	if (!Texture.IsValid() || Resolution != Map.Resolution)
	{
		Resolution = Map.Resolution;
		// A name of its own: a second map open at once (the tablet's glass and the map it opens) would
		// otherwise replace this one's texture while it is still drawn.
		const FName Name = MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("FSRevealedMap"));
		UTexture2D* Made = UTexture2D::CreateTransient(Resolution, Resolution, PF_B8G8R8A8, Name);
		if (!Made)
		{
			return;
		}
		Made->Filter = TF_Bilinear;
		Made->SRGB = true;
		FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
		FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Drawn.GetData(), Drawn.Num() * sizeof(FColor));
		Mip.BulkData.Unlock();
		Made->UpdateResource();
		Texture.Reset(Made);

		const float Step = 1.f / Domain::GridSize;
		Brushes.SetNum(Domain::TileCount);
		for (int32 Index = 0; Index < Domain::TileCount; ++Index)
		{
			const Domain::Tile Tile = *Domain::Tile::FromIndex(Index);
			TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateImageBrush>(Made, FVector2D(Resolution, Resolution));
			Brush->SetUVRegion(FBox2f(FVector2f(Tile.Column() * Step, Tile.Row() * Step),
			                          FVector2f((Tile.Column() + 1) * Step, (Tile.Row() + 1) * Step)));
			Brushes[Index] = Brush;
		}
		return;
	}

	// The texture stays; its pixels change. The render thread copies them later, from a copy of
	// its own, freed when done.
	auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Resolution, Resolution);
	auto* Copy = new TArray<FColor>(Drawn);
	Texture->UpdateTextureRegions(0, 1, Region, Resolution * sizeof(FColor), sizeof(FColor),
	                              reinterpret_cast<uint8*>(Copy->GetData()),
	                              [Copy](uint8*, const FUpdateTextureRegion2D* Done)
	                              {
		                              delete Copy;
		                              delete Done;
	                              });
}

const FSlateBrush* FFSRevealedMapImage::TileBrush(Domain::Tile Tile) const
{
	return Brushes.IsValidIndex(Tile.Index()) ? Brushes[Tile.Index()].Get() : nullptr;
}

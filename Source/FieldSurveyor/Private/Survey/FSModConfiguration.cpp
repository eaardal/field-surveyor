#include "Survey/FSModConfiguration.h"

#include "Configuration/ConfigManager.h"
#include "Configuration/Properties/ConfigPropertyInteger.h"
#include "Configuration/Properties/ConfigPropertySection.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

const TCHAR* const UFSModConfiguration::TilePriceKey = TEXT("TilePrice");

UFSModConfiguration::UFSModConfiguration()
{
	ConfigId.ModReference = TEXT("FieldSurveyor");
	DisplayName = LOCTEXT("ConfigName", "Field Surveyor");
	Description = LOCTEXT("ConfigDescription", "Settings for the Survey Station.");

	RootSection = CreateDefaultSubobject<UConfigPropertySection>(TEXT("RootSection"));
	UConfigPropertyInteger* Price = CreateDefaultSubobject<UConfigPropertyInteger>(TEXT("TilePrice"));
	Price->DisplayName = LOCTEXT("TilePriceName", "Most coupons a tile costs");
	Price->Tooltip = LOCTEXT("TilePriceTooltip",
	                         "Charting the first tile of the Survey Map costs 1 FICSIT Coupon, the second 2, and so on up "
	                         "to this, which every later tile costs: 170 for all 36 tiles at 5. 0 charts for free. "
	                         "In multiplayer, the host's setting counts.");
	Price->DefaultValue = DefaultTilePrice;
	Price->Value = DefaultTilePrice;
	RootSection->SectionProperties.Add(TilePriceKey, Price);
}

int32 UFSModConfiguration::TilePrice(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const UConfigManager* Configs = GameInstance ? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	if (!Configs)
	{
		return DefaultTilePrice;
	}
	FConfigId Id;
	Id.ModReference = TEXT("FieldSurveyor");
	const UConfigPropertySection* Root = Configs->GetConfigurationRootSection(Id);
	const UConfigPropertyInteger* Price =
		Root ? Cast<UConfigPropertyInteger>(Root->SectionProperties.FindRef(TilePriceKey)) : nullptr;
	return Price ? FMath::Max(0, Price->Value) : DefaultTilePrice;
}

#undef LOCTEXT_NAMESPACE

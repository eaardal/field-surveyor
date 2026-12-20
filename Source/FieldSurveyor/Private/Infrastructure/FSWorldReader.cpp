#include "Infrastructure/FSWorldReader.h"

#include "Buildables/FGBuildableGeneratorGeoThermal.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableSpaceElevator.h"
#include "FGResourceSettings.h"
#include "FGMapFunctionLibrary.h"
#include "FGMapManager.h"
#include "FGRecipe.h"
#include "FGRecipeManager.h"
#include "FGResourceNodeGeyser.h"
#include "FGInventoryComponent.h"
#include "FGScannableSubsystem.h"
#include "Resources/FGPowerShardDescriptor.h"
#include "Buildables/FGBuildableResourceExtractorBase.h"
#include "FGWorldScannableData.h"
#include "FGUnlockSubsystem.h"
#include "Infrastructure/FSText.h"
#include "Resources/FGResourceDeposit.h"
#include "Resources/FGResourceDescriptor.h"
#include "Resources/FGResourceDescriptorGeyser.h"
#include "Resources/FGResourceNodeFrackingCore.h"
#include "Resources/FGResourceNodeFrackingSatellite.h"

#include "Domain/Scannable.h"

#include "EngineUtils.h"

#include <algorithm>
#include <map>

using namespace FieldSurveyor;

namespace
{
	// Once the player can build these, wells and geysers are worth finding.
	const TCHAR* const PressurizerRecipe = TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_FrackingSmasher.Recipe_FrackingSmasher_C");
	const TCHAR* const GeothermalRecipe = TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_GeneratorGeoThermal.Recipe_GeneratorGeoThermal_C");

	bool CanBuild(AFGRecipeManager* Recipes, const TCHAR* Path)
	{
		UClass* Recipe = Recipes ? LoadClass<UFGRecipe>(nullptr, Path) : nullptr;
		return Recipe && Recipes->IsRecipeAvailable(Recipe);
	}
}

// The world map as community map tools have measured it for 1.0: about 7.5 km each way.
const Domain::WorldBounds FFSWorldReader::DefaultMapBounds{
	.Min = {-324698.832031, -375000.0},
	.Max = {425301.832031, 375000.0},
};

std::vector<Domain::Node> FFSWorldReader::Nodes(const UWorld* World)
{
	std::vector<Domain::Node> Nodes;
	if (!World)
	{
		return Nodes;
	}
	// Wells by their core, so satellites can join them whatever the order.
	std::map<const AFGResourceNodeFrackingCore*, size_t> Wells;
	TArray<const AFGResourceNodeFrackingSatellite*> Satellites;

	for (TActorIterator<AFGResourceNodeBase> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const AFGResourceNodeBase* Base = *It;
		const TSubclassOf<UFGResourceDescriptor> Resource = ResourceOf(Base);
		if (!Resource || Base->IsA<AFGResourceDeposit>() || Base->GetResourceNodeType() == EResourceNodeType::Deposit)
		{
			continue;
		}
		if (const AFGResourceNodeFrackingSatellite* Satellite = Cast<AFGResourceNodeFrackingSatellite>(Base))
		{
			Satellites.Add(Satellite);
			continue;
		}

		Domain::Node Node{.Id = IdOf(Base), .Resource = IdOf(Resource), .Location = PointOf(Base->GetActorLocation()),
		                  .Claimed = IsClaimed(Base)};
		if (const AFGResourceNodeFrackingCore* Core = Cast<AFGResourceNodeFrackingCore>(Base))
		{
			Node.Kind = Domain::NodeKind::ResourceWell;
			Wells.emplace(Core, Nodes.size());
		}
		else
		{
			const bool bGeyser = Base->IsA<AFGResourceNodeGeyser>() || Resource->IsChildOf(UFGResourceDescriptorGeyser::StaticClass())
				|| Base->GetResourceNodeType() == EResourceNodeType::Geyser;
			Node.Kind = bGeyser ? Domain::NodeKind::Geyser : Domain::NodeKind::ResourceNode;
			if (const AFGResourceNode* Plain = Cast<AFGResourceNode>(Base))
			{
				Node.Purity = PurityOf(Plain->GetResourcePurity());
			}
		}
		Nodes.push_back(std::move(Node));
	}

	for (const AFGResourceNodeFrackingSatellite* Satellite : Satellites)
	{
		const AFGResourceNodeFrackingCore* Core = const_cast<AFGResourceNodeFrackingSatellite*>(Satellite)->GetCore().Get();
		const auto Well = Wells.find(Core);
		if (Well == Wells.end())
		{
			continue;
		}
		Nodes[Well->second].Satellites.push_back(Domain::WellSatellite{
			.Id = IdOf(Satellite),
			.Purity = PurityOf(Satellite->GetResourcePurity()),
			.Location = PointOf(Satellite->GetActorLocation()),
			.Claimed = IsClaimed(Satellite),
		});
	}

	for (Domain::Node& Node : Nodes)
	{
		std::ranges::sort(Node.Satellites, {}, &Domain::WellSatellite::Id);
	}
	std::ranges::sort(Nodes, {}, &Domain::Node::Id);
	return Nodes;
}

namespace
{
	struct FFindClass
	{
		// The pickup's Blueprint class, or one it derives from.
		const TCHAR* ClassName;
		Domain::NodeKind Kind;
		const TCHAR* Item;
	};

	const FFindClass FindClasses[] = {
		{TEXT("BP_Crystal_C"), Domain::NodeKind::PowerSlug,
		 TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal.Desc_Crystal_C")},
		{TEXT("BP_Crystal_mk2_C"), Domain::NodeKind::PowerSlug,
		 TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk2.Desc_Crystal_mk2_C")},
		{TEXT("BP_Crystal_mk3_C"), Domain::NodeKind::PowerSlug,
		 TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk3.Desc_Crystal_mk3_C")},
		{TEXT("BP_WAT1_C"), Domain::NodeKind::Somersloop, TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C")},
		{TEXT("BP_WAT2_C"), Domain::NodeKind::MercerSphere, TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT2.Desc_WAT2_C")},
	};
	// A crash site's find: the Hard Drive its drop pod holds.
	const TCHAR* const HardDrive = TEXT("/Game/FactoryGame/Resource/Environment/CrashSites/Desc_HardDrive.Desc_HardDrive_C");

	const FFindClass* FindClassOf(const UClass* Class)
	{
		for (const UClass* Each = Class; Each; Each = Each->GetSuperClass())
		{
			const FName Name = Each->GetFName();
			for (const FFindClass& Find : FindClasses)
			{
				if (Name == Find.ClassName)
				{
					return &Find;
				}
			}
		}
		return nullptr;
	}

	// The game's: one per world. Not AFGScannableSubsystem::Get, a stub in the editor.
	const AFGScannableSubsystem* ScannablesOf(const UWorld* World)
	{
		for (TActorIterator<AFGScannableSubsystem> It(const_cast<UWorld*>(World)); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}
}

std::optional<FFSFind> FFSWorldReader::FindOf(const FWorldScannableData& Entry, bool bCrashSite)
{
	const FFindClass* Pickup = bCrashSite ? nullptr : FindClassOf(Entry.ActorClass.Get());
	if (!bCrashSite && !Pickup)
	{
		return std::nullopt;
	}
	FString Path = Entry.Actor.ToSoftObjectPath().ToString();
	if (Path.IsEmpty())
	{
		Path = Entry.ActorGuid.ToString();
	}
	FFSFind Find;
	Find.Node.Id = Domain::NodeId{FSText::ToStd(Path)};
	Find.Node.Resource = Domain::ResourceId{FSText::ToStd(bCrashSite ? HardDrive : Pickup->Item)};
	Find.Node.Kind = bCrashSite ? Domain::NodeKind::CrashSite : Pickup->Kind;
	Find.Node.Location = PointOf(Entry.ActorLocation);
	Find.Guid = Entry.ActorGuid;
	Find.bCrashSite = bCrashSite;
	return Find;
}

std::vector<FFSFind> FFSWorldReader::Finds(const UWorld* World)
{
	std::vector<FFSFind> Found;
	const AFGScannableSubsystem* Scannables = World ? ScannablesOf(World) : nullptr;
	if (!Scannables)
	{
		return Found;
	}
	for (const FWorldScannableData& Entry : Scannables->GetAvailableItemPickups())
	{
		if (std::optional<FFSFind> Find = FindOf(Entry, false))
		{
			Found.push_back(std::move(*Find));
		}
	}
	for (const FWorldScannableData& Entry : Scannables->GetAvailableDropPods())
	{
		if (std::optional<FFSFind> Find = FindOf(Entry, true))
		{
			Found.push_back(std::move(*Find));
		}
	}
	std::ranges::sort(Found, {}, [](const FFSFind& Find) { return Find.Node.Id; });
	const std::vector<bool> Gone = Taken(World, Found);
	for (size_t Index = 0; Index < Found.size(); ++Index)
	{
		Found[Index].Node.Claimed = Gone[Index];
	}
	return Found;
}

std::vector<bool> FFSWorldReader::Taken(const UWorld* World, const std::vector<FFSFind>& Finds)
{
	std::vector<bool> Gone(Finds.size(), false);
	const AFGScannableSubsystem* Scannables = World ? ScannablesOf(World) : nullptr;
	if (!Scannables)
	{
		return Gone;
	}
	for (size_t Index = 0; Index < Finds.size(); ++Index)
	{
		const FFSFind& Find = Finds[Index];
		Gone[Index] = Find.bCrashSite ? Scannables->mLootedDropPods.Contains(Find.Guid)
		                              : Scannables->mDestroyedPickups.Contains(Find.Guid);
	}
	return Gone;
}

int32 FFSWorldReader::ScannableCount(const UWorld* World)
{
	const AFGScannableSubsystem* Scannables = World ? ScannablesOf(World) : nullptr;
	return Scannables ? Scannables->GetAvailableItemPickups().Num() + Scannables->GetAvailableDropPods().Num() : 0;
}

FString FFSWorldReader::PickupClassesText(const UWorld* World, int32 Most)
{
	const AFGScannableSubsystem* Scannables = World ? ScannablesOf(World) : nullptr;
	if (!Scannables)
	{
		return FString();
	}
	TMap<FName, int32> Counts;
	for (const FWorldScannableData& Entry : Scannables->GetAvailableItemPickups())
	{
		++Counts.FindOrAdd(Entry.ActorClass ? Entry.ActorClass->GetFName() : FName(TEXT("None")));
	}
	Counts.ValueSort([](int32 A, int32 B) { return A > B; });
	TArray<FString> Parts;
	for (const TPair<FName, int32>& Each : Counts)
	{
		if (Parts.Num() >= Most)
		{
			break;
		}
		Parts.Add(FString::Printf(TEXT("%s %d"), *Each.Key.ToString(), Each.Value));
	}
	return FString::Join(Parts, TEXT(", "));
}

std::optional<Domain::WorldPoint> FFSWorldReader::Uplink(const UWorld* World)
{
	if (!World)
	{
		return std::nullopt;
	}
	for (TActorIterator<AFGBuildableSpaceElevator> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (IsValid(*It))
		{
			return PointOf(It->GetActorLocation());
		}
	}
	return std::nullopt;
}

Domain::WorldBounds FFSWorldReader::MapBounds(UWorld* World)
{
	FVector2D Min(ForceInitToZero);
	FVector2D Max(ForceInitToZero);
	if (World)
	{
		UFGMapFunctionLibrary::GetWorldBounds(World, Min, Max);
	}
	if (Max.X > Min.X && Max.Y > Min.Y)
	{
		return Domain::WorldBounds{.Min = {Min.X, Min.Y}, .Max = {Max.X, Max.Y}};
	}
	return DefaultMapBounds;
}

Domain::ResourceSet FFSWorldReader::Scannable(UWorld* World, const std::vector<Domain::Node>& Nodes,
                                              const std::vector<Domain::Node>& Finds, const Domain::ResearchDone& Research)
{
	Domain::ResourceSet ScannerList;
	if (AFGUnlockSubsystem* Unlocks = World ? AFGUnlockSubsystem::Get(World) : nullptr)
	{
		for (const FScannableResourcePair& Pair : Unlocks->GetScannableResourcePairs())
		{
			if (Pair.ResourceDescriptor)
			{
				ScannerList.insert(IdOf(Pair.ResourceDescriptor));
			}
		}
	}
	AFGRecipeManager* Recipes = World ? AFGRecipeManager::Get(World) : nullptr;
	const Domain::ResourceSet WithNodes = Domain::ScannableResources(
		ScannerList, Nodes, CanBuild(Recipes, PressurizerRecipe), CanBuild(Recipes, GeothermalRecipe), Research);
	return Domain::ScannableResources(WithNodes, Finds, false, false, Research);
}

Domain::ResourceId FFSWorldReader::IdOf(const UClass* Resource)
{
	return Domain::ResourceId{Resource ? FSText::ToStd(Resource->GetPathName()) : std::string()};
}

UClass* FFSWorldReader::ResourceClassOf(const Domain::ResourceId& Id)
{
	if (Id.IsEmpty())
	{
		return nullptr;
	}
	const FString Path = FSText::From(Id.Value());
	if (UClass* Found = FindObject<UClass>(nullptr, *Path))
	{
		return Found;
	}
	return LoadClass<UObject>(nullptr, *Path);
}

Domain::NodeId FFSWorldReader::IdOf(const AActor* Node)
{
	return Domain::NodeId{Node ? FSText::ToStd(Node->GetPathName()) : std::string()};
}

Domain::Purity FFSWorldReader::PurityOf(EResourcePurity Purity)
{
	switch (Purity)
	{
	case RP_Inpure: return Domain::Purity::Impure;
	case RP_Pure: return Domain::Purity::Pure;
	default: return Domain::Purity::Normal;
	}
}

std::vector<Domain::NodeId> FFSWorldReader::ShownOnGameMap(const UWorld* World)
{
	std::vector<Domain::NodeId> Shown;
	if (!World)
	{
		return Shown;
	}
	for (TActorIterator<AFGResourceNodeBase> It(const_cast<UWorld*>(World)); It; ++It)
	{
		// The fields the game counts its map's reveals in: this machine's scanner pings, and the
		// Radar Towers' (replicated).
		const AFGResourceNodeBase* Base = *It;
		if (Base->mLocalMapReveals <= 0 && Base->mServerMapReveals <= 0)
		{
			continue;
		}
		if (const AFGResourceNodeFrackingSatellite* Satellite = Cast<AFGResourceNodeFrackingSatellite>(Base))
		{
			const AFGResourceNodeFrackingCore* Core = const_cast<AFGResourceNodeFrackingSatellite*>(Satellite)->GetCore().Get();
			if (Core)
			{
				Shown.push_back(IdOf(Core));
			}
			continue;
		}
		Shown.push_back(IdOf(Base));
	}
	return Shown;
}

bool FFSWorldReader::IsClaimed(const AFGResourceNodeBase* Node)
{
	if (!Node)
	{
		return false;
	}
	if (const AFGResourceNodeFrackingCore* Core = Cast<AFGResourceNodeFrackingCore>(Node))
	{
		if (const_cast<AFGResourceNodeFrackingCore*>(Core)->GetActivator().IsValid())
		{
			return true;
		}
	}
	// The field, not IsOccupied(): the editor's FactoryGame code is a stub.
	return Node->mIsOccupied;
}

TSubclassOf<UFGResourceDescriptor> FFSWorldReader::ResourceOf(const AFGResourceNodeBase* Node)
{
	// The fields, not GetResourceClass(): the editor's FactoryGame code is a stub. The override is
	// the randomised-nodes game mode's.
	return Node->mResourceClassOverride ? Node->mResourceClassOverride : Node->mResourceClass;
}

namespace
{
	struct FExtractorClass
	{
		const TCHAR* Path;
		Domain::ExtractorFits Fits;
	};

	const FExtractorClass ExtractorClasses[] = {
		{TEXT("/Game/FactoryGame/Buildable/Factory/MinerMK1/Build_MinerMk1.Build_MinerMk1_C"), Domain::ExtractorFits::SolidNode},
		{TEXT("/Game/FactoryGame/Buildable/Factory/MinerMk2/Build_MinerMk2.Build_MinerMk2_C"), Domain::ExtractorFits::SolidNode},
		{TEXT("/Game/FactoryGame/Buildable/Factory/MinerMk3/Build_MinerMk3.Build_MinerMk3_C"), Domain::ExtractorFits::SolidNode},
		{TEXT("/Game/FactoryGame/Buildable/Factory/OilPump/Build_OilPump.Build_OilPump_C"), Domain::ExtractorFits::FluidNode},
		{TEXT("/Game/FactoryGame/Buildable/Factory/FrackingExtractor/Build_FrackingExtractor.Build_FrackingExtractor_C"),
		 Domain::ExtractorFits::WellSatellite},
	};
	const TCHAR* const GeothermalClass =
		TEXT("/Game/FactoryGame/Buildable/Factory/GeneratorGeoThermal/Build_GeneratorGeoThermal.Build_GeneratorGeoThermal_C");

	// The game's fluids count in litres: a thousand to the cubic metre.
	constexpr double LitresPerCubicMetre = 1000.0;

}

std::string FFSWorldReader::BuildingName(const UClass* Buildable)
{
	const AFGBuildable* Defaults = Buildable ? Cast<AFGBuildable>(Buildable->GetDefaultObject()) : nullptr;
	if (!Defaults)
	{
		return std::string();
	}
	const FString Name = Defaults->mDisplayName.ToString();
	return FSText::ToStd(Name.IsEmpty() ? Buildable->GetName() : Name);
}

Domain::ExtractorReading FFSWorldReader::ReadingOf(const AFGBuildableFactory* Factory)
{
	Domain::ExtractorReading Reading;
	Reading.Clock = Factory->GetCurrentPotential();
	Reading.ProductionBoost = Factory->GetCurrentProductionBoost();
	Reading.TakesSomersloops = Factory->CanChangeProductionBoost();
	const UFGInventoryComponent* Slots = Factory->GetPotentialInventory();
	if (!Slots)
	{
		return Reading;
	}
	for (const FInventoryStack& Stack : Slots->mInventoryStacks)
	{
		const UClass* Item = Stack.Item.GetItemClass();
		const UFGPowerShardDescriptor* Shard = Item && Stack.NumItems > 0 ? Cast<UFGPowerShardDescriptor>(Item->GetDefaultObject()) : nullptr;
		if (!Shard)
		{
			continue;
		}
		const bool bSomersloop = Shard->mPowerShardType == EPowerShardType::PST_ProductionBoost
			|| Item->GetName().StartsWith(TEXT("Desc_WAT1"));
		(bSomersloop ? Reading.Somersloops : Reading.PowerShards) += Stack.NumItems;
	}
	return Reading;
}

std::vector<FFSExtractorRead> FFSWorldReader::ExtractorsBuilt(const UWorld* World)
{
	std::vector<FFSExtractorRead> Built;
	if (!World)
	{
		return Built;
	}
	std::map<const AActor*, size_t> ByNode;
	auto Add = [&](const AFGBuildableFactory* Factory, const AActor* Node)
	{
		if (Node && !ByNode.contains(Node))
		{
			ByNode.emplace(Node, Built.size());
			Built.push_back(FFSExtractorRead{.Node = IdOf(Node), .Building = Factory->GetClass(), .Reading = ReadingOf(Factory)});
		}
	};
	// The satellites' extractors, by their well's core.
	std::map<const AActor*, int> OnSatellites;
	for (TActorIterator<AFGBuildableResourceExtractorBase> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const AActor* Node = It->GetExtractableResourceActor();
		if (AFGResourceNodeFrackingSatellite* Satellite = Cast<AFGResourceNodeFrackingSatellite>(const_cast<AActor*>(Node)))
		{
			if (const AActor* Core = Satellite->GetCore().Get())
			{
				++OnSatellites[Core];
			}
			continue;
		}
		Add(*It, Node);
	}
	for (TActorIterator<AFGBuildableGeneratorGeoThermal> It(const_cast<UWorld*>(World)); It; ++It)
	{
		Add(*It, It->mExtractableResource);
	}
	for (const auto& [Core, Count] : OnSatellites)
	{
		if (const auto Found = ByNode.find(Core); Found != ByNode.end())
		{
			Built[Found->second].Reading.SatelliteExtractors = Count;
		}
	}
	std::ranges::sort(Built, {}, &FFSExtractorRead::Node);
	return Built;
}

std::vector<Domain::Extractor> FFSWorldReader::Extractors()
{
	std::vector<Domain::Extractor> Found;
	for (const FExtractorClass& Each : ExtractorClasses)
	{
		const UClass* Buildable = LoadClass<AFGBuildableResourceExtractor>(nullptr, Each.Path);
		const AFGBuildableResourceExtractor* Cdo = Buildable ? Buildable->GetDefaultObject<AFGBuildableResourceExtractor>() : nullptr;
		if (!Cdo || Cdo->GetDefaultExtractCycleTime() <= 0.f || Cdo->GetNumExtractedItemsPerCycle() <= 0)
		{
			continue;
		}
		const bool bFluid = Each.Fits != Domain::ExtractorFits::SolidNode;
		const double PerMinute = Cdo->GetNumExtractedItemsPerCycle() * 60.0 / Cdo->GetDefaultExtractCycleTime()
		                         / (bFluid ? LitresPerCubicMetre : 1.0);
		Found.push_back(Domain::Extractor{.Name = BuildingName(Buildable), .NormalLow = PerMinute, .NormalHigh = PerMinute,
		                                  .Fits = Each.Fits});
	}
	if (const UClass* Geothermal = LoadClass<AFGBuildableGeneratorGeoThermal>(nullptr, GeothermalClass))
	{
		const AFGBuildableGeneratorGeoThermal* Cdo = Geothermal->GetDefaultObject<AFGBuildableGeneratorGeoThermal>();
		if (Cdo->mVariablePowerProductionFactor > 0.f || Cdo->mVariablePowerProductionConstant > 0.f)
		{
			Found.push_back(Domain::Extractor{
				.Name = BuildingName(Geothermal),
				.NormalLow = Cdo->mVariablePowerProductionConstant,
				.NormalHigh = Cdo->mVariablePowerProductionConstant + Cdo->mVariablePowerProductionFactor,
				.Fits = Domain::ExtractorFits::Geyser,
				.Overclockable = false,
			});
		}
	}
	return Found;
}

Domain::PurityMultipliers FFSWorldReader::PurityMultipliers()
{
	const UFGResourceSettings* Settings = UFGResourceSettings::Get();
	const TArray<float>* Multipliers = Settings ? &Settings->mPurityMultiplier : nullptr;
	if (!Multipliers || Multipliers->Num() < 3 || (*Multipliers)[0] <= 0.f || (*Multipliers)[1] <= 0.f || (*Multipliers)[2] <= 0.f)
	{
		return Domain::PurityMultipliers{};
	}
	// RP_Inpure, RP_Normal, RP_Pure.
	return Domain::PurityMultipliers{.Impure = (*Multipliers)[RP_Inpure], .Normal = (*Multipliers)[RP_Normal],
	                                 .Pure = (*Multipliers)[RP_Pure]};
}

bool FFSWorldReader::IsFluid(const Domain::ResourceId& Resource)
{
	UClass* Class = ResourceClassOf(Resource);
	if (!Class || !Class->IsChildOf(UFGItemDescriptor::StaticClass()))
	{
		return false;
	}
	const EResourceForm Form = UFGItemDescriptor::GetForm(TSubclassOf<UFGItemDescriptor>(Class));
	return Form == EResourceForm::RF_LIQUID || Form == EResourceForm::RF_GAS;
}

const TArray<uint8>* FFSWorldReader::FogOfWar(UWorld* World)
{
	const AFGMapManager* Manager = World ? AFGMapManager::Get(World) : nullptr;
	return Manager && Manager->GetFogOfWarRawData().Num() > 0 ? &Manager->GetFogOfWarRawData() : nullptr;
}

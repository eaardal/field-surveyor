// Reading the world: nodes, wells and geysers with their resources, purities and claimed state;
// the Space Elevator; the map's bounds.

#include "Infrastructure/FSWorldReader.h"

#include "Buildables/FGBuildableFrackingActivator.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableSpaceElevator.h"
#include "FGInventoryComponent.h"
#include "Engine/World.h"
#include "FGResourceNodeGeyser.h"
#include "FGScannableSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Resources/FGResourceDescriptor.h"
#include "Resources/FGResourceNodeFrackingCore.h"
#include "Resources/FGResourceNodeFrackingSatellite.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace FieldSurveyor;

namespace
{
	const TCHAR* const IronPath = TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C");
	const TCHAR* const WaterPath = TEXT("/Game/FactoryGame/Resource/RawResources/Water/Desc_Water.Desc_Water_C");
	const TCHAR* const GeyserPath = TEXT("/Game/FactoryGame/Resource/RawResources/Geyser/Desc_Geyser.Desc_Geyser_C");
	// The node classes are abstract: the game places these Blueprints of them.
	const TCHAR* const NodeBlueprint = TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C");
	const TCHAR* const GeyserBlueprint = TEXT("/Game/FactoryGame/Resource/BP_ResourceNodeGeyser.BP_ResourceNodeGeyser_C");
	const TCHAR* const CoreBlueprint = TEXT("/Game/FactoryGame/Resource/BP_FrackingCore.BP_FrackingCore_C");
	const TCHAR* const SatelliteBlueprint = TEXT("/Game/FactoryGame/Resource/BP_FrackingSatellite.BP_FrackingSatellite_C");
}

BEGIN_DEFINE_SPEC(FFSWorldReaderSpec, "FieldSurveyor.WorldReader",
                  EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	UWorld* World = nullptr;
	UClass* Iron = nullptr;
	UClass* Water = nullptr;
	UClass* Geyser = nullptr;

	// Places a node of the Blueprint (a T), whose resource is Resource. Fails the spec when the
	// starter project lacks the Blueprint.
	template <typename T>
	T* Place(const TCHAR* Blueprint, UClass* Resource, const FVector& At)
	{
		UClass* Class = LoadClass<T>(nullptr, Blueprint);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* Node = Class ? World->SpawnActor<T>(Class, FTransform(At), Params) : nullptr;
		if (!Node)
		{
			AddError(FString::Printf(TEXT("could not place %s"), Blueprint));
			return nullptr;
		}
		Node->mResourceClass = Resource;
		Node->mResourceClassOverride = nullptr;
		Node->mIsOccupied = false;
		return Node;
	}
END_DEFINE_SPEC(FFSWorldReaderSpec)

void FFSWorldReaderSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Iron = LoadClass<UFGResourceDescriptor>(nullptr, IronPath);
		Water = LoadClass<UFGResourceDescriptor>(nullptr, WaterPath);
		Geyser = LoadClass<UFGResourceDescriptor>(nullptr, GeyserPath);
		TestNotNull(TEXT("the starter project has the resources"), Iron);
	});
	AfterEach([this]() { World->DestroyWorld(false); });

	It("reads a resource node's resource, purity, place and claimed state", [this]()
	{
		AFGResourceNode* Node = Place<AFGResourceNode>(NodeBlueprint, Iron, FVector(1000.0, -2000.0, 300.0));
		if (!Node)
		{
			return;
		}
		Node->SetResourcePurity(RP_Pure);
		Node->mIsOccupied = true;

		const std::vector<Domain::Node> Nodes = FFSWorldReader::Nodes(World);
		if (!TestEqual(TEXT("one node"), static_cast<int32>(Nodes.size()), 1))
		{
			return;
		}
		TestEqual(TEXT("id"), FString(UTF8_TO_TCHAR(Nodes[0].Id.Value().c_str())), Node->GetPathName());
		TestEqual(TEXT("resource"), FString(UTF8_TO_TCHAR(Nodes[0].Resource.Value().c_str())), FString(Iron->GetPathName()));
		TestTrue(TEXT("a resource node"), Nodes[0].Kind == Domain::NodeKind::ResourceNode);
		TestTrue(TEXT("pure"), Nodes[0].Purity == Domain::Purity::Pure);
		TestTrue(TEXT("map point from X and Y"), Nodes[0].Location == Domain::WorldPoint{1000.0, -2000.0});
		TestTrue(TEXT("claimed"), Nodes[0].Claimed);
		TestTrue(TEXT("the id finds the resource class again"), FFSWorldReader::ResourceClassOf(Nodes[0].Resource) == Iron);
	});

	It("uses the randomised-nodes override of a node's resource", [this]()
	{
		AFGResourceNode* Node = Place<AFGResourceNode>(NodeBlueprint, Iron, FVector::ZeroVector);
		if (!Node)
		{
			return;
		}
		Node->mResourceClassOverride = Water;
		const std::vector<Domain::Node> Nodes = FFSWorldReader::Nodes(World);
		TestTrue(TEXT("water"), Nodes.size() == 1 && Nodes[0].Resource == FFSWorldReader::IdOf(Water));
	});

	It("leaves out nodes without a resource", [this]()
	{
		Place<AFGResourceNode>(NodeBlueprint, nullptr, FVector::ZeroVector);
		TestEqual(TEXT("none"), static_cast<int32>(FFSWorldReader::Nodes(World).size()), 0);
	});

	It("reads a geyser", [this]()
	{
		Place<AFGResourceNodeGeyser>(GeyserBlueprint, Geyser, FVector::ZeroVector);
		const std::vector<Domain::Node> Nodes = FFSWorldReader::Nodes(World);
		TestTrue(TEXT("a geyser"), Nodes.size() == 1 && Nodes[0].Kind == Domain::NodeKind::Geyser);
	});

	It("reads a Resource Well as one node at its core, with its satellites", [this]()
	{
		AFGResourceNodeFrackingCore* Core = Place<AFGResourceNodeFrackingCore>(CoreBlueprint, Water, FVector(500.0, 500.0, 0.0));
		AFGResourceNodeFrackingSatellite* Impure = Place<AFGResourceNodeFrackingSatellite>(SatelliteBlueprint, Water, FVector(400.0, 500.0, 0.0));
		AFGResourceNodeFrackingSatellite* Pure = Place<AFGResourceNodeFrackingSatellite>(SatelliteBlueprint, Water, FVector(600.0, 500.0, 0.0));
		if (!Core || !Impure || !Pure)
		{
			return;
		}
		Impure->SetResourcePurity(RP_Inpure);
		Impure->mCore = Core;
		Impure->mIsOccupied = true;
		Pure->SetResourcePurity(RP_Pure);
		Pure->mCore = Core;
		// A satellite of no well is left out.
		Place<AFGResourceNodeFrackingSatellite>(SatelliteBlueprint, Water, FVector(9000.0, 0.0, 0.0));

		const std::vector<Domain::Node> Nodes = FFSWorldReader::Nodes(World);
		if (!TestEqual(TEXT("one well"), static_cast<int32>(Nodes.size()), 1))
		{
			return;
		}
		const Domain::Node& Well = Nodes[0];
		TestTrue(TEXT("a well"), Well.Kind == Domain::NodeKind::ResourceWell);
		TestTrue(TEXT("at its core"), Well.Location == Domain::WorldPoint{500.0, 500.0});
		TestFalse(TEXT("no pressurizer yet"), Well.Claimed);
		if (!TestEqual(TEXT("two satellites"), static_cast<int32>(Well.Satellites.size()), 2))
		{
			return;
		}
		int32 Claimed = 0;
		int32 PureCount = 0;
		for (const Domain::WellSatellite& Satellite : Well.Satellites)
		{
			Claimed += Satellite.Claimed ? 1 : 0;
			PureCount += Satellite.Purity == Domain::Purity::Pure ? 1 : 0;
		}
		TestEqual(TEXT("one satellite claimed"), Claimed, 1);
		TestEqual(TEXT("one pure satellite"), PureCount, 1);
	});

	It("lists nodes in id order", [this]()
	{
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Place<AFGResourceNode>(NodeBlueprint, Iron, FVector(Index * 100.0, 0.0, 0.0));
		}
		const std::vector<Domain::Node> Nodes = FFSWorldReader::Nodes(World);
		TestTrue(TEXT("sorted"), std::is_sorted(Nodes.begin(), Nodes.end(),
		                                        [](const Domain::Node& A, const Domain::Node& B) { return A.Id < B.Id; }));
	});

	It("finds the Space Elevator for the uplink", [this]()
	{
		TestFalse(TEXT("no uplink without one"), FFSWorldReader::Uplink(World).has_value());
		World->SpawnActor<AFGBuildableSpaceElevator>(AFGBuildableSpaceElevator::StaticClass(), FTransform(FVector(-7000.0, 3000.0, 0.0)));
		const std::optional<Domain::WorldPoint> Uplink = FFSWorldReader::Uplink(World);
		TestTrue(TEXT("at the elevator"), Uplink == Domain::WorldPoint{-7000.0, 3000.0});
	});

	It("falls back to the 1.0 map's bounds where the game cannot say", [this]()
	{
		const Domain::WorldBounds Bounds = FFSWorldReader::MapBounds(World);
		TestTrue(TEXT("the default"), Bounds == FFSWorldReader::DefaultMapBounds);
		TestTrue(TEXT("about 7.5 km across"), FMath::IsNearlyEqual(Bounds.Max.X - Bounds.Min.X, 750000.0, 1000.0));
	});

	It("reads what the miners, extractors and geothermal generator get on a Normal node", [this]()
	{
		const std::vector<Domain::Extractor> Extractors = FFSWorldReader::Extractors();
		auto Find = [&Extractors](Domain::ExtractorFits Fits, size_t Nth) -> const Domain::Extractor*
		{
			size_t Seen = 0;
			for (const Domain::Extractor& Each : Extractors)
			{
				if (Each.Fits == Fits && Seen++ == Nth)
				{
					return &Each;
				}
			}
			return nullptr;
		};
		for (const Domain::Extractor& Each : Extractors)
		{
			AddInfo(FString::Printf(TEXT("%s: %.1f-%.1f"), UTF8_TO_TCHAR(Each.Name.c_str()), Each.NormalLow, Each.NormalHigh));
		}
		const Domain::Extractor* Mk1 = Find(Domain::ExtractorFits::SolidNode, 0);
		const Domain::Extractor* Mk3 = Find(Domain::ExtractorFits::SolidNode, 2);
		const Domain::Extractor* Oil = Find(Domain::ExtractorFits::FluidNode, 0);
		const Domain::Extractor* Well = Find(Domain::ExtractorFits::WellSatellite, 0);
		const Domain::Extractor* Geothermal = Find(Domain::ExtractorFits::Geyser, 0);
		if (TestNotNull(TEXT("Miner Mk.1"), Mk1))
		{
			TestEqual(TEXT("60 a minute"), Mk1->NormalLow, 60.0, 0.01);
		}
		if (TestNotNull(TEXT("Miner Mk.3"), Mk3))
		{
			TestEqual(TEXT("240 a minute"), Mk3->NormalLow, 240.0, 0.01);
		}
		if (TestNotNull(TEXT("Oil Extractor"), Oil))
		{
			TestEqual(TEXT("120 m3 a minute"), Oil->NormalLow, 120.0, 0.01);
		}
		if (TestNotNull(TEXT("Resource Well Extractor"), Well))
		{
			TestEqual(TEXT("60 m3 a minute"), Well->NormalLow, 60.0, 0.01);
		}
		if (TestNotNull(TEXT("Geothermal Generator"), Geothermal))
		{
			TestFalse(TEXT("not overclockable"), Geothermal->Overclockable);
			TestTrue(TEXT("a range"), Geothermal->NormalHigh > Geothermal->NormalLow);
		}
		const Domain::PurityMultipliers Multipliers = FFSWorldReader::PurityMultipliers();
		TestEqual(TEXT("pure doubles"), Multipliers.Pure, 2.0, 0.01);
		TestEqual(TEXT("impure halves"), Multipliers.Impure, 0.5, 0.01);
		TestTrue(TEXT("crude oil is a fluid"),
		         FFSWorldReader::IsFluid(Domain::ResourceId{"/Game/FactoryGame/Resource/RawResources/CrudeOil/Desc_LiquidOil.Desc_LiquidOil_C"}));
		TestFalse(TEXT("iron ore is not"),
		          FFSWorldReader::IsFluid(Domain::ResourceId{"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"}));
	});

	It("reads every Power Slug, Somersloop, Mercer Sphere and crash site from the game's planet-wide lists, and which are taken", [this]()
	{
		AFGScannableSubsystem* Scannables = World->SpawnActor<AFGScannableSubsystem>();
		if (!TestNotNull(TEXT("the game's scannable subsystem"), Scannables))
		{
			return;
		}
		auto Entry = [](const TCHAR* Blueprint, const FVector& At)
		{
			FWorldScannableData Data;
			Data.ActorClass = LoadClass<AActor>(nullptr, Blueprint);
			Data.ActorGuid = FGuid::NewGuid();
			Data.ActorLocation = At;
			Data.Actor = TSoftObjectPtr<AActor>(FSoftObjectPath(FString::Printf(TEXT("/Game/Map.Map:PersistentLevel.%s"),
			                                                                     *Data.ActorGuid.ToString())));
			return Data;
		};
		const FWorldScannableData Slug = Entry(TEXT("/Game/FactoryGame/Resource/Environment/Crystal/BP_Crystal_mk2.BP_Crystal_mk2_C"),
		                                       FVector(100.0, 200.0, 0.0));
		const FWorldScannableData Sloop = Entry(TEXT("/Game/FactoryGame/Prototype/WAT/BP_WAT1.BP_WAT1_C"), FVector(300.0, 0.0, 0.0));
		const FWorldScannableData Sphere = Entry(TEXT("/Game/FactoryGame/Prototype/WAT/BP_WAT2.BP_WAT2_C"), FVector(0.0, 300.0, 0.0));
		// Berries, nuts and the like are pickups too, but no finds.
		const FWorldScannableData Berry = Entry(TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C"), FVector::ZeroVector);
		const FWorldScannableData Pod = Entry(TEXT("/Game/FactoryGame/World/Benefit/DropPod/BP_DropPod.BP_DropPod_C"),
		                                      FVector(-500.0, -600.0, 0.0));
		TestNotNull(TEXT("the starter project has the Blueprints"), Slug.ActorClass.Get());
		Scannables->mAvailableItemPickups = {Slug, Sloop, Sphere, Berry};
		Scannables->mAvailableDropPods = {Pod};
		Scannables->mDestroyedPickups.Add(Sloop.ActorGuid);
		Scannables->mLootedDropPods.Add(Pod.ActorGuid);

		const std::vector<FFSFind> Finds = FFSWorldReader::Finds(World);
		TestEqual(TEXT("four finds"), static_cast<int32>(Finds.size()), 4);
		TestTrue(TEXT("in id order"), std::ranges::is_sorted(Finds, {}, [](const FFSFind& Find) { return Find.Node.Id; }));
		auto Of = [&](const FWorldScannableData& Data) -> const FFSFind*
		{
			const auto Found = std::ranges::find(Finds, Data.ActorGuid, &FFSFind::Guid);
			return Found == Finds.end() ? nullptr : &*Found;
		};
		const FFSFind* SlugFind = Of(Slug);
		if (TestNotNull(TEXT("the slug"), SlugFind))
		{
			TestTrue(TEXT("a Power Slug"), SlugFind->Node.Kind == Domain::NodeKind::PowerSlug);
			TestEqual(TEXT("yellow"), FString(UTF8_TO_TCHAR(SlugFind->Node.Resource.Value().c_str())),
			          FString(TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk2.Desc_Crystal_mk2_C")));
			TestEqual(TEXT("its id, the actor's path"), FString(UTF8_TO_TCHAR(SlugFind->Node.Id.Value().c_str())), Slug.Actor.ToString());
			TestTrue(TEXT("where"), SlugFind->Node.Location.X == 100.0 && SlugFind->Node.Location.Y == 200.0);
			TestFalse(TEXT("still there"), SlugFind->Node.Claimed);
		}
		const FFSFind* SloopFind = Of(Sloop);
		TestTrue(TEXT("a Somersloop, picked up"), SloopFind && SloopFind->Node.Kind == Domain::NodeKind::Somersloop && SloopFind->Node.Claimed);
		const FFSFind* SphereFind = Of(Sphere);
		TestTrue(TEXT("a Mercer Sphere"), SphereFind && SphereFind->Node.Kind == Domain::NodeKind::MercerSphere && !SphereFind->Node.Claimed);
		const FFSFind* PodFind = Of(Pod);
		if (TestNotNull(TEXT("the crash site"), PodFind))
		{
			TestTrue(TEXT("a crash site, looted"), PodFind->Node.Kind == Domain::NodeKind::CrashSite && PodFind->Node.Claimed);
			TestEqual(TEXT("found for its Hard Drive"), FString(UTF8_TO_TCHAR(PodFind->Node.Resource.Value().c_str())),
			          FString(TEXT("/Game/FactoryGame/Resource/Environment/CrashSites/Desc_HardDrive.Desc_HardDrive_C")));
		}
		TestNull(TEXT("no berry"), Of(Berry));

		// Taken later: read again.
		Scannables->mDestroyedPickups.Add(Slug.ActorGuid);
		const std::vector<bool> Taken = FFSWorldReader::Taken(World, Finds);
		TestTrue(TEXT("the slug picked up since"), Taken[static_cast<size_t>(SlugFind - Finds.data())]);
	});

	It("reads the building on each node: its kind, clock, Power Shards and Somersloops, and a well's satellite extractors", [this]()
	{
		AFGResourceNode* Node = Place<AFGResourceNode>(NodeBlueprint, Iron, FVector(0.0, 0.0, 0.0));
		AFGResourceNodeFrackingCore* Core = Place<AFGResourceNodeFrackingCore>(CoreBlueprint, Water, FVector(9000.0, 0.0, 0.0));
		AFGResourceNodeFrackingSatellite* Satellite = Place<AFGResourceNodeFrackingSatellite>(SatelliteBlueprint, Water, FVector(9500.0, 0.0, 0.0));
		UClass* Miner = LoadClass<AFGBuildableResourceExtractor>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/MinerMk2/Build_MinerMk2.Build_MinerMk2_C"));
		UClass* Pressurizer = LoadClass<AFGBuildableFrackingActivator>(
			nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/FrackingSmasher/Build_FrackingSmasher.Build_FrackingSmasher_C"));
		UClass* Extractor = LoadClass<AFGBuildableResourceExtractor>(
			nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/FrackingExtractor/Build_FrackingExtractor.Build_FrackingExtractor_C"));
		UClass* Shard = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C"));
		UClass* Sloop = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C"));
		if (!Node || !Core || !Satellite || !TestNotNull(TEXT("the miner"), Miner) || !TestNotNull(TEXT("the pressurizer"), Pressurizer)
			|| !TestNotNull(TEXT("the extractor"), Extractor) || !TestNotNull(TEXT("shards"), Shard) || !TestNotNull(TEXT("Somersloops"), Sloop))
		{
			return;
		}
		Satellite->mCore = Core;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		auto Build = [&](UClass* Class, AActor* On, float Clock) -> AFGBuildableResourceExtractorBase*
		{
			AFGBuildableResourceExtractorBase* Building = World->SpawnActor<AFGBuildableResourceExtractorBase>(Class, FTransform(On->GetActorLocation()), Params);
			if (Building)
			{
				Building->mExtractableResource = On;
				Building->mCurrentPotential = Clock;
				Building->mCurrentProductionBoost = 1.f;
				Building->mCanChangeProductionBoost = false;
				Building->mInventoryPotential = nullptr;
			}
			return Building;
		};
		AFGBuildableResourceExtractorBase* OnNode = Build(Miner, Node, 1.5f);
		AFGBuildableResourceExtractorBase* OnCore = Build(Pressurizer, Core, 0.75f);
		AFGBuildableResourceExtractorBase* OnSatellite = Build(Extractor, Satellite, 1.f);
		if (!TestTrue(TEXT("built"), OnNode && OnCore && OnSatellite))
		{
			return;
		}
		// Two Power Shards and a Somersloop in its slots, as a mod's building might take.
		UFGInventoryComponent* Slots = NewObject<UFGInventoryComponent>(OnNode);
		// FInventoryItem's constructor is a stub here: set its class by reflection.
		auto Stack = [](UClass* Item, int32 Count)
		{
			FInventoryStack Each;
			FindFProperty<FObjectPropertyBase>(FInventoryItem::StaticStruct(), TEXT("ItemClass"))->SetObjectPropertyValue_InContainer(&Each.Item, Item);
			Each.NumItems = Count;
			return Each;
		};
		const FInventoryStack Shards = Stack(Shard, 2);
		const FInventoryStack Somersloop = Stack(Sloop, 1);
		Slots->mInventoryStacks = {Shards, Somersloop};
		OnNode->mInventoryPotential = Slots;
		OnNode->mCanChangeProductionBoost = true;
		OnNode->mCurrentProductionBoost = 2.f;

		const std::vector<FFSExtractorRead> Built = FFSWorldReader::ExtractorsBuilt(World);
		TestEqual(TEXT("one on the node, one on the well; the satellite's counted with the well"), static_cast<int32>(Built.size()), 2);
		const auto Of = [&](const AActor* On) -> const FFSExtractorRead*
		{
			const auto Found = std::ranges::find(Built, FFSWorldReader::IdOf(On), &FFSExtractorRead::Node);
			return Found == Built.end() ? nullptr : &*Found;
		};
		if (const FFSExtractorRead* Read = Of(Node); TestNotNull(TEXT("the miner, read"), Read))
		{
			TestTrue(TEXT("a Miner Mk.2"), Read->Building == Miner);
			TestEqual(TEXT("at 150%"), Read->Reading.Clock, 1.5);
			TestEqual(TEXT("two Power Shards"), Read->Reading.PowerShards, 2);
			TestEqual(TEXT("a Somersloop"), Read->Reading.Somersloops, 1);
			TestTrue(TEXT("which it takes"), Read->Reading.TakesSomersloops);
			TestEqual(TEXT("doubling it"), Read->Reading.ProductionBoost, 2.0);
		}
		if (const FFSExtractorRead* Read = Of(Core); TestNotNull(TEXT("the pressurizer, read"), Read))
		{
			TestTrue(TEXT("the pressurizer"), Read->Building == Pressurizer);
			TestEqual(TEXT("at 75%"), Read->Reading.Clock, 0.75);
			TestEqual(TEXT("no shards"), Read->Reading.PowerShards, 0);
			TestEqual(TEXT("one satellite extractor"), Read->Reading.SatelliteExtractors, 1);
		}
	});
}

#endif

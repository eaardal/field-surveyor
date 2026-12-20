// The survey subsystem: charting, sweeps, pins, the records the save and the clients get.

#include "Survey/FSSurveySubsystem.h"

#include "Buildables/FGBuildableSpaceElevator.h"
#include "Engine/World.h"
#include "FGScannableSubsystem.h"
#include "FGWorldScannableData.h"
#include "Infrastructure/FSWorldReader.h"
#include "Misc/AutomationTest.h"
#include "Resources/FGResourceNode.h"
#include "Tests/FSSpecPurse.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace FieldSurveyor;

namespace
{
	const Domain::ResourceId Iron{"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"};
	const Domain::NodeId NodeA{"Persistent_Level:PersistentLevel.BP_ResourceNode1"};
	const Domain::PinTarget PlatesIron{Domain::FlowsheetId{"plates"}, Domain::SourceNodeId{"source-iron"}};
}

BEGIN_DEFINE_SPEC(FFSSurveySubsystemSpec, "FieldSurveyor.SurveySubsystem",
                  EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	UWorld* World = nullptr;
	AFSSurveySubsystem* Survey = nullptr;
END_DEFINE_SPEC(FFSSurveySubsystemSpec)

void FFSSurveySubsystemSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Survey = World->SpawnActor<AFSSurveySubsystem>();
	});
	AfterEach([this]() { World->DestroyWorld(false); });

	It("is found in its world", [this]()
	{
		TestTrue(TEXT("found"), AFSSurveySubsystem::Get(World) == Survey);
	});

	It("charts the first tile for 1 coupon from the payer, the next for 2", [this]()
	{
		FFSSpecPurse Credit;
		Credit.CouponCount = 7;
		TestTrue(TEXT("charted"), Survey->ChartTile(*Domain::Tile::At(2, 3), Credit) == Application::ChartResult::Charted);
		TestTrue(TEXT("the tile is charted"), Survey->Charted().IsCharted(*Domain::Tile::At(2, 3)));
		TestEqual(TEXT("1 coupon taken"), Credit.CouponCount, 6);
		TestEqual(TEXT("one bit in the saved mask"), Survey->mChartedTiles, static_cast<int64>(1) << 20);
		TestEqual(TEXT("the next costs 2"), Survey->TilePrice(), 2);
		(void)Survey->ChartTile(*Domain::Tile::At(0, 5), Credit);
		TestEqual(TEXT("2 more taken"), Credit.CouponCount, 4);
	});

	It("keeps charted tiles and pins in the records the save keeps", [this]()
	{
		FFSSpecPurse Credit;
		Credit.CouponCount = 5;
		(void)Survey->ChartTile(*Domain::Tile::At(0, 0), Credit);
		TestTrue(TEXT("pinned"), Survey->PinNode(NodeA, PlatesIron) == Domain::PinResult::Pinned);
		if (!TestEqual(TEXT("one pin record"), Survey->mPins.Num(), 1))
		{
			return;
		}
		TestEqual(TEXT("the node's path"), Survey->mPins[0].Node, FString(UTF8_TO_TCHAR(NodeA.Value().c_str())));

		// A save loaded into a new subsystem.
		AFSSurveySubsystem* Loaded = World->SpawnActor<AFSSurveySubsystem>();
		Loaded->mChartedTiles = Survey->mChartedTiles;
		Loaded->mPins = Survey->mPins;
		Loaded->mPinRevision = Survey->mPinRevision;
		Loaded->PostLoadGame_Implementation(0, 0);
		TestTrue(TEXT("tile still charted"), Loaded->Charted().IsCharted(*Domain::Tile::At(0, 0)));
		TestTrue(TEXT("pin still there"), Loaded->Pins().TargetOf(NodeA) == PlatesIron);
		(void)Loaded->Unpin(NodeA);
		TestTrue(TEXT("the revision counts on from the save's"), Loaded->PinRevision() > Survey->PinRevision());
	});

	It("counts the pin revision on with every pin change, and only then", [this]()
	{
		const int64 Start = Survey->PinRevision();
		(void)Survey->PinNode(NodeA, PlatesIron);
		(void)Survey->PinNode(NodeA, PlatesIron);
		TestEqual(TEXT("one change"), Survey->PinRevision(), Start + 1);
		(void)Survey->Unpin(NodeA);
		TestEqual(TEXT("two changes"), Survey->PinRevision(), Start + 2);
	});

	It("tells everyone of a sweep from the Space Elevator, and forgets it once its blips fade", [this]()
	{
		Survey->UseScannable(Domain::ResourceSet{Iron});
		World->SpawnActor<AFGBuildableSpaceElevator>(AFGBuildableSpaceElevator::StaticClass(), FTransform(FVector(100.0, 200.0, 0.0)));
		FFSSpecPurse Credit;
		Credit.ShardCount = 1;
		const Application::SweepConditions Conditions{.Uplink = Survey->Uplink(), .HasPower = true};

		const Application::SweepOutcome Outcome = Survey->StartSweep({Iron}, Conditions, Credit);
		TestTrue(TEXT("started"), Outcome.Result == Application::SweepResult::Started);
		TestEqual(TEXT("the shard spent"), Credit.ShardCount, 0);
		const std::vector<Domain::Sweep> Sweeps = Survey->Sweeps();
		if (!TestEqual(TEXT("one sweep"), static_cast<int32>(Sweeps.size()), 1))
		{
			return;
		}
		TestTrue(TEXT("for iron"), Sweeps[0].Covers(Iron));
		TestTrue(TEXT("from the elevator"), Sweeps[0].Origin == Domain::WorldPoint{100.0, 200.0});

		Survey->mSweeps[0].StartSeconds = Survey->NowSeconds() - 41.0;
		Survey->Tick5s();
		TestEqual(TEXT("forgotten"), Survey->mSweeps.Num(), 0);
	});

	It("refuses a sweep for what cannot be swept for, taking nothing", [this]()
	{
		Survey->UseScannable(Domain::ResourceSet{});
		FFSSpecPurse Credit;
		Credit.ShardCount = 1;
		const Application::SweepOutcome Outcome =
			Survey->StartSweep({Iron}, Application::SweepConditions{.Uplink = Domain::WorldPoint{}, .HasPower = true}, Credit);
		TestTrue(TEXT("not scannable"), Outcome.Result == Application::SweepResult::NotScannable);
		TestEqual(TEXT("nothing taken"), Credit.ShardCount, 1);
		TestEqual(TEXT("no sweep"), Survey->mSweeps.Num(), 0);
	});

	It("publishes claimed state as one bit per node, in id order", [this]()
	{
		UClass* NodeClass = LoadClass<AFGResourceNode>(nullptr, TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C"));
		UClass* IronClass = LoadClass<UObject>(nullptr, TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"));
		if (!TestNotNull(TEXT("node Blueprint"), NodeClass))
		{
			return;
		}
		for (int32 Index = 0; Index < 9; ++Index)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AFGResourceNode* Node = World->SpawnActor<AFGResourceNode>(NodeClass, FTransform(FVector(Index * 100.0, 0.0, 0.0)), Params);
			Node->mResourceClass = IronClass;
			Node->mIsOccupied = false;
		}
		Survey->RefreshNodes();
		// Claim the second and the ninth nodes in id order.
		int32 Index = 0;
		for (const Domain::Node& Node : Survey->Nodes())
		{
			if (Index == 1 || Index == 8)
			{
				Cast<AFGResourceNodeBase>(FindObject<AActor>(nullptr, *FString(UTF8_TO_TCHAR(Node.Id.Value().c_str()))))->mIsOccupied = true;
			}
			++Index;
		}
		// As every 5 s: the nodes read again, then published.
		Survey->RefreshNodes();
		Survey->PublishNodeStates();
		TestEqual(TEXT("nine nodes"), Survey->mNodeCount, 9);
		TestTrue(TEXT("bits"), Survey->mClaimedBits == TArray<uint8>{0b10, 0b1});
	});

	It("keeps the nodes a player comes within 50 m of, for the save and the clients", [this]()
	{
		UClass* NodeClass = LoadClass<AFGResourceNode>(nullptr, TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C"));
		UClass* IronClass = LoadClass<UObject>(nullptr, TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"));
		if (!TestNotNull(TEXT("node Blueprint"), NodeClass))
		{
			return;
		}
		for (const double X : {0.0, 4000.0, 20000.0})
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AFGResourceNode* Node = World->SpawnActor<AFGResourceNode>(NodeClass, FTransform(FVector(X, 0.0, 0.0)), Params);
			Node->mResourceClass = IronClass;
			Node->mIsOccupied = false;
		}
		Survey->RefreshNodes();
		TestTrue(TEXT("seen near the first two"), Survey->SeeNear(Domain::WorldPoint{1000.0, 1000.0}));
		TestFalse(TEXT("nothing new the second time"), Survey->SeeNear(Domain::WorldPoint{1000.0, 1000.0}));
		int32 Seen = 0;
		for (const Domain::Node& Node : Survey->Nodes())
		{
			Seen += Node.Seen ? 1 : 0;
		}
		TestEqual(TEXT("two seen"), Seen, 2);
		TestEqual(TEXT("two saved"), Survey->mSeenNodes.Num(), 2);
		TestEqual(TEXT("for the clients"), Survey->mNodeCount, 3);

		// The game's own map showed the third (a scanner's ping), and a node it does not know.
		std::vector<Domain::NodeId> Shown;
		for (const Domain::Node& Node : Survey->Nodes())
		{
			if (!Node.Seen)
			{
				Shown.push_back(Node.Id);
			}
		}
		Shown.push_back(Domain::NodeId{"Persistent_Level:PersistentLevel.NoSuchNode"});
		TestTrue(TEXT("the pinged node kept"), Survey->SeeNodes(Shown));
		TestEqual(TEXT("three saved"), Survey->mSeenNodes.Num(), 3);

		// Loaded from the save, the nodes read again are seen.
		AFSSurveySubsystem* Loaded = World->SpawnActor<AFSSurveySubsystem>();
		Loaded->mSeenNodes = Survey->mSeenNodes;
		Loaded->PostLoadGame_Implementation(0, 0);
		Loaded->RefreshNodes();
		for (const Domain::Node& Node : Loaded->Nodes())
		{
			TestTrue(TEXT("seen after loading"), Node.Seen);
		}
	});

	It("tells the clients which finds are taken, one bit per find, apart from the nodes", [this]()
	{
		auto Find = [](const char* Id, Domain::NodeKind Kind, bool bTaken)
		{
			FFSFind Each;
			Each.Node.Id = Domain::NodeId{Id};
			Each.Node.Kind = Kind;
			Each.Node.Resource = Domain::ResourceId{"/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C"};
			Each.Node.Claimed = bTaken;
			Each.Guid = FGuid::NewGuid();
			Each.bCrashSite = Kind == Domain::NodeKind::CrashSite;
			return Each;
		};
		Survey->UseFinds(std::vector<FFSFind>{Find("a", Domain::NodeKind::Somersloop, false), Find("b", Domain::NodeKind::Somersloop, true),
		                                      Find("c", Domain::NodeKind::CrashSite, true)});
		Survey->RefreshFinds();
		TestEqual(TEXT("three finds"), Survey->mFindCount, 3);
		TestTrue(TEXT("bits"), Survey->mTakenBits == TArray<uint8>{0b110});
		TestEqual(TEXT("no nodes among them"), Survey->mNodeCount, 0);

		// A client reads the same lists, and takes what is taken from the server.
		AFSSurveySubsystem* Client = World->SpawnActor<AFSSurveySubsystem>();
		Client->SetRole(ROLE_SimulatedProxy);
		Client->UseFinds(std::vector<FFSFind>{Find("a", Domain::NodeKind::Somersloop, false), Find("b", Domain::NodeKind::Somersloop, false),
		                                      Find("c", Domain::NodeKind::CrashSite, false)});
		Client->mFindCount = Survey->mFindCount;
		Client->mTakenBits = Survey->mTakenBits;
		Client->OnRep_FindStates();
		const std::vector<Domain::Node>& Finds = Client->Finds();
		TestTrue(TEXT("as the server has them"), !Finds[0].Claimed && Finds[1].Claimed && Finds[2].Claimed);
	});

	It("reads the finds again until the game has filled its lists, then keeps them", [this]()
	{
		// The tablet's screen, in hand as a save loads, asks during the map's BeginPlay: before
		// the game's scannable data generator has filled the lists.
		AFGScannableSubsystem* Scannables = World->SpawnActor<AFGScannableSubsystem>();
		if (!TestNotNull(TEXT("the game's scannable subsystem"), Scannables))
		{
			return;
		}
		TestEqual(TEXT("none while the lists are empty"), static_cast<int32>(Survey->Finds().size()), 0);
		FWorldScannableData Sloop;
		Sloop.ActorClass = LoadClass<AActor>(nullptr, TEXT("/Game/FactoryGame/Prototype/WAT/BP_WAT1.BP_WAT1_C"));
		Sloop.ActorGuid = FGuid::NewGuid();
		Sloop.Actor = TSoftObjectPtr<AActor>(FSoftObjectPath(TEXT("/Game/Map.Map:PersistentLevel.BP_WAT1_1")));
		Scannables->mAvailableItemPickups = {Sloop};
		TestEqual(TEXT("read once they are filled"), static_cast<int32>(Survey->Finds().size()), 1);
		Scannables->mAvailableItemPickups.Reset();
		TestEqual(TEXT("then kept"), static_cast<int32>(Survey->Finds().size()), 1);
	});

	It("sweeps for a find once its research is bought", [this]()
	{
		FFSFind Sloop;
		Sloop.Node.Id = Domain::NodeId{"a"};
		Sloop.Node.Kind = Domain::NodeKind::Somersloop;
		Sloop.Node.Resource = Domain::ResourceId{"/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C"};
		Survey->UseFinds(std::vector<FFSFind>{Sloop});
		Survey->UseResearch(Domain::ResearchDone{});
		TestFalse(TEXT("not before"), Survey->Scannable().contains(Sloop.Node.Resource));
		Survey->UseResearch(Domain::ResearchDone{Domain::Research::SomersloopResonance});
		TestTrue(TEXT("after"), Survey->Scannable().contains(Sloop.Node.Resource));
	});

	It("tells the clients of the buildings on claimed nodes once Extractor Telemetry is bought, and not before", [this]()
	{
		UClass* NodeClass = LoadClass<AFGResourceNode>(nullptr, TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C"));
		UClass* IronClass = LoadClass<UObject>(nullptr, TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"));
		UClass* Miner = LoadClass<UObject>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/MinerMk2/Build_MinerMk2.Build_MinerMk2_C"));
		if (!TestNotNull(TEXT("node Blueprint"), NodeClass) || !TestNotNull(TEXT("the miner"), Miner))
		{
			return;
		}
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AFGResourceNode* Node = World->SpawnActor<AFGResourceNode>(NodeClass, FTransform(FVector(Index * 100.0, 0.0, 0.0)), Params);
			Node->mResourceClass = IronClass;
			Node->mIsOccupied = Index == 2;
		}
		Survey->RefreshNodes();
		Survey->PublishNodeStates();
		const Domain::NodeId Third = Survey->Nodes()[2].Id;
		FFSExtractorRead Read{.Node = Third, .Building = Miner};
		Read.Reading.Clock = 2.5;
		Read.Reading.PowerShards = 3;
		Survey->UseExtractors(std::vector<FFSExtractorRead>{Read});

		Survey->UseResearch(Domain::ResearchDone{});
		Survey->RefreshExtractors();
		TestEqual(TEXT("nothing without the research"), Survey->mExtractors.Num(), 0);
		TestTrue(TEXT("none shown"), Survey->ExtractorReadings().empty());

		Survey->UseResearch(Domain::ResearchDone{Domain::Research::ExtractorTelemetry});
		Survey->RefreshExtractors();
		if (!TestEqual(TEXT("one record"), Survey->mExtractors.Num(), 1))
		{
			return;
		}
		TestEqual(TEXT("by the node's place in id order"), Survey->mExtractors[0].Node, 2);
		TestTrue(TEXT("and the building's class"), Survey->mExtractors[0].Building == Miner);

		// A client with the same nodes reads it by node id, naming the building itself.
		AFSSurveySubsystem* Client = World->SpawnActor<AFSSurveySubsystem>();
		Client->SetRole(ROLE_SimulatedProxy);
		Client->RefreshNodes();
		Client->mNodeCount = Survey->mNodeCount;
		Client->mExtractors = Survey->mExtractors;
		Client->OnRep_Extractors();
		const auto& Readings = Client->ExtractorReadings();
		const auto Found = Readings.find(Third);
		if (TestTrue(TEXT("the third node's"), Found != Readings.end()))
		{
			TestEqual(TEXT("at 250%"), Found->second.Clock, 2.5);
			TestEqual(TEXT("three Power Shards"), Found->second.PowerShards, 3);
			TestEqual(TEXT("named"), FString(UTF8_TO_TCHAR(Found->second.Building.c_str())), FString(UTF8_TO_TCHAR(FFSWorldReader::BuildingName(Miner).c_str())));
			TestFalse(TEXT("a name"), Found->second.Building.empty());
		}
	});
}

#endif

// Renders the survey screens offscreen to PNG files, to look at them without the game: a few
// charted tiles with nodes of each purity, on the station's screen and the tablet's. Not a test of
// behaviour, so it lives outside the FieldSurveyor test path. It needs a real RHI (no -nullrhi):
//
//   distrobox enter sfmod -- Scripts/screenshots.sh [folder]
//
// Pictures go to -FSShotsDir, or Saved/FSShots in the project. Field Architect's FAScreenshots.cpp
// is the pattern.

#include "ContentStreaming.h"
#include "Buildables/FGBuildableSpaceElevator.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameObjects/FSContentRegistration.h"
#include "GameObjects/FSSurveyStation.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Presentation/FSMapState.h"
#include "GameObjects/FSSurveyTablet.h"
#include "Presentation/SFSSurveyMap.h"
#include "Domain/Bearing.h"
#include "Presentation/SFSSurveyScreen.h"
#include "Presentation/SFSTabletScreen.h"
#include "Presentation/FSTabletLiveScreen.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "RenderingThread.h"
#include "Resources/FGResourceNode.h"
#include "Slate/WidgetRenderer.h"
#include "Survey/FSSurveySubsystem.h"
#include "Tests/FSSpecPurse.h"
#include "TextureCompiler.h"
#include "TextureResource.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

using namespace FieldSurveyor;

namespace FSShots
{
	struct FShotNode
	{
		const TCHAR* Resource;
		FVector2D MapPoint;
		EResourcePurity Purity;
		bool bClaimed;
		// A player has been near it.
		bool bSeen = false;
	};

	// Nodes across the four middle tiles (C3, D3, C4, D4), which are charted, and some off them:
	// one a player has seen, in the uncovered patch to the west, one claimed in the north-east, and
	// two more in B3, the tile the charting shot charts.
	const FShotNode Nodes[] = {
		{TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"), {0.38, 0.41}, RP_Pure, false},
		{TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"), {0.44, 0.36}, RP_Normal, true},
		{TEXT("/Game/FactoryGame/Resource/RawResources/OreCopper/Desc_OreCopper.Desc_OreCopper_C"), {0.58, 0.45}, RP_Inpure, false},
		{TEXT("/Game/FactoryGame/Resource/RawResources/OreCopper/Desc_OreCopper.Desc_OreCopper_C"), {0.62, 0.58}, RP_Normal, false},
		{TEXT("/Game/FactoryGame/Resource/RawResources/Stone/Desc_Stone.Desc_Stone_C"), {0.41, 0.6}, RP_Normal, false},
		{TEXT("/Game/FactoryGame/Resource/RawResources/Coal/Desc_Coal.Desc_Coal_C"), {0.53, 0.62}, RP_Pure, true},
		{TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"), {0.22, 0.44}, RP_Normal, false, true},
		{TEXT("/Game/FactoryGame/Resource/RawResources/Stone/Desc_Stone.Desc_Stone_C"), {0.8, 0.22}, RP_Pure, true},
		{TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"), {0.27, 0.4}, RP_Normal, false},
		{TEXT("/Game/FactoryGame/Resource/RawResources/OreCopper/Desc_OreCopper.Desc_OreCopper_C"), {0.3, 0.47}, RP_Pure, false},
	};

	struct FShotFind
	{
		const char* Resource;
		FieldSurveyor::Domain::NodeKind Kind;
		FVector2D MapPoint;
		bool bTaken;
	};

	// Finds on the charted tiles: a Somersloop, a Mercer Sphere, a Power Slug, and a looted crash
	// site.
	const FShotFind Finds[] = {
		{"/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C", FieldSurveyor::Domain::NodeKind::Somersloop, {0.47, 0.5}, false},
		{"/Game/FactoryGame/Prototype/WAT/Desc_WAT2.Desc_WAT2_C", FieldSurveyor::Domain::NodeKind::MercerSphere, {0.6, 0.38}, false},
		{"/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk2.Desc_Crystal_mk2_C", FieldSurveyor::Domain::NodeKind::PowerSlug,
		 {0.36, 0.55}, false},
		{"/Game/FactoryGame/Resource/Environment/CrashSites/Desc_HardDrive.Desc_HardDrive_C", FieldSurveyor::Domain::NodeKind::CrashSite,
		 {0.55, 0.53}, true},
	};

	FString Folder()
	{
		FString Dir;
		if (!FParse::Value(FCommandLine::Get(), TEXT("FSShotsDir="), Dir))
		{
			Dir = FPaths::ProjectSavedDir() / TEXT("FSShots");
		}
		return Dir;
	}

	// Draws the widget a few times (so layout settles) and saves a PNG. The screens are dark CRT
	// glass: a picture more than a tenth near-white means something is drawn over them (as the
	// glass's rounded box once was, filled white), and fails the test.
	bool Shoot(FAutomationTestBase& Test, const TSharedRef<SWidget>& Widget, const FString& Name,
	           FIntPoint Size = FIntPoint(1920, 1080))
	{
		if (!FApp::CanEverRender())
		{
			Test.AddWarning(TEXT("No renderer (-nullrhi?): no screenshots."));
			return false;
		}
		FWidgetRenderer Renderer(true, true);
		// The renderer gamma-corrects; an sRGB target would do it a second time.
		UTextureRenderTarget2D* Target = FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, false);
		Target->AddToRoot();
		// A first draw asks for the widget's textures. The editor compiles them in the background
		// and streams their mips in, drawing stand-ins until then: wait for both.
		Renderer.DrawWidget(Target, Widget, FVector2D(Size), 1.f / 30.f);
		FlushRenderingCommands();
		FTextureCompilingManager::Get().FinishAllCompilation();
		IStreamingManager::Get().StreamAllResources(5.f);
		IStreamingManager::Get().BlockTillAllRequestsFinished(5.f);
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			Renderer.DrawWidget(Target, Widget, FVector2D(Size), 1.f / 30.f);
		}
		FlushRenderingCommands();
		TArray<FColor> Pixels;
		Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
		Target->RemoveFromRoot();
		int32 NearWhite = 0;
		for (FColor& Pixel : Pixels)
		{
			Pixel.A = 255;
			NearWhite += Pixel.R > 220 && Pixel.G > 220 && Pixel.B > 220 ? 1 : 0;
		}
		const float WhiteShare = Pixels.Num() > 0 ? static_cast<float>(NearWhite) / Pixels.Num() : 1.f;
		Test.TestTrue(FString::Printf(TEXT("%s is dark glass (%.1f%% near-white)"), *Name, WhiteShare * 100.f),
		              WhiteShare < 0.1f);
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Png);
		const FString Path = Folder() / (Name + TEXT(".png"));
		IFileManager::Get().MakeDirectory(*Folder(), true);
		Test.AddInfo(FString::Printf(TEXT("FSShots: %s"), *Path));
		return FFileHelper::SaveArrayToFile(Png, *Path);
	}
}

BEGIN_DEFINE_SPEC(FFSShotsSpec, "FSShots", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	UWorld* World = nullptr;
	AFSSurveySubsystem* Survey = nullptr;
	AFSSurveyStation* Station = nullptr;

	// Uncovers two patches of the game's map, as a player's walks would: round the middle
	// (charted) and out to the west.
	static void Reveal(FFSMapState& State)
	{
		constexpr int32 Resolution = 128;
		Domain::RevealedMap Map{.Resolution = Resolution, .Revealed = std::vector<std::uint8_t>(Resolution * Resolution, 0)};
		const FVector2D Patches[] = {{0.47, 0.5}, {0.22, 0.42}};
		for (int32 Row = 0; Row < Resolution; ++Row)
		{
			for (int32 Column = 0; Column < Resolution; ++Column)
			{
				const FVector2D At((Column + 0.5) / Resolution, (Row + 0.5) / Resolution);
				double Clear = 0.0;
				for (const FVector2D& Patch : Patches)
				{
					Clear = FMath::Max(Clear, FMath::Clamp((0.2 - FVector2D::Distance(At, Patch)) / 0.04, 0.0, 1.0));
				}
				Map.Revealed[Row * Resolution + Column] = static_cast<std::uint8_t>(Clear * 255.0);
			}
		}
		State.UseRevealedMap(Map);
	}

	// Charts the middle four tiles and places the nodes on them; returns the first node's id.
	// The node with a building on it, once furnished.
	std::optional<FFSExtractorRead> Built;

	std::optional<Domain::NodeId> Furnish(const FFSMapState& State)
	{
		Built.reset();
		UClass* Blueprint = LoadClass<AFGResourceNode>(nullptr, TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C"));
		Domain::ResourceSet Scannable;
		std::optional<Domain::NodeId> First;
		std::vector<Domain::NodeId> Seen;
		for (const FSShots::FShotNode& Shot : FSShots::Nodes)
		{
			UClass* Resource = LoadClass<UFGResourceDescriptor>(nullptr, Shot.Resource);
			if (!Blueprint || !Resource)
			{
				AddError(FString::Printf(TEXT("cannot place %s"), Shot.Resource));
				continue;
			}
			const Domain::WorldPoint At = State.WorldPointOf(Shot.MapPoint);
			AFGResourceNode* Node = World->SpawnActor<AFGResourceNode>(Blueprint, FTransform(FVector(At.X, At.Y, 0.0)));
			Node->mResourceClass = Resource;
			Node->mResourceClassOverride = nullptr;
			Node->SetResourcePurity(Shot.Purity);
			Node->mIsOccupied = Shot.bClaimed;
			Scannable.insert(Domain::ResourceId{TCHAR_TO_UTF8(*Resource->GetPathName())});
			if (!First)
			{
				First = Domain::NodeId{TCHAR_TO_UTF8(*Node->GetPathName())};
			}
			else if (Shot.bClaimed && !Built)
			{
				// A Miner Mk.2 on the claimed iron node, overclocked, for Extractor Telemetry.
				Built = FFSExtractorRead{
					.Node = Domain::NodeId{TCHAR_TO_UTF8(*Node->GetPathName())},
					.Building = LoadClass<UObject>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/MinerMk2/Build_MinerMk2.Build_MinerMk2_C")),
				};
				Built->Reading.Clock = 1.5;
				Built->Reading.PowerShards = 1;
			}
			if (Shot.bSeen)
			{
				Seen.push_back(Domain::NodeId{TCHAR_TO_UTF8(*Node->GetPathName())});
			}
		}
		std::vector<FFSFind> Finds;
		for (const FSShots::FShotFind& Shot : FSShots::Finds)
		{
			FFSFind Find;
			Find.Node.Id = Domain::NodeId{std::string("Find.") + Shot.Resource};
			Find.Node.Resource = Domain::ResourceId{Shot.Resource};
			Find.Node.Kind = Shot.Kind;
			Find.Node.Location = State.WorldPointOf(Shot.MapPoint);
			Find.Node.Claimed = Shot.bTaken;
			Find.bCrashSite = Shot.Kind == Domain::NodeKind::CrashSite;
			Finds.push_back(Find);
			Scannable.insert(Find.Node.Resource);
		}
		Survey->UseFinds(Finds);
		Survey->UseResearch(Domain::ResearchDone::Everything());
		Survey->UseScannable(Scannable);
		Survey->RefreshNodes();
		Survey->RefreshFinds();
		Survey->UseExtractors(Built ? std::vector<FFSExtractorRead>{*Built} : std::vector<FFSExtractorRead>{});
		Survey->RefreshExtractors();
		(void)Survey->SeeNodes(Seen);
		FFSSpecPurse Payer;
		Payer.CouponCount = 20;
		for (const int32 Column : {2, 3})
		{
			for (const int32 Row : {2, 3})
			{
				(void)Station->Chart(*Domain::Tile::At(Column, Row), Payer);
			}
		}
		return First;
	}
END_DEFINE_SPEC(FFSShotsSpec)

void FFSShotsSpec::Define()
{
	BeforeEach([this]()
	{
		FFSContentRegistration::OnPostEngineInit();
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Survey = World->SpawnActor<AFSSurveySubsystem>();
		Station = World->SpawnActor<AFSSurveyStation>();
	});
	AfterEach([this]() { World->DestroyWorld(false); });

	It("station", [this]()
	{
		const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station);
		const std::optional<Domain::NodeId> First = Furnish(*Screen->MapState());
		Reveal(*Screen->MapState());
		Screen->Map()->Refresh(1.f);
		FSShots::Shoot(*this, Screen, TEXT("station-unpowered"));
		Station->mHasPower = true;
		FSShots::Shoot(*this, Screen, TEXT("station"));
		// A node selected, with its tile: the selection outline and ring.
		if (First)
		{
			Screen->MapState()->SelectedNode = First;
			Screen->MapState()->SelectedTile = Domain::Tile::At(2, 2);
		}
		FSShots::Shoot(*this, Screen, TEXT("station-selected"));

		// The cursor over the pure iron node: its tooltip. The map widget spans the screen but
		// the side panels; Shoot lays it out at 1920 x 1080, so ask the map where the node is.
		if (First)
		{
			const FVector2D MapSize = Screen->Map()->GetCachedGeometry().GetLocalSize();
			const Domain::Node* Node = Screen->MapState()->FindNode(*First);
			if (Node && MapSize.X > 0.0)
			{
				const FVector2D At = Screen->MapState()->View.ToLocal(Screen->MapState()->MapPointOf(Node->Location), MapSize);
				Screen->Map()->HoverAt(At, MapSize);
				FSShots::Shoot(*this, Screen, TEXT("station-tooltip"));
			}
			// Over the claimed iron node, with its miner read.
			const Domain::Node* Claimed = Built ? Screen->MapState()->FindNode(Built->Node) : nullptr;
			if (Claimed && MapSize.X > 0.0)
			{
				Screen->MapState()->SelectedNode = Claimed->Id;
				Screen->Map()->Refresh(1.f);
				const FVector2D At = Screen->MapState()->View.ToLocal(Screen->MapState()->MapPointOf(Claimed->Location), MapSize);
				Screen->Map()->HoverAt(At, MapSize);
				FSShots::Shoot(*this, Screen, TEXT("station-telemetry-tooltip"));
			}
			// And over the Somersloop.
			const Domain::Node* Find = Screen->MapState()->FindNode(Domain::NodeId{std::string("Find.") + FSShots::Finds[0].Resource});
			if (Find && MapSize.X > 0.0)
			{
				Screen->MapState()->SelectedNode = Find->Id;
				const FVector2D At = Screen->MapState()->View.ToLocal(Screen->MapState()->MapPointOf(Find->Location), MapSize);
				Screen->Map()->HoverAt(At, MapSize);
				FSShots::Shoot(*this, Screen, TEXT("station-find-tooltip"));
			}
		}
	});

	It("station charting a tile", [this]()
	{
		const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station);
		Furnish(*Screen->MapState());
		Reveal(*Screen->MapState());
		Station->mHasPower = true;
		Screen->Map()->Refresh(1.f);
		// B3 charted while the screen looks. Shoot draws four frames of 1/30 s, so the beam is a
		// little under halfway down the tile: past the iron node, short of the copper one.
		FFSSpecPurse Payer;
		Payer.CouponCount = 100;
		TestTrue(TEXT("B3 charted"), Station->Chart(*Domain::Tile::At(1, 2), Payer) == Application::ChartResult::Charted);
		Screen->Map()->Refresh(0.f);
		Screen->Map()->Refresh(0.85f);
		FSShots::Shoot(*this, Screen, TEXT("station-charting"));
		// The beam done, the fresh picture glowing as it settles.
		Screen->Map()->Refresh(1.f);
		FSShots::Shoot(*this, Screen, TEXT("station-charting-glow"));
	});

	It("payment", [this]()
	{
		const TSharedRef<FFSSpecPurse> Carried = MakeShared<FFSSpecPurse>();
		const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station).Purse(Carried);
		Furnish(*Screen->MapState());
		World->SpawnActor<AFGBuildableSpaceElevator>(AFGBuildableSpaceElevator::StaticClass(), FTransform(FVector(500.0, 0.0, 0.0)));
		Station->mHasPower = true;
		Screen->Map()->Refresh(10.f);

		// Charting B2 with 3 coupons: short of the price.
		Carried->CouponCount = 3;
		Screen->MapState()->SelectedTile = Domain::Tile::At(1, 1);
		Screen->OpenChartPayment();
		FSShots::Shoot(*this, Screen, TEXT("pay-chart-short"));
		Screen->ClosePayment();

		// A sweep for iron and copper, with two shards.
		Carried->ShardCount = 2;
		Screen->MapState()->SweepChoice = {
			Domain::ResourceId{"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"},
			Domain::ResourceId{"/Game/FactoryGame/Resource/RawResources/OreCopper/Desc_OreCopper.Desc_OreCopper_C"}};
		Screen->OpenSweepPayment();
		FSShots::Shoot(*this, Screen, TEXT("pay-sweep"));
	});

	It("tablet", [this]()
	{
		// Furnished first: a screen reads the nodes when it opens, and again only every few seconds.
		FFSMapState Probe(false);
		Probe.Refresh(Station, 1.f);
		Furnish(Probe);
		// With Remote Sweep (Furnish buys all the research), through a powered station by the Space
		// Elevator, for a holder with one Power Shard.
		Station->mHasPower = true;
		World->SpawnActor<AFGBuildableSpaceElevator>(AFGBuildableSpaceElevator::StaticClass(), FTransform(FVector(500.0, 0.0, 0.0)));
		const TSharedRef<FFSSpecPurse> Carried = MakeShared<FFSSpecPurse>();
		Carried->ShardCount = 1;
		const TSharedRef<SFSTabletScreen> Screen = SNew(SFSTabletScreen).WorldContext(Station).Purse(Carried);
		Reveal(*Screen->MapState());
		Screen->MapState()->SweepChoice = {
			Domain::ResourceId{"/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C"},
			Domain::ResourceId{"/Game/FactoryGame/Prototype/WAT/Desc_WAT2.Desc_WAT2_C"}};
		FSShots::Shoot(*this, Screen, TEXT("tablet"));
		Screen->OpenSweepPayment();
		TestTrue(TEXT("the tablet's payment open"), Screen->Payment().IsValid());
		FSShots::Shoot(*this, Screen, TEXT("tablet-pay-sweep"));
	});

	It("tablet in the hand", [this]()
	{
		FFSMapState Probe(false);
		Probe.Refresh(Station, 1.f);
		Furnish(Probe);
		// A player in the charted middle, a walk north-west of the station, looking north-east.
		const FVector2D Station = Probe.MapPointOf(Domain::WorldPoint{0.0, 0.0});
		const Domain::WorldPoint At = Probe.WorldPointOf(Station + FVector2D(-0.035, -0.025));
		APlayerController* Player = World->SpawnActor<APlayerController>();
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Player->SetPawn(World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform(FVector(At.X, At.Y, 0.0)), Always));
		Player->SetControlRotation(FRotator(0.0, -45.0, 0.0));

		// A route: the node nearest the player, then the station, then a spot 1.5 km south-east.
		AFSSurveyTablet* Tablet = World->SpawnActor<AFSSurveyTablet>();
		const Domain::Node* Nearest = nullptr;
		for (const Domain::Node& Node : Survey->Nodes())
		{
			if (!Nearest || Domain::DistanceCm(At, Node.Location) < Domain::DistanceCm(At, Nearest->Location))
			{
				Nearest = &Node;
			}
		}
		if (Nearest)
		{
			Tablet->AddWaypoint({Nearest->Location, Nearest->Id});
		}
		Tablet->AddWaypoint({{0.0, 0.0}, {}});
		Tablet->AddWaypoint({{110000.0, 110000.0}, {}});

		// What its glass shows as it is carried, at the size it is drawn.
		FFSTabletLiveScreen Live(Player);
		Reveal(*Live.MapState());
		Live.Draw(0.1f, Tablet->CurrentRoute());
		FSShots::Shoot(*this, Live.Widget(), TEXT("tablet-hand"), FFSTabletLiveScreen::Size);
		// With the next waypoint beyond the glass, a mark on the rim points to it.
		Domain::Route Far;
		(void)Far.Add({{At.X + 70000.0, At.Y + 40000.0}, {}});
		Live.Draw(0.1f, Far);
		FSShots::Shoot(*this, Live.Widget(), TEXT("tablet-hand-far"), FFSTabletLiveScreen::Size);

		// And the map it opens.
		const TSharedRef<SFSTabletScreen> Opened = SNew(SFSTabletScreen).Player(Player).Tablet(Tablet);
		Reveal(*Opened->MapState());
		FSShots::Shoot(*this, Opened, TEXT("tablet-opened"));
	});
}

#endif

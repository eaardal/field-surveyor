// The Survey Map: where its view puts the map, and what a click selects.

#include "Presentation/FSMapView.h"

#include "Buildables/FGBuildableSpaceElevator.h"
#include "Engine/World.h"
#include "GameObjects/FSContentRegistration.h"
#include "GameObjects/FSSurveyStation.h"
#include "Tests/FSSpecPurse.h"
#include "Misc/AutomationTest.h"
#include "Presentation/SFSFlowsheetPanel.h"
#include "Presentation/SFSPaymentDialog.h"
#include "Presentation/SFSPrintChooser.h"
#include "Presentation/FSMapState.h"
#include "Presentation/FSRevealedMapImage.h"
#include "Presentation/SFSSurveyMap.h"
#include "Presentation/SFSSurveyScreen.h"
#include "Resources/FGItemDescriptor.h"
#include "Resources/FGResourceNode.h"
#include "Survey/FSSurveySubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace FieldSurveyor;

namespace
{
	const FVector2D MapWidget(600.0, 400.0);
	const Domain::ResourceId MappedIron{"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"};
}

BEGIN_DEFINE_SPEC(FFSSurveyMapSpec, "FieldSurveyor.SurveyMap",
                  EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	UWorld* World = nullptr;
	AFSSurveySubsystem* Survey = nullptr;
	AFSSurveyStation* Station = nullptr;
END_DEFINE_SPEC(FFSSurveyMapSpec)

void FFSSurveyMapSpec::Define()
{
	Describe("view", [this]()
	{
		It("fits the whole map in the widget's shorter side, centred", [this]()
		{
			const FFSMapView View;
			TestEqual(TEXT("north-west corner"), View.ToLocal(FVector2D(0.0, 0.0), MapWidget), FVector2D(100.0, 0.0));
			TestEqual(TEXT("south-east corner"), View.ToLocal(FVector2D(1.0, 1.0), MapWidget), FVector2D(500.0, 400.0));
			TestEqual(TEXT("back again"), View.ToMap(FVector2D(300.0, 200.0), MapWidget), FVector2D(0.5, 0.5));
		});

		It("zooms about the cursor, keeping the point under it", [this]()
		{
			FFSMapView View;
			const FVector2D Cursor(200.0, 100.0);
			const FVector2D Under = View.ToMap(Cursor, MapWidget);
			View.ZoomAt(Cursor, MapWidget, 2.0);
			TestEqual(TEXT("zoomed"), View.Zoom, 2.0);
			TestTrue(TEXT("same point under the cursor"), View.ToMap(Cursor, MapWidget).Equals(Under, 1e-9));
		});

		It("zooms no further out than the whole map, and pans no further than its edge", [this]()
		{
			FFSMapView View;
			View.ZoomAt(FVector2D(300.0, 200.0), MapWidget, 0.5);
			TestEqual(TEXT("whole map"), View.Zoom, 1.0);
			View.PanBy(FVector2D(5000.0, 0.0), MapWidget);
			TestEqual(TEXT("centre kept on the map"), View.Centre.X, 0.0);
		});

		It("turns the map so that its heading points up the widget, and back", [this]()
		{
			FFSMapView View;
			View.Zoom = 4.0;
			// Facing east: what lies east of the centre shows straight above it, north to its left.
			View.Heading = 90.0;
			const FVector2D Middle(300.0, 200.0);
			const FVector2D East = View.ToLocal(View.Centre + FVector2D(0.1, 0.0), MapWidget);
			const FVector2D North = View.ToLocal(View.Centre + FVector2D(0.0, -0.1), MapWidget);
			TestTrue(TEXT("east is up"), FMath::IsNearlyEqual(East.X, Middle.X, 1e-6) && East.Y < Middle.Y);
			TestTrue(TEXT("north is to the left"), FMath::IsNearlyEqual(North.Y, Middle.Y, 1e-6) && North.X < Middle.X);
			TestTrue(TEXT("a direction turns the same way"),
			         View.ToLocalDirection(FVector2D(1.0, 0.0)).Equals(FVector2D(0.0, -1.0), 1e-9));
			const FVector2D Point(0.47, 0.61);
			TestTrue(TEXT("back again"), View.ToMap(View.ToLocal(Point, MapWidget), MapWidget).Equals(Point, 1e-9));
			// Dragging the map down the widget moves the view up it: the way the player faces.
			const FVector2D Before = View.Centre;
			View.PanBy(FVector2D(0.0, 40.0), MapWidget);
			TestTrue(TEXT("drags along the heading"), View.Centre.X > Before.X && FMath::IsNearlyEqual(View.Centre.Y, Before.Y, 1e-9));
		});
	});

	Describe("fog of war", [this]()
	{
		It("is dark where hidden and clear where revealed, a brush per tile", [this]()
		{
			FFSRevealedMapImage Image;
			TestNull(TEXT("nothing before the first update"), Image.TileBrush(*Domain::Tile::At(0, 0)));
			const Domain::RevealedMap Revealed{.Resolution = 2, .Revealed = {255, 0, 128, 0}};
			Image.Update(Revealed);
			if (!TestEqual(TEXT("a pixel a cell"), Image.Pixels().Num(), 4))
			{
				return;
			}
			TestEqual(TEXT("revealed: clear"), static_cast<int32>(Image.Pixels()[0].A), 0);
			TestEqual(TEXT("hidden: dark"), static_cast<int32>(Image.Pixels()[1].A), 255);
			TestEqual(TEXT("half"), static_cast<int32>(Image.Pixels()[2].A), 127);
			const FSlateBrush* Brush = Image.TileBrush(*Domain::Tile::At(5, 0));
			if (TestNotNull(TEXT("F1's brush"), Brush))
			{
				TestTrue(TEXT("the north-east sixth"), FBox2f(Brush->GetUVRegion()).Min.Equals(FVector2f(5.f / 6.f, 0.f), 1e-4f));
			}
			// Updated in place.
			Image.Update(Domain::RevealedMap{.Resolution = 2, .Revealed = {0, 0, 0, 255}});
			TestEqual(TEXT("now hidden"), static_cast<int32>(Image.Pixels()[0].A), 255);
		});

		It("keeps a texture of its own beside another map's, as the tablet's glass and its open map do", [this]()
		{
			const Domain::RevealedMap Revealed{.Resolution = 2, .Revealed = {255, 0, 128, 0}};
			FFSRevealedMapImage Glass;
			FFSRevealedMapImage Opened;
			Glass.Update(Revealed);
			Opened.Update(Revealed);
			const UObject* GlassTexture = Glass.TileBrush(*Domain::Tile::At(0, 0))->GetResourceObject();
			const UObject* OpenedTexture = Opened.TileBrush(*Domain::Tile::At(0, 0))->GetResourceObject();
			TestTrue(TEXT("two textures"), GlassTexture != OpenedTexture);
			TestTrue(TEXT("the first still there"), IsValid(GlassTexture));
		});
	});

	Describe("on a station's screen", [this]()
	{
		BeforeEach([this]()
		{
			FFSContentRegistration::OnPostEngineInit();
			World = UWorld::CreateWorld(EWorldType::Game, false);
			Survey = World->SpawnActor<AFSSurveySubsystem>();
			Station = World->SpawnActor<AFSSurveyStation>();
			Survey->UseScannable(Domain::ResourceSet{MappedIron});
		});
		AfterEach([this]() { World->DestroyWorld(false); });

		It("selects the tile under a click", [this]()
		{
			const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station);
			const TSharedPtr<FFSMapState> State = Screen->MapState();
			TestTrue(TEXT("has the survey"), State->HasSurvey());
			// The 600 x 400 widget shows the map from x 100 to 500: the north-west tile is A1.
			Screen->Map()->SelectAt(FVector2D(110.0, 10.0), MapWidget);
			TestTrue(TEXT("A1"), State->SelectedTile.has_value() && State->SelectedTile->Index() == 0);
			Screen->Map()->SelectAt(FVector2D(490.0, 390.0), MapWidget);
			TestTrue(TEXT("F6"), State->SelectedTile.has_value() && State->SelectedTile->Index() == Domain::TileCount - 1);
			TestFalse(TEXT("no node"), State->SelectedNode.has_value());
		});

		It("selects a node marker on a charted tile, and its tile with it", [this]()
		{
			UClass* Blueprint = LoadClass<AFGResourceNode>(nullptr, TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C"));
			UClass* Iron = LoadClass<UFGResourceDescriptor>(nullptr, *FString(UTF8_TO_TCHAR(MappedIron.Value().c_str())));
			if (!TestNotNull(TEXT("node blueprint"), Blueprint) || !TestNotNull(TEXT("iron"), Iron))
			{
				return;
			}
			const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station);
			const TSharedPtr<FFSMapState> State = Screen->MapState();
			// A node in the middle of the map, on a charted tile.
			const FVector2D Middle = FVector2D(0.5, 0.5);
			const Domain::WorldPoint At = State->WorldPointOf(Middle + FVector2D(0.01, 0.01));
			AFGResourceNode* Node = World->SpawnActor<AFGResourceNode>(Blueprint, FTransform(FVector(At.X, At.Y, 0.0)));
			Node->mResourceClass = Iron;
			Node->mResourceClassOverride = nullptr;
			Survey->RefreshNodes();
			const Domain::Tile Tile = *State->Grid->TileAt(At);
			FFSSpecPurse Payer;
			Payer.CouponCount = 5;
			(void)Station->Chart(Tile, Payer);
			Screen->Map()->Refresh(1.f);

			const FVector2D Local = State->View.ToLocal(State->MapPointOf(At), MapWidget);
			Screen->Map()->SelectAt(Local + FVector2D(2.0, -2.0), MapWidget);
			TestTrue(TEXT("the node"), State->SelectedNode.has_value());
			TestTrue(TEXT("its tile"), State->SelectedTile.has_value() && *State->SelectedTile == Tile);
			TestEqual(TEXT("counted"), State->Counts[MappedIron].Total(), 1);

			// The cursor over it shows its tooltip, with what a miner gets from it.
			Screen->Map()->HoverAt(Local + FVector2D(2.0, -2.0), MapWidget);
			TestTrue(TEXT("hovered"), State->HoveredNode == State->SelectedNode);
			if (const Domain::Node* Hovered = State->HoveredNode ? State->FindNode(*State->HoveredNode) : nullptr)
			{
				const std::vector<Domain::ExtractionRow> Rows = State->ExtractionFor(*Hovered);
				TestEqual(TEXT("three miners"), static_cast<int32>(Rows.size()), 3);
			}
			Screen->Map()->HoverAt(Local + FVector2D(60.0, 60.0), MapWidget);
			TestFalse(TEXT("nothing under the cursor"), State->HoveredNode.has_value());

			// Nor once the filter hides it.
			State->Filter.Hidden = {MappedIron};
			Screen->Map()->SelectAt(Local, MapWidget);
			TestFalse(TEXT("hidden by the filter"), State->SelectedNode.has_value());

			// Or by its purity's column, unticked.
			State->Filter.Hidden.clear();
			Screen->Map()->SelectAt(Local + FVector2D(2.0, -2.0), MapWidget);
			const Domain::Node* Shown = State->SelectedNode ? State->FindNode(*State->SelectedNode) : nullptr;
			if (TestNotNull(TEXT("shown again"), Shown))
			{
				const Domain::Purity Purity = Shown->Purity;
				State->Filter.ShowPurity(Purity, false);
				Screen->Map()->SelectAt(Local + FVector2D(2.0, -2.0), MapWidget);
				TestFalse(TEXT("hidden by its purity"), State->SelectedNode.has_value());
				TestEqual(TEXT("still counted"), State->Counts[MappedIron].Total(), 1);
			}
		});

		It("lays the game's fog of war over uncharted tiles, clear where the player has been", [this]()
		{
			const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station);
			const TSharedPtr<FFSMapState> State = Screen->MapState();
			TestNull(TEXT("no fog of war in the editor"), State->RevealedFog(*Domain::Tile::At(0, 0)));

			// One cell a tile: the north-west tile uncovered, the rest hidden.
			Domain::RevealedMap Revealed{.Resolution = Domain::GridSize,
			                             .Revealed = std::vector<std::uint8_t>(Domain::TileCount, 0)};
			Revealed.Revealed[0] = 255;
			State->UseRevealedMap(Revealed);
			TestNotNull(TEXT("fog over A1"), State->RevealedFog(*Domain::Tile::At(0, 0)));
			TestNotNull(TEXT("fog over F6"), State->RevealedFog(*Domain::Tile::At(5, 5)));
			Screen->Map()->Refresh(5.f);
			TestNotNull(TEXT("kept: the game's is not read over it"), State->RevealedFog(*Domain::Tile::At(0, 0)));
		});

		It("opens a chooser of the Flowsheet Prints the player carries on Insert print", [this]()
		{
			const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station);
			const TSharedPtr<FFSMapState> State = Screen->MapState();
			TArray<FFSCarriedPrint> Carried;
			FSCarriedPrints::Count(Carried, TEXT("6c2e8f2b-4f1f-9ca1-321c-16952cbf63fc"), false);
			FSCarriedPrints::Count(Carried, TEXT("49ded0b5-4eed-7724-ccb7-96bfcedb64b0"), true);
			FSCarriedPrints::Count(Carried, TEXT("6c2e8f2b-4f1f-9ca1-321c-16952cbf63fc"), false);
			if (!TestEqual(TEXT("two Flowsheets"), Carried.Num(), 2))
			{
				return;
			}
			TestEqual(TEXT("two prints of the first"), Carried[0].Count, 2);
			TestTrue(TEXT("the second in hand"), Carried[1].bInHand && !Carried[0].bInHand);
			State->UseCarriedPrints(Carried);
			Screen->Map()->Refresh(5.f);
			TestEqual(TEXT("kept: the player's are not read over them"), State->CarriedPrints.Num(), 2);
			TestEqual(TEXT("named by the start of the id without Field Architect's names"),
			          State->FlowsheetName(Domain::FlowsheetId{"6c2e8f2b-4f1f-9ca1-321c-16952cbf63fc"}), FString(TEXT("Flowsheet 6c2e8f2b")));

			Screen->OpenPrintChooser();
			if (!TestTrue(TEXT("chooser open"), Screen->PrintChooser().IsValid()))
			{
				return;
			}
			TestEqual(TEXT("one row a Flowsheet"), Screen->PrintChooser()->RowCount(), 2);
			Screen->PrintChooser()->Choose(1);
			TestFalse(TEXT("closed once chosen"), Screen->PrintChooser().IsValid());
			Screen->OpenPrintChooser();
			Screen->PrintChooser()->Cancel();
			TestFalse(TEXT("closed on cancel"), Screen->PrintChooser().IsValid());
		});

		It("says why it cannot name the print in the tray", [this]()
		{
			const TSharedPtr<FFSMapState> State = MakeShared<FFSMapState>(true);
			const TSharedRef<SFSFlowsheetPanel> Panel = SNew(SFSFlowsheetPanel).State(State).Station(Station);
			TestFalse(TEXT("empty tray: no problem"), Panel->IsTrayProblem());
			TestTrue(TEXT("empty tray"), Panel->TrayText().ToString().Contains(TEXT("empty")));
			// An item of some class: the starter project's FInventoryItem constructor is a stub.
			FInventoryItem Print;
			if (FObjectPropertyBase* ItemClass = FindFProperty<FObjectPropertyBase>(FInventoryItem::StaticStruct(), TEXT("ItemClass")))
			{
				ItemClass->SetObjectPropertyValue_InContainer(&Print, UFGItemDescriptor::StaticClass());
			}
			Station->SetPrint(Print);
			State->PrintFlowsheet = TEXT("6c2e8f2b-4f1f-9ca1-321c-16952cbf63fc");
			TestTrue(TEXT("a print it cannot name"), Panel->IsTrayProblem());
			TestTrue(TEXT("Field Architect cannot describe"), Panel->TrayText().ToString().Contains(TEXT("can't share")));
			Station->SetPrint(FInventoryItem());
		});

		It("hides the Flowsheet section without Field Architect", [this]()
		{
			// The starter project has no Field Architect.
			const TSharedPtr<FFSMapState> State = MakeShared<FFSMapState>(true);
			const TSharedRef<SFSFlowsheetPanel> Panel = SNew(SFSFlowsheetPanel).State(State).Station(Station);
			TestFalse(TEXT("no Field Architect"), State->HasFieldArchitect());
			TestTrue(TEXT("hidden"), Panel->SectionVisibility() == EVisibility::Collapsed);
		});

		It("is off without power, saying so, and closes its dialogs when the power goes", [this]()
		{
			const TSharedRef<FFSSpecPurse> Carried = MakeShared<FFSSpecPurse>();
			const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station).Purse(Carried);
			Station->mHasPower = false;
			TestFalse(TEXT("off"), Screen->IsPowered());
			Station->mHasPower = true;
			TestTrue(TEXT("on"), Screen->IsPowered());
			Screen->MapState()->SelectedTile = Domain::Tile::At(1, 1);
			Screen->OpenChartPayment();
			TestTrue(TEXT("dialog open"), Screen->Payment().IsValid());
			Station->mHasPower = false;
			Screen->Tick(FGeometry(), 0.0, 0.1f);
			TestFalse(TEXT("dialog closed with the power"), Screen->Payment().IsValid());
		});

		It("ticks the resources it sweeps for on in the map's list", [this]()
		{
			const TSharedRef<FFSSpecPurse> Carried = MakeShared<FFSSpecPurse>();
			Carried->ShardCount = 1;
			Survey->UseScannable(Domain::ResourceSet{MappedIron});
			World->SpawnActor<AFGBuildableSpaceElevator>(AFGBuildableSpaceElevator::StaticClass(), FTransform(FVector(500.0, 0.0, 0.0)));
			Station->mHasPower = true;
			const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station).Purse(Carried);
			Screen->Map()->Refresh(10.f);
			Screen->MapState()->Filter.Hidden = {MappedIron};
			Screen->MapState()->SweepChoice = {MappedIron};
			Screen->OpenSweepPayment();
			if (!TestTrue(TEXT("dialog open"), Screen->Payment().IsValid()))
			{
				return;
			}
			TestTrue(TEXT("a shard pays"), Screen->Payment()->CanPay());
			Screen->Payment()->Pay();
			TestFalse(TEXT("iron ticked on"), Screen->MapState()->Filter.Hidden.contains(MappedIron));
		});

		It("opens a payment dialog for charting, paid from what the player carries", [this]()
		{
			const TSharedRef<FFSSpecPurse> Carried = MakeShared<FFSSpecPurse>();
			const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station).Purse(Carried);
			Screen->MapState()->SelectedTile = Domain::Tile::At(1, 1);
			TestEqual(TEXT("the first tile costs 1"), Screen->TilePrice(), 1);
			TestTrue(TEXT("short of coupons"), Screen->CheckChart() == Application::ChartResult::NotEnoughCoupons);
			TestTrue(TEXT("the button still opens the dialog"), Screen->CanOpenChart());
			Screen->OpenChartPayment();
			if (!TestTrue(TEXT("dialog open"), Screen->Payment().IsValid()))
			{
				return;
			}
			TestFalse(TEXT("cannot pay with none"), Screen->Payment()->CanPay());
			Carried->CouponCount = 1;
			TestTrue(TEXT("can pay with 1"), Screen->Payment()->CanPay());
			Screen->Payment()->Cancel();
			TestFalse(TEXT("closed"), Screen->Payment().IsValid());
			TestEqual(TEXT("nothing taken"), Carried->CouponCount, 1);

			Screen->MapState()->SelectedTile.reset();
			TestFalse(TEXT("no tile, no dialog"), Screen->CanOpenChart());
		});

		It("opens a payment dialog for a sweep only when nothing but payment is missing", [this]()
		{
			const TSharedRef<FFSSpecPurse> Carried = MakeShared<FFSSpecPurse>();
			const TSharedRef<SFSSurveyScreen> Screen = SNew(SFSSurveyScreen).Station(Station).Purse(Carried);
			Screen->Map()->Refresh(1.f);
			Screen->MapState()->SweepChoice = {MappedIron};
			TestFalse(TEXT("no uplink: no dialog"), Screen->CanOpenSweep());

			World->SpawnActor<AFGBuildableSpaceElevator>(AFGBuildableSpaceElevator::StaticClass(), FTransform(FVector(500.0, 0.0, 0.0)));
			Station->mHasPower = true;
			Screen->Map()->Refresh(10.f);
			TestTrue(TEXT("no power shard"), Screen->CheckSweep() == Application::SweepResult::NoPowerShard);
			TestTrue(TEXT("the dialog shows what is missing"), Screen->CanOpenSweep());
			Screen->OpenSweepPayment();
			if (!TestTrue(TEXT("dialog open"), Screen->Payment().IsValid()))
			{
				return;
			}
			TestFalse(TEXT("cannot pay"), Screen->Payment()->CanPay());
			Carried->ShardCount = 1;
			TestTrue(TEXT("a shard pays"), Screen->Payment()->CanPay());
		});
	});
}

#endif

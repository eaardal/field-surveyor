// The Survey Map: where its view puts the map, and what a click selects.

#include "Presentation/FSMapView.h"

#include "Buildables/FGBuildableSpaceElevator.h"
#include "Engine/World.h"
#include "GameObjects/FSContentRegistration.h"
#include "GameObjects/FSSurveyStation.h"
#include "Misc/AutomationTest.h"
#include "Presentation/FSMapState.h"
#include "Presentation/SFSSurveyMap.h"
#include "Presentation/SFSSurveyScreen.h"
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
			Station->AddCoupons(5);
			(void)Station->Chart(Tile);
			Screen->Map()->Refresh(1.f);

			const FVector2D Local = State->View.ToLocal(State->MapPointOf(At), MapWidget);
			Screen->Map()->SelectAt(Local + FVector2D(2.0, -2.0), MapWidget);
			TestTrue(TEXT("the node"), State->SelectedNode.has_value());
			TestTrue(TEXT("its tile"), State->SelectedTile.has_value() && *State->SelectedTile == Tile);
			TestEqual(TEXT("counted"), State->Counts[MappedIron].Total(), 1);

			// Nor once the filter hides it.
			State->Filter.Hidden = {MappedIron};
			Screen->Map()->SelectAt(Local, MapWidget);
			TestFalse(TEXT("hidden by the filter"), State->SelectedNode.has_value());
		});
	});
}

#endif

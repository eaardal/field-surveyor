// The Field Survey research in the MAM: its research items, and the tree that lays them out.

#include "GameObjects/FSResearch.h"

#include "AvailabilityDependencies/FGSchematicPurchasedDependency.h"
#include "FGResearchTreeNode.h"
#include "FSGameWorldModule.h"
#include "GameObjects/FSContentRegistration.h"
#include "GameObjects/FSResearchTree.h"
#include "GameObjects/FSSurveyTabletDescriptor.h"
#include "Resources/FGItemDescriptor.h"
#include "Unlocks/FGUnlockInfoOnly.h"

#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

using FieldSurveyor::Domain::Research;

// Named, not anonymous: unity builds put the specs in one translation unit.
namespace FSResearchSpecData
{
	struct FExpectedCost
	{
		// Under /Game/FactoryGame/; empty for the Survey Tablet.
		FString Item;
		int32 Amount;
	};

	struct FExpected
	{
		Research Kind;
		FString Name;
		TArray<FExpectedCost> Costs;
		FIntPoint At;
		TArray<FIntPoint> Parents;
	};

	TArray<FExpected> Expected()
	{
		const FString Parts = TEXT("Resource/Parts/");
		const FString Crystal = TEXT("Resource/Environment/Crystal/");
		return {
			{Research::EfficientUpkeep1, TEXT("Efficient Upkeep I"),
			 {{Parts + TEXT("Cable/Desc_Cable.Desc_Cable_C"), 200}, {Parts + TEXT("CopperSheet/Desc_CopperSheet.Desc_CopperSheet_C"), 100}},
			 {1, 0}, {}},
			{Research::EfficientUpkeep2, TEXT("Efficient Upkeep II"),
			 {{Parts + TEXT("HighSpeedWire/Desc_HighSpeedWire.Desc_HighSpeedWire_C"), 200},
			  {Parts + TEXT("CircuitBoardHighSpeed/Desc_CircuitBoardHighSpeed.Desc_CircuitBoardHighSpeed_C"), 25}},
			 {1, 1}, {{1, 0}}},
			{Research::LongPersistencePhosphor, TEXT("Long-Persistence Phosphor"),
			 {{Parts + TEXT("Silica/Desc_Silica.Desc_Silica_C"), 200}, {Parts + TEXT("QuartzCrystal/Desc_QuartzCrystal.Desc_QuartzCrystal_C"), 50}},
			 {2, 0}, {}},
			{Research::ExtractorTelemetry, TEXT("Extractor Telemetry"),
			 {{Crystal + TEXT("Desc_CrystalShard.Desc_CrystalShard_C"), 1}, {Parts + TEXT("CircuitBoard/Desc_CircuitBoard.Desc_CircuitBoard_C"), 50},
			  {Parts + TEXT("HighSpeedWire/Desc_HighSpeedWire.Desc_HighSpeedWire_C"), 100}},
			 {3, 0}, {}},
			{Research::RemoteSweep, TEXT("Remote Sweep"),
			 {{FString(), 1}, {Parts + TEXT("CrystalOscillator/Desc_CrystalOscillator.Desc_CrystalOscillator_C"), 25},
			  {Parts + TEXT("HighSpeedWire/Desc_HighSpeedWire.Desc_HighSpeedWire_C"), 100}},
			 {3, 1}, {{3, 0}}},
			{Research::SlugSignatures, TEXT("Slug Signatures"),
			 {{Crystal + TEXT("Desc_Crystal.Desc_Crystal_C"), 1}, {Crystal + TEXT("Desc_Crystal_mk2.Desc_Crystal_mk2_C"), 1},
			  {Parts + TEXT("QuartzCrystal/Desc_QuartzCrystal.Desc_QuartzCrystal_C"), 50}, {Parts + TEXT("Wire/Desc_Wire.Desc_Wire_C"), 200}},
			 {4, 0}, {}},
			{Research::CrashSiteTriangulation, TEXT("Crash Site Triangulation"),
			 {{TEXT("Resource/Environment/CrashSites/Desc_HardDrive.Desc_HardDrive_C"), 1},
			  {Parts + TEXT("CrystalOscillator/Desc_CrystalOscillator.Desc_CrystalOscillator_C"), 100},
			  {Parts + TEXT("Motor/Desc_Motor.Desc_Motor_C"), 50}},
			 {5, 0}, {}},
			{Research::MercerResonance, TEXT("Mercer Resonance"),
			 {{TEXT("Prototype/WAT/Desc_WAT2.Desc_WAT2_C"), 3}, {Parts + TEXT("SAMIngot/Desc_SAMIngot.Desc_SAMIngot_C"), 50},
			  {Parts + TEXT("CrystalOscillator/Desc_CrystalOscillator.Desc_CrystalOscillator_C"), 25}},
			 {6, 0}, {}},
			{Research::SomersloopResonance, TEXT("Somersloop Resonance"),
			 {{TEXT("Prototype/WAT/Desc_WAT1.Desc_WAT1_C"), 1}, {Parts + TEXT("SAMFluctuator/Desc_SAMFluctuator.Desc_SAMFluctuator_C"), 10},
			  {Parts + TEXT("CrystalOscillator/Desc_CrystalOscillator.Desc_CrystalOscillator_C"), 50}},
			 {6, 1}, {{6, 0}}},
		};
	}

	// A node's data, read back from the game's Blueprint struct.
	struct FNodeData
	{
		UClass* Schematic = nullptr;
		FIntPoint At = FIntPoint(-1, -1);
		TArray<FIntPoint> Parents;
		TMap<FIntPoint, TArray<FIntPoint>> Roads;
	};

	FProperty* Field(const UStruct* Struct, const TCHAR* Name)
	{
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			if (It->GetAuthoredName() == Name)
			{
				return *It;
			}
		}
		return nullptr;
	}

	FIntPoint PointAt(const UStruct* Point, const void* Value)
	{
		auto Read = [&](const TCHAR* Name) -> int32
		{
			const FNumericProperty* Number = CastField<FNumericProperty>(Field(Point, Name));
			if (!Number)
			{
				return -1;
			}
			const void* At = Number->ContainerPtrToValuePtr<void>(Value);
			return Number->IsFloatingPoint() ? FMath::RoundToInt(Number->GetFloatingPointPropertyValue(At))
			                                 : static_cast<int32>(Number->GetSignedIntPropertyValue(At));
		};
		return FIntPoint(Read(TEXT("X")), Read(TEXT("Y")));
	}

	TArray<FIntPoint> PointsAt(const FArrayProperty* Array, const void* Value)
	{
		TArray<FIntPoint> Points;
		const FStructProperty* Inner = Array ? CastField<FStructProperty>(Array->Inner) : nullptr;
		if (!Inner)
		{
			return Points;
		}
		FScriptArrayHelper Helper(Array, Value);
		for (int32 Index = 0; Index < Helper.Num(); ++Index)
		{
			Points.Add(PointAt(Inner->Struct, Helper.GetRawPtr(Index)));
		}
		return Points;
	}

	FNodeData Read(const UFGResearchTreeNode* Node)
	{
		FNodeData Out;
		const FStructProperty* Data = Node ? FindFProperty<FStructProperty>(Node->GetClass(), TEXT("mNodeDataStruct")) : nullptr;
		if (!Data)
		{
			return Out;
		}
		const void* Value = Data->ContainerPtrToValuePtr<void>(Node);
		if (const FObjectPropertyBase* Schematic = CastField<FObjectPropertyBase>(Field(Data->Struct, TEXT("Schematic"))))
		{
			Out.Schematic = Cast<UClass>(Schematic->GetObjectPropertyValue_InContainer(Value));
		}
		if (const FStructProperty* At = CastField<FStructProperty>(Field(Data->Struct, TEXT("Coordinates"))))
		{
			Out.At = PointAt(At->Struct, At->ContainerPtrToValuePtr<void>(Value));
		}
		if (const FArrayProperty* Parents = CastField<FArrayProperty>(Field(Data->Struct, TEXT("Parents"))))
		{
			Out.Parents = PointsAt(Parents, Parents->ContainerPtrToValuePtr<void>(Value));
		}
		const FMapProperty* Roads = CastField<FMapProperty>(Field(Data->Struct, TEXT("ChildrenAndRoads")));
		const FStructProperty* Key = Roads ? CastField<FStructProperty>(Roads->KeyProp) : nullptr;
		const FStructProperty* Road = Roads ? CastField<FStructProperty>(Roads->ValueProp) : nullptr;
		const FArrayProperty* Tiles = Road ? CastField<FArrayProperty>(Field(Road->Struct, TEXT("Points"))) : nullptr;
		if (Key && Tiles)
		{
			FScriptMapHelper Helper(Roads, Roads->ContainerPtrToValuePtr<void>(Value));
			for (FScriptMapHelper::FIterator It(Helper); It; ++It)
			{
				Out.Roads.Add(PointAt(Key->Struct, Helper.GetKeyPtr(It)),
				              PointsAt(Tiles, Tiles->ContainerPtrToValuePtr<void>(Helper.GetValuePtr(It))));
			}
		}
		return Out;
	}

	int32 AmountOf(const TArray<FItemAmount>& Amounts, const FString& Item)
	{
		const UClass* Class = Item.IsEmpty() ? UFSSurveyTabletDescriptor::StaticClass()
		                                     : LoadClass<UFGItemDescriptor>(nullptr, *(TEXT("/Game/FactoryGame/") + Item));
		const FItemAmount* Found = Amounts.FindByPredicate([Class](const FItemAmount& Each) { return Class && Each.ItemClass == Class; });
		return Found ? Found->Amount : 0;
	}

}

BEGIN_DEFINE_SPEC(FFSResearchSpec, "FieldSurveyor.Research",
                  EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	// The research that must be bought before this one, by class name.
	static TArray<FString> Before(Research Kind)
	{
		TArray<FString> Names;
		for (const UFGAvailabilityDependency* Dependency : GetDefault<UFSResearch>(UFSResearch::ClassOf(Kind))->mSchematicDependencies)
		{
			if (const UFGSchematicPurchasedDependency* Purchased = Cast<UFGSchematicPurchasedDependency>(Dependency))
			{
				for (const TSubclassOf<UFGSchematic>& Schematic : Purchased->mSchematics)
				{
					Names.Add(Schematic ? Schematic->GetName() : FString());
				}
			}
		}
		Names.Sort();
		return Names;
	}
END_DEFINE_SPEC(FFSResearchSpec)

void FFSResearchSpec::Define()
{
	using namespace FSResearchSpecData;

	BeforeEach([]()
	{
		// What the game does after engine init.
		FFSContentRegistration::OnPostEngineInit();
	});

	Describe("the research", [this]()
	{
		It("is nine research items of the MAM's, named and costing as decided", [this]()
		{
			TestEqual(TEXT("nine"), UFSResearch::All().Num(), Expected().Num());
			for (const FExpected& Each : Expected())
			{
				const UFSResearch* Defaults = GetDefault<UFSResearch>(UFSResearch::ClassOf(Each.Kind));
				const FString Name = Each.Name;
				TestTrue(Name + TEXT(": in the MAM"), Defaults->mType == ESchematicType::EST_MAM);
				TestEqual(Name + TEXT(": its name"), Defaults->mDisplayName.ToString(), Each.Name);
				TestFalse(Name + TEXT(": a description"), Defaults->mDescription.IsEmpty());
				TestEqual(Name + TEXT(": 3 s, as the game's own"), Defaults->mTimeToComplete, 3.f);
				TestEqual(Name + TEXT(": every cost"), Defaults->mCost.Num(), Each.Costs.Num());
				for (const FExpectedCost& Cost : Each.Costs)
				{
					TestEqual(Name + TEXT(": ") + (Cost.Item.IsEmpty() ? TEXT("Survey Tablet") : Cost.Item),
					          AmountOf(Defaults->mCost, Cost.Item), Cost.Amount);
				}
			}
		});

		It("shows what each changes, with an icon, in the game's info-only unlock", [this]()
		{
			TSet<const UTexture2D*> Icons;
			for (const FExpected& Each : Expected())
			{
				const UFSResearch* Defaults = GetDefault<UFSResearch>(UFSResearch::ClassOf(Each.Kind));
				const UFGUnlockInfoOnly* Info = Defaults->mUnlocks.Num() == 1 ? Cast<UFGUnlockInfoOnly>(Defaults->mUnlocks[0]) : nullptr;
				if (TestNotNull(Each.Name + TEXT(": an info-only unlock"), Info))
				{
					TestFalse(Each.Name + TEXT(": what it changes"), Info->mUnlockName.IsEmpty());
					TestFalse(Each.Name + TEXT(": described"), Info->mUnlockDescription.IsEmpty());
					TestNotNull(Each.Name + TEXT(": with an icon"), Info->mUnlockIconBig.Get());
					TestTrue(Each.Name + TEXT(": the game's own kind, held by the root"),
					         Info->GetClass()->GetName() == TEXT("BP_UnlockInfoOnly_C") && Info->IsRooted());
				}
				const UTexture2D* Icon = Cast<UTexture2D>(Defaults->mSchematicIcon.GetResourceObject());
				TestNotNull(Each.Name + TEXT(": an icon"), Icon);
				TestFalse(Each.Name + TEXT(": not another's"), Icons.Contains(Icon));
				Icons.Add(Icon);
			}
		});

		It("waits for the research before it in the tree, and for the game's analysis of the same find", [this]()
		{
			TestEqual(TEXT("Efficient Upkeep II after I"), Before(Research::EfficientUpkeep2),
			          TArray<FString>{TEXT("FSEfficientUpkeep1Research")});
			TestEqual(TEXT("Remote Sweep after Extractor Telemetry"), Before(Research::RemoteSweep),
			          TArray<FString>{TEXT("FSExtractorTelemetryResearch")});
			TestEqual(TEXT("Mercer Resonance after Mercer Sphere Analysis"), Before(Research::MercerResonance),
			          TArray<FString>{TEXT("Research_Alien_MercerSphere_C")});
			TestEqual(TEXT("Somersloop Resonance after Mercer Resonance and Somersloop Analysis"), Before(Research::SomersloopResonance),
			          TArray<FString>{TEXT("FSMercerResonanceResearch"), TEXT("Research_Alien_Somersloop_C")});
			TestTrue(TEXT("Slug Signatures at once"), Before(Research::SlugSignatures).IsEmpty());
			const UFSResearch* Somersloop = GetDefault<UFSResearch>(UFSResearch::ClassOf(Research::SomersloopResonance));
			TestTrue(TEXT("held by the root"), Somersloop->mSchematicDependencies.Num() == 1 && Somersloop->mSchematicDependencies[0]->IsRooted());
		});
	});

	Describe("the tree", [this]()
	{
		It("is Field Survey's, and opens with Field Research", [this]()
		{
			const UFSResearchTree* Tree = GetDefault<UFSResearchTree>();
			TestEqual(TEXT("its name"), Tree->mDisplayName.ToString(), FString(TEXT("Field Survey")));
			TestNotNull(TEXT("an icon"), Tree->mResearchTreeIcon.GetResourceObject());
			const UFGSchematicPurchasedDependency* Opens = Tree->mUnlockDependencies.Num() == 1
				? Cast<UFGSchematicPurchasedDependency>(Tree->mUnlockDependencies[0]) : nullptr;
			if (TestNotNull(TEXT("waits for a milestone"), Opens))
			{
				TArray<TSubclassOf<UFGSchematic>> Milestones;
				Opens->GetSchematics(Milestones);
				TestTrue(TEXT("Field Research"), Milestones.Num() == 1 && Milestones[0]->GetName() == TEXT("Schematic_1-3_C"));
			}
		});

		It("has a node of the game's kind for each research, where the plan puts it", [this]()
		{
			const TArray<TObjectPtr<UFGResearchTreeNode>>& Nodes = GetDefault<UFSResearchTree>()->mNodes;
			TestEqual(TEXT("nine"), Nodes.Num(), Expected().Num());
			for (const FExpected& Each : Expected())
			{
				const TObjectPtr<UFGResearchTreeNode>* Found = Nodes.FindByPredicate(
					[&](const UFGResearchTreeNode* Node) { return Read(Node).Schematic == UFSResearch::ClassOf(Each.Kind); });
				if (!TestNotNull(Each.Name + TEXT(": a node"), Found))
				{
					continue;
				}
				const FNodeData Data = Read(*Found);
				TestTrue(Each.Name + TEXT(": the game's node"), (*Found)->GetClass()->GetName() == TEXT("BPD_ResearchTreeNode_C"));
				TestTrue(Each.Name + TEXT(": held by the root"), (*Found)->IsRooted());
				TestEqual(Each.Name + TEXT(": where"), Data.At, Each.At);
				TestTrue(Each.Name + TEXT(": after"), Data.Parents == Each.Parents);
			}
		});

		It("runs a road from each node down to the one that follows it", [this]()
		{
			TMap<FIntPoint, FNodeData> ByPlace;
			for (const UFGResearchTreeNode* Node : GetDefault<UFSResearchTree>()->mNodes)
			{
				const FNodeData Data = Read(Node);
				ByPlace.Add(Data.At, Data);
			}
			for (const FIntPoint& Parent : {FIntPoint(1, 0), FIntPoint(3, 0), FIntPoint(6, 0)})
			{
				const FNodeData* Data = ByPlace.Find(Parent);
				const FIntPoint Child(Parent.X, 1);
				TestTrue(FString::Printf(TEXT("(%d, 0) to (%d, 1)"), Parent.X, Parent.X),
				         Data && Data->Roads.Num() == 1 && Data->Roads.FindRef(Child) == TArray<FIntPoint>{Child});
			}
			for (const FIntPoint& Leaf : {FIntPoint(1, 1), FIntPoint(2, 0), FIntPoint(3, 1), FIntPoint(4, 0), FIntPoint(5, 0), FIntPoint(6, 1)})
			{
				const FNodeData* Data = ByPlace.Find(Leaf);
				TestTrue(FString::Printf(TEXT("none out of (%d, %d)"), Leaf.X, Leaf.Y), Data && Data->Roads.IsEmpty());
			}
		});

		It("is registered by the game world module, with its research", [this]()
		{
			const UFSGameWorldModule* Module = GetDefault<UFSGameWorldModule>();
			TestTrue(TEXT("the tree"), Module->mResearchTrees.Contains(UFSResearchTree::StaticClass()));
			for (const TSubclassOf<UFGSchematic>& Each : UFSResearch::All())
			{
				TestTrue(Each->GetName(), Module->mSchematics.Contains(Each));
			}
		});
	});
}

#endif

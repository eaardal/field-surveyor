#include "GameObjects/FSResearchTree.h"

#include "AvailabilityDependencies/FGSchematicPurchasedDependency.h"
#include "FGResearchTreeNode.h"
#include "FieldSurveyor.h"
#include "GameObjects/FSArt.h"
#include "GameObjects/FSContentRegistration.h"
#include "GameObjects/FSResearch.h"
#include "IncludeInBuild.h"

#include "Engine/Texture2D.h"
#include "Misc/OutputDeviceNull.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using FieldSurveyor::Domain::Research;

namespace FSResearchTreeLayout
{
	const TCHAR* const PurchasedDependency =
		TEXT("/Game/FactoryGame/AvailabilityDependencies/BP_SchematicPurchasedDependency.BP_SchematicPurchasedDependency_C");
	const TCHAR* const Icon = TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyStation_256.IC_FSSurveyStation_256");
	const TCHAR* const StandInIcon =
		TEXT("/Game/FactoryGame/Resource/Equipment/GemstoneScanner/UI/ObjectScanner_256.ObjectScanner_256");

	struct FRoad
	{
		FIntPoint To;
		TArray<FIntPoint> Tiles;
	};

	struct FNode
	{
		Research Kind;
		FIntPoint At;
		TArray<FIntPoint> Parents;
		TArray<FRoad> Roads;
	};

	// X across, Y down, a tile apart as in the game's own trees. The MAM draws an even column half
	// a tile lower than an odd one, so the top row zigzags. A road lists the tiles from beside its
	// node to the child's: here each child sits right below its parent.
	TArray<FNode> Nodes()
	{
		return {
			{Research::EfficientUpkeep1, {1, 0}, {}, {{{1, 1}, {{1, 1}}}}},
			{Research::EfficientUpkeep2, {1, 1}, {{1, 0}}, {}},
			{Research::LongPersistencePhosphor, {2, 0}, {}, {}},
			{Research::ExtractorTelemetry, {3, 0}, {}, {{{3, 1}, {{3, 1}}}}},
			{Research::RemoteSweep, {3, 1}, {{3, 0}}, {}},
			{Research::SlugSignatures, {4, 0}, {}, {}},
			{Research::CrashSiteTriangulation, {5, 0}, {}, {}},
			{Research::MercerResonance, {6, 0}, {}, {{{6, 1}, {{6, 1}}}}},
			{Research::SomersloopResonance, {6, 1}, {{6, 0}}, {}},
		};
	}

	// The field of a Blueprint struct named Name in the editor (its real name carries a number
	// and a GUID: "Coordinates_23_5A3D...").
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
}

UFSResearchTree::UFSResearchTree()
{
#if WITH_EDITORONLY_DATA
	mIncludeInBuilds = EIncludeInBuilds::IIB_PublicBuilds;
#endif
}

bool UFSResearchTree::FillNode(UFGResearchTreeNode* Node, TSubclassOf<UFGSchematic> Schematic, FIntPoint At,
                               const TArray<FIntPoint>& Parents, const TArray<TPair<FIntPoint, TArray<FIntPoint>>>& Roads)
{
	using namespace FSResearchTreeLayout;
	FStructProperty* Data = Node ? FindFProperty<FStructProperty>(Node->GetClass(), TEXT("mNodeDataStruct")) : nullptr;
	FProperty* SchematicField = Data ? Field(Data->Struct, TEXT("Schematic")) : nullptr;
	FStructProperty* CoordinatesField = Data ? CastField<FStructProperty>(Field(Data->Struct, TEXT("Coordinates"))) : nullptr;
	FProperty* ParentsField = Data ? Field(Data->Struct, TEXT("Parents")) : nullptr;
	FMapProperty* RoadsField = Data ? CastField<FMapProperty>(Field(Data->Struct, TEXT("ChildrenAndRoads"))) : nullptr;
	FStructProperty* RoadField = RoadsField ? CastField<FStructProperty>(RoadsField->ValueProp) : nullptr;
	FProperty* PointsField = RoadField ? Field(RoadField->Struct, TEXT("Points")) : nullptr;
	FProperty* X = CoordinatesField ? Field(CoordinatesField->Struct, TEXT("X")) : nullptr;
	FProperty* Y = CoordinatesField ? Field(CoordinatesField->Struct, TEXT("Y")) : nullptr;
	if (!SchematicField || !ParentsField || !PointsField || !X || !Y || !Schematic)
	{
		return false;
	}
	// The node's data written out as the editor would, and read in.
	auto Point = [&](FIntPoint P) { return FString::Printf(TEXT("(%s=%d,%s=%d)"), *X->GetName(), P.X, *Y->GetName(), P.Y); };
	auto Points = [&](const TArray<FIntPoint>& Each)
	{
		TArray<FString> Parts;
		for (const FIntPoint& P : Each)
		{
			Parts.Add(Point(P));
		}
		return FString::Printf(TEXT("(%s)"), *FString::Join(Parts, TEXT(",")));
	};
	TArray<FString> RoadParts;
	for (const TPair<FIntPoint, TArray<FIntPoint>>& Road : Roads)
	{
		RoadParts.Add(FString::Printf(TEXT("(%s,(%s=%s))"), *Point(Road.Key), *PointsField->GetName(), *Points(Road.Value)));
	}
	const FString Text = FString::Printf(TEXT("(%s=\"%s\",%s=%s,%s=%s,%s=(%s))"), *SchematicField->GetName(),
	                                     *Schematic->GetPathName(), *CoordinatesField->GetName(), *Point(At),
	                                     *ParentsField->GetName(), *Points(Parents), *RoadsField->GetName(),
	                                     *FString::Join(RoadParts, TEXT(",")));
	FOutputDeviceNull Errors;
	return Data->ImportText_Direct(*Text, Data->ContainerPtrToValuePtr<void>(Node), Node, PPF_None, &Errors) != nullptr;
}

void UFSResearchTree::ConfigureDefaults()
{
	using namespace FSResearchTreeLayout;
	UFSResearchTree* Defaults = GetMutableDefault<UFSResearchTree>();
	Defaults->mPreUnlockDisplayName = LOCTEXT("ResearchTreeName", "Field Survey");
	Defaults->mDisplayName = Defaults->mPreUnlockDisplayName;
	Defaults->mPreUnlockDescription = LOCTEXT("ResearchTreeLocked", "Opens with the Field Research milestone.");
	Defaults->mPostUnlockDescription = LOCTEXT("ResearchTreeDescription",
		"Upgrades for the Survey Station and the Survey Tablet: sweeps for Power Slugs, crash sites, Mercer Spheres "
		"and Somersloops, extractor readouts, longer blips, less power per tile, and sweeps from the tablet.");
	Defaults->mResearchTreeIcon = FSlateBrush();
	Defaults->mResearchTreeIcon.SetResourceObject(FSArt::LoadOwnOr<UTexture2D>(Icon, StandInIcon));
	Defaults->mResearchTreeIcon.ImageSize = FVector2D(256.0);

	// Made after startup, so held by the root: the class default's references are not followed
	// in the cooked game (FSArt). Those of an earlier call (a spec's) let go.
	for (UObject* Old : Defaults->mUnlockDependencies)
	{
		if (Old)
		{
			Old->RemoveFromRoot();
		}
	}
	for (UObject* Old : Defaults->mNodes)
	{
		if (Old)
		{
			Old->RemoveFromRoot();
		}
	}
	Defaults->mUnlockDependencies.Reset();
	UClass* DependencyClass = LoadClass<UFGSchematicPurchasedDependency>(nullptr, PurchasedDependency);
	UClass* Milestone = LoadClass<UFGSchematic>(nullptr, FFSContentRegistration::FieldResearch);
	if (DependencyClass && Milestone)
	{
		UFGSchematicPurchasedDependency* Opens = NewObject<UFGSchematicPurchasedDependency>(Defaults, DependencyClass);
		Opens->mSchematics = {Milestone};
		Opens->mRequireAllSchematicsToBePurchased = true;
		Opens->AddToRoot();
		Defaults->mUnlockDependencies.Add(Opens);
	}
	else
	{
		UE_LOG(LogFieldSurveyor, Error, TEXT("Field Surveyor: the research tree cannot wait for Field Research"));
	}

	Defaults->mNodes.Reset();
	UClass* NodeClass = LoadClass<UFGResearchTreeNode>(nullptr, NodeClassPath);
	if (!NodeClass)
	{
		UE_LOG(LogFieldSurveyor, Error, TEXT("Field Surveyor: no research tree node class at %s"), NodeClassPath);
		return;
	}
	for (const FNode& Each : Nodes())
	{
		UFGResearchTreeNode* Node = NewObject<UFGResearchTreeNode>(Defaults, NodeClass);
		TArray<TPair<FIntPoint, TArray<FIntPoint>>> Roads;
		for (const FRoad& Road : Each.Roads)
		{
			Roads.Emplace(Road.To, Road.Tiles);
		}
		if (!FillNode(Node, UFSResearch::ClassOf(Each.Kind), Each.At, Each.Parents, Roads))
		{
			UE_LOG(LogFieldSurveyor, Error, TEXT("Field Surveyor: the game's research tree nodes have changed; %s left out"),
			       *UFSResearch::NameOf(Each.Kind).ToString());
			continue;
		}
		Node->AddToRoot();
		Defaults->mNodes.Add(Node);
	}
}

#undef LOCTEXT_NAMESPACE

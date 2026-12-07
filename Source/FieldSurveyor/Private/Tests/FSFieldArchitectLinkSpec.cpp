// The link with Field Architect, as far as it can be checked without Field Architect: the JSON
// both ways, the reflection call Field Architect makes, the print's item state, and pins waiting
// while Field Architect is away.

#include "Infrastructure/FSFieldArchitectLink.h"

#include "Dom/JsonObject.h"
#include "UObject/Script.h"
#include "Engine/World.h"
#include "GameObjects/FSSurveyStation.h"
#include "Misc/AutomationTest.h"
#include "Resources/FGResourceNode.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Survey/FSSurveyRecords.h"
#include "Survey/FSSurveySubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace FieldSurveyor;

namespace
{
	const TCHAR* const LinkedIron = TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C");
	const Domain::FlowsheetId LinkedFlowsheet{"flowsheet-plates"};

	TSharedPtr<FJsonObject> ParseLinkJson(const FString& Json)
	{
		TSharedPtr<FJsonObject> Object;
		FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Json), Object);
		return Object;
	}
}

BEGIN_DEFINE_SPEC(FFSFieldArchitectLinkSpec, "FieldSurveyor.FieldArchitectLink",
                  EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	UWorld* World = nullptr;
	AFSSurveySubsystem* Survey = nullptr;
	FString PinnedNode;

	// An iron node, pinned to the Flowsheet's "iron-in" Source node.
	bool PinAnIronNode()
	{
		UClass* Blueprint = LoadClass<AFGResourceNode>(nullptr, TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C"));
		UClass* IronClass = LoadClass<UFGResourceDescriptor>(nullptr, LinkedIron);
		if (!TestNotNull(TEXT("node blueprint"), Blueprint) || !TestNotNull(TEXT("iron"), IronClass))
		{
			return false;
		}
		AFGResourceNode* Node = World->SpawnActor<AFGResourceNode>(Blueprint, FTransform(FVector(1200.0, -3400.0, 0.0)));
		Node->mResourceClass = IronClass;
		Node->mResourceClassOverride = nullptr;
		Node->mIsOccupied = false;
		Survey->RefreshNodes();
		PinnedNode = Node->GetPathName();
		return TestTrue(TEXT("pinned"), Survey->PinNode(Domain::NodeId{TCHAR_TO_UTF8(*PinnedNode)},
		                                               Domain::PinTarget{LinkedFlowsheet, Domain::SourceNodeId{"iron-in"}})
		                                    == Domain::PinResult::Pinned);
	}
END_DEFINE_SPEC(FFSFieldArchitectLinkSpec)

void FFSFieldArchitectLinkSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Survey = World->SpawnActor<AFSSurveySubsystem>();
	});
	AfterEach([this]() { World->DestroyWorld(false); });

	It("answers Pins for a Flowsheet through reflection, the way Field Architect calls it", [this]()
	{
		if (!PinAnIronNode())
		{
			return;
		}
		// The spec world's actors are not initialized for play, so allow the call as the game would.
		FEditorScriptExecutionGuard AllowCalls;
		const TOptional<FString> Answer = FFSFieldArchitectLink::CallJson(
			Survey, TEXT("PinsForFlowsheet"), FFSFieldArchitectLink::FlowsheetRequest(LinkedFlowsheet));
		if (!TestTrue(TEXT("answered"), Answer.IsSet()))
		{
			return;
		}
		const TSharedPtr<FJsonObject> Pins = ParseLinkJson(*Answer);
		if (!TestTrue(TEXT("JSON"), Pins.IsValid()))
		{
			return;
		}
		TestEqual(TEXT("version"), static_cast<int32>(Pins->GetNumberField(TEXT("version"))), 1);
		TestEqual(TEXT("status"), Pins->GetStringField(TEXT("status")), FString(TEXT("ok")));
		TestEqual(TEXT("revision"), static_cast<int64>(Pins->GetNumberField(TEXT("revision"))), Survey->PinRevision());
		const TArray<TSharedPtr<FJsonValue>>& Sources = Pins->GetArrayField(TEXT("sources"));
		if (!TestEqual(TEXT("one Source node"), Sources.Num(), 1))
		{
			return;
		}
		const TSharedPtr<FJsonObject> Source = Sources[0]->AsObject();
		TestEqual(TEXT("source"), Source->GetStringField(TEXT("source")), FString(TEXT("iron-in")));
		const TArray<TSharedPtr<FJsonValue>>& Nodes = Source->GetArrayField(TEXT("nodes"));
		if (!TestEqual(TEXT("one node"), Nodes.Num(), 1))
		{
			return;
		}
		const TSharedPtr<FJsonObject> Node = Nodes[0]->AsObject();
		TestEqual(TEXT("node"), Node->GetStringField(TEXT("node")), PinnedNode);
		TestEqual(TEXT("resource"), Node->GetStringField(TEXT("resource")), FString(LinkedIron));
		TestEqual(TEXT("kind"), Node->GetStringField(TEXT("kind")), FString(TEXT("ResourceNode")));
		TestFalse(TEXT("unclaimed"), Node->GetBoolField(TEXT("claimed")));
		TestEqual(TEXT("x"), Node->GetNumberField(TEXT("x")), 1200.0);
		TestEqual(TEXT("y"), Node->GetNumberField(TEXT("y")), -3400.0);
	});

	It("answers a request it cannot read with an error", [this]()
	{
		FEditorScriptExecutionGuard AllowCalls;
		const TOptional<FString> Answer = FFSFieldArchitectLink::CallJson(Survey, TEXT("PinsForFlowsheet"), TEXT("{\"version\":2}"));
		TestTrue(TEXT("answered"), Answer.IsSet());
		const TSharedPtr<FJsonObject> Error = Answer ? ParseLinkJson(*Answer) : nullptr;
		TestTrue(TEXT("an error"), Error.IsValid() && Error->GetStringField(TEXT("status")) == TEXT("error"));
	});

	It("calls only functions that take and return one string", [this]()
	{
		TestFalse(TEXT("no such function"), FFSFieldArchitectLink::CallJson(Survey, TEXT("NoSuchFunction"), TEXT("{}")).IsSet());
		TestFalse(TEXT("another shape"), FFSFieldArchitectLink::CallJson(Survey, TEXT("OnRep_Charted"), TEXT("{}")).IsSet());
	});

	It("reads Field Architect's description of a Flowsheet", [this]()
	{
		const FString Described = TEXT(R"({"version":1,"status":"described","flowsheet":"flowsheet-plates","name":"Iron plates",)"
			R"("sources":[{"source":"iron-in","resource":"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C",)"
			R"("extractor":"/Game/FactoryGame/Buildable/Factory/MinerMK1/Build_MinerMk1.Build_MinerMk1_C","extractorName":"Miner Mk.1",)"
			R"("purity":"Pure","machines":2.5,"rate":150}]})");
		const FFSFieldArchitectLink::FDescribed Answer = FFSFieldArchitectLink::ParseDescription(Described, LinkedFlowsheet);
		TestTrue(TEXT("described"), Answer.Status == Domain::DescribeStatus::Described);
		if (!TestTrue(TEXT("a description"), Answer.Description.has_value()) || !TestEqual(TEXT("one source"),
		                                                                                    static_cast<int32>(Answer.Description->Sources.size()), 1))
		{
			return;
		}
		const Domain::SourceNode& Source = Answer.Description->Sources[0];
		TestEqual(TEXT("name"), FString(UTF8_TO_TCHAR(Answer.Description->Name.c_str())), FString(TEXT("Iron plates")));
		TestEqual(TEXT("resource"), FString(UTF8_TO_TCHAR(Source.Resource.Value().c_str())), FString(LinkedIron));
		TestEqual(TEXT("extractor"), FString(UTF8_TO_TCHAR(Source.ExtractorName.c_str())), FString(TEXT("Miner Mk.1")));
		TestTrue(TEXT("purity"), Source.PlannedPurity == Domain::Purity::Pure);
		TestEqual(TEXT("machines"), Source.Machines, 2.5);
		TestEqual(TEXT("rate"), Source.Rate, 150.0);

		TestTrue(TEXT("missing"), FFSFieldArchitectLink::ParseDescription(TEXT(R"({"version":1,"status":"missing"})"), LinkedFlowsheet).Status
			== Domain::DescribeStatus::Missing);
		TestTrue(TEXT("another version"), FFSFieldArchitectLink::ParseDescription(TEXT(R"({"version":2,"status":"missing"})"), LinkedFlowsheet).Status
			== Domain::DescribeStatus::Unavailable);
		TestTrue(TEXT("not JSON"), FFSFieldArchitectLink::ParseDescription(TEXT("nonsense"), LinkedFlowsheet).Status
			== Domain::DescribeStatus::Unavailable);
	});

	It("reads the Flowsheet from a print's item state, and nothing from other items", [this]()
	{
		const FFSPinRecord State{TEXT("node"), TEXT("flowsheet-plates"), TEXT("iron-in")};
		const TOptional<FString> Flowsheet = FFSFieldArchitectLink::StringField(FFSPinRecord::StaticStruct(), &State, TEXT("Flowsheet"));
		TestEqual(TEXT("the Flowsheet field"), Flowsheet.Get(FString()), FString(TEXT("flowsheet-plates")));
		TestFalse(TEXT("no such field"), FFSFieldArchitectLink::StringField(FFSPinRecord::StaticStruct(), &State, TEXT("Missing")).IsSet());
		TestFalse(TEXT("not a print"), FFSFieldArchitectLink::FlowsheetOf(FInventoryItem()).IsSet());
		TestFalse(TEXT("no item class"), FFSFieldArchitectLink::IsPrint(nullptr));
	});

	It("keeps pins dormant while Field Architect is not installed", [this]()
	{
		if (!PinAnIronNode())
		{
			return;
		}
		TestFalse(TEXT("not installed here"), FFSFieldArchitectLink::IsInstalled());
		TestTrue(TEXT("cannot describe"), FFSFieldArchitectLink::Describe(World, LinkedFlowsheet).Status == Domain::DescribeStatus::Unavailable);
		TestFalse(TEXT("nothing dropped"), Survey->ReconcileWithFieldArchitect());
		TestEqual(TEXT("the pin stays"), Survey->Pins().Count(), 1);
		TestTrue(TEXT("no pinning without a description"),
		         Survey->PinToSource(Domain::NodeId{TCHAR_TO_UTF8(*PinnedNode)}, LinkedFlowsheet, Domain::SourceNodeId{"iron-in"})
		             == Application::PinToSourceResult::NoSuchSource);
	});

	It("starts with an empty Print tray", [this]()
	{
		const AFSSurveyStation* Station = World->SpawnActor<AFSSurveyStation>();
		TestFalse(TEXT("no print"), Station->HasPrint());
		TestTrue(TEXT("no Flowsheet"), Station->PrintFlowsheet().IsEmpty());
	});
}

#endif

#include "Infrastructure/FSFieldArchitectLink.h"

#include "Dom/JsonObject.h"
#include "EngineUtils.h"
#include "FGDynamicStruct.h"
#include "FGInventoryComponent.h"
#include "FieldSurveyor.h"
#include "Infrastructure/FSText.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UnrealType.h"

using namespace FieldSurveyor;

const TCHAR* const FFSFieldArchitectLink::SubsystemClassPath = TEXT("/Script/FieldArchitect.FAFlowsheetSubsystem");
const TCHAR* const FFSFieldArchitectLink::PrintClassPath = TEXT("/Script/FieldArchitect.FAFlowsheetPrintDescriptor");
const FName FFSFieldArchitectLink::DescribeFunction(TEXT("DescribeFlowsheet"));

namespace
{
	FString LinkPurityName(Domain::Purity Purity)
	{
		switch (Purity)
		{
		case Domain::Purity::Impure: return TEXT("Impure");
		case Domain::Purity::Normal: return TEXT("Normal");
		case Domain::Purity::Pure: return TEXT("Pure");
		}
		return TEXT("Normal");
	}

	std::optional<Domain::Purity> LinkPurityOf(const FString& Name)
	{
		if (Name == TEXT("Impure")) return Domain::Purity::Impure;
		if (Name == TEXT("Normal")) return Domain::Purity::Normal;
		if (Name == TEXT("Pure")) return Domain::Purity::Pure;
		return std::nullopt;
	}

	FString LinkKindName(Domain::NodeKind Kind)
	{
		switch (Kind)
		{
		case Domain::NodeKind::ResourceNode: return TEXT("ResourceNode");
		case Domain::NodeKind::ResourceWell: return TEXT("ResourceWell");
		case Domain::NodeKind::Geyser: return TEXT("Geyser");
		}
		return TEXT("ResourceNode");
	}

	FString WriteJson(const TSharedRef<FJsonObject>& Object)
	{
		FString Out;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Object, Writer);
		return Out;
	}

	TSharedPtr<FJsonObject> ReadJson(const FString& Json)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Json);
		return FJsonSerializer::Deserialize(Reader, Object) ? Object : nullptr;
	}

	bool IsThisVersion(const TSharedPtr<FJsonObject>& Object)
	{
		int32 Got = 0;
		return Object && Object->TryGetNumberField(TEXT("version"), Got) && Got == FFSFieldArchitectLink::Version;
	}
}

bool FFSFieldArchitectLink::IsInstalled()
{
	return FindObject<UClass>(nullptr, SubsystemClassPath) != nullptr;
}

AActor* FFSFieldArchitectLink::FindSubsystem(const UWorld* World)
{
	UClass* Class = FindObject<UClass>(nullptr, SubsystemClassPath);
	if (!World || !Class)
	{
		return nullptr;
	}
	for (TActorIterator<AActor> It(const_cast<UWorld*>(World), Class); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool FFSFieldArchitectLink::CanDescribe(const UWorld* World)
{
	const AActor* Subsystem = FindSubsystem(World);
	return Subsystem && Subsystem->FindFunction(DescribeFunction);
}

FFSFieldArchitectLink::FDescribed FFSFieldArchitectLink::Describe(const UWorld* World, const Domain::FlowsheetId& Flowsheet)
{
	AActor* Subsystem = FindSubsystem(World);
	const TOptional<FString> Answer = Subsystem ? CallJson(Subsystem, DescribeFunction, FlowsheetRequest(Flowsheet)) : TOptional<FString>();
	return Answer ? ParseDescription(*Answer, Flowsheet) : FDescribed{};
}

TOptional<FString> FFSFieldArchitectLink::CallJson(UObject* Target, FName FunctionName, const FString& Request)
{
	UFunction* Function = Target ? Target->FindFunction(FunctionName) : nullptr;
	if (!Function)
	{
		return {};
	}
	// One FString in and one back: any other shape is not the contract.
	FStrProperty* In = nullptr;
	FStrProperty* Out = nullptr;
	int32 Params = 0;
	for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		++Params;
		(It->HasAnyPropertyFlags(CPF_ReturnParm) ? Out : In) = CastField<FStrProperty>(*It);
	}
	if (Params != 2 || !In || !Out)
	{
		UE_LOG(LogFieldSurveyor, Warning, TEXT("Field Surveyor: %s::%s does not take and return one string"),
		       *Target->GetClass()->GetName(), *FunctionName.ToString());
		return {};
	}
	TArray<uint8> Buffer;
	Buffer.SetNumZeroed(Function->ParmsSize);
	for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		It->InitializeValue_InContainer(Buffer.GetData());
	}
	In->SetPropertyValue_InContainer(Buffer.GetData(), Request);
	Target->ProcessEvent(Function, Buffer.GetData());
	FString Result = Out->GetPropertyValue_InContainer(Buffer.GetData());
	for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		It->DestroyValue_InContainer(Buffer.GetData());
	}
	return Result;
}

FString FFSFieldArchitectLink::FlowsheetRequest(const Domain::FlowsheetId& Flowsheet)
{
	const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	Object->SetNumberField(TEXT("version"), Version);
	Object->SetStringField(TEXT("flowsheet"), FSText::From(Flowsheet.Value()));
	return WriteJson(Object);
}

std::optional<Domain::FlowsheetId> FFSFieldArchitectLink::ParseFlowsheetRequest(const FString& Json)
{
	const TSharedPtr<FJsonObject> Object = ReadJson(Json);
	FString Flowsheet;
	if (!IsThisVersion(Object) || !Object->TryGetStringField(TEXT("flowsheet"), Flowsheet) || Flowsheet.IsEmpty())
	{
		return std::nullopt;
	}
	return Domain::FlowsheetId{FSText::ToStd(Flowsheet)};
}

FFSFieldArchitectLink::FDescribed FFSFieldArchitectLink::ParseDescription(const FString& Json, const Domain::FlowsheetId& Asked)
{
	const TSharedPtr<FJsonObject> Object = ReadJson(Json);
	FString Status;
	if (!IsThisVersion(Object) || !Object->TryGetStringField(TEXT("status"), Status))
	{
		return {};
	}
	if (Status == TEXT("missing"))
	{
		return {Domain::DescribeStatus::Missing, std::nullopt};
	}
	if (Status != TEXT("described"))
	{
		return {};
	}
	Domain::FlowsheetDescription Description{.Id = Asked};
	FString Name;
	Object->TryGetStringField(TEXT("name"), Name);
	Description.Name = FSText::ToStd(Name);
	const TArray<TSharedPtr<FJsonValue>>* Sources = nullptr;
	if (Object->TryGetArrayField(TEXT("sources"), Sources))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Sources)
		{
			const TSharedPtr<FJsonObject>* Source = nullptr;
			FString Id;
			FString Resource;
			if (!Value->TryGetObject(Source) || !(*Source)->TryGetStringField(TEXT("source"), Id)
				|| !(*Source)->TryGetStringField(TEXT("resource"), Resource))
			{
				continue;
			}
			FString Extractor;
			FString ExtractorName;
			FString Purity;
			double Machines = 0.0;
			double Rate = 0.0;
			(*Source)->TryGetStringField(TEXT("extractor"), Extractor);
			(*Source)->TryGetStringField(TEXT("extractorName"), ExtractorName);
			(*Source)->TryGetStringField(TEXT("purity"), Purity);
			(*Source)->TryGetNumberField(TEXT("machines"), Machines);
			(*Source)->TryGetNumberField(TEXT("rate"), Rate);
			Description.Sources.push_back(Domain::SourceNode{
				.Id = Domain::SourceNodeId{FSText::ToStd(Id)},
				.Resource = Domain::ResourceId{FSText::ToStd(Resource)},
				.Extractor = FSText::ToStd(Extractor),
				.ExtractorName = FSText::ToStd(ExtractorName),
				.PlannedPurity = LinkPurityOf(Purity).value_or(Domain::Purity::Normal),
				.Machines = Machines,
				.Rate = Rate,
			});
		}
	}
	return {Domain::DescribeStatus::Described, Description};
}

FString FFSFieldArchitectLink::PinsResponse(const Domain::FlowsheetId& Flowsheet, const Domain::PinBoard& Pins,
                                            std::span<const Domain::Node> Nodes, int64 Revision)
{
	const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	Object->SetNumberField(TEXT("version"), Version);
	Object->SetStringField(TEXT("status"), TEXT("ok"));
	Object->SetStringField(TEXT("flowsheet"), FSText::From(Flowsheet.Value()));
	Object->SetNumberField(TEXT("revision"), static_cast<double>(Revision));
	TArray<TSharedPtr<FJsonValue>> Sources;
	for (const auto& [Source, Pinned] : Pins.PinsFor(Flowsheet))
	{
		TArray<TSharedPtr<FJsonValue>> PinnedNodes;
		for (const Domain::NodeId& Id : Pinned)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("node"), FSText::From(Id.Value()));
			// A pinned node not in this world (another map, a node gone) is listed by id alone.
			for (const Domain::Node& Node : Nodes)
			{
				if (Node.Id == Id)
				{
					Entry->SetStringField(TEXT("resource"), FSText::From(Node.Resource.Value()));
					Entry->SetStringField(TEXT("kind"), LinkKindName(Node.Kind));
					Entry->SetStringField(TEXT("purity"), LinkPurityName(Node.Purity));
					Entry->SetBoolField(TEXT("claimed"), Node.Claimed);
					Entry->SetNumberField(TEXT("x"), Node.Location.X);
					Entry->SetNumberField(TEXT("y"), Node.Location.Y);
					break;
				}
			}
			PinnedNodes.Add(MakeShared<FJsonValueObject>(Entry));
		}
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("source"), FSText::From(Source.Value()));
		Entry->SetArrayField(TEXT("nodes"), PinnedNodes);
		Sources.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Object->SetArrayField(TEXT("sources"), Sources);
	return WriteJson(Object);
}

FString FFSFieldArchitectLink::ErrorResponse(const FString& Error)
{
	const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	Object->SetNumberField(TEXT("version"), Version);
	Object->SetStringField(TEXT("status"), TEXT("error"));
	Object->SetStringField(TEXT("error"), Error);
	return WriteJson(Object);
}

bool FFSFieldArchitectLink::IsPrint(const UClass* ItemClass)
{
	for (const UClass* Class = ItemClass; Class; Class = Class->GetSuperClass())
	{
		if (Class->GetPathName() == PrintClassPath)
		{
			return true;
		}
	}
	return false;
}

TOptional<FString> FFSFieldArchitectLink::FlowsheetOf(const FInventoryItem& Item)
{
	if (!IsPrint(Item.GetItemClass()))
	{
		return {};
	}
	return StringField(Item.GetItemState(), TEXT("Flowsheet"));
}

TOptional<FString> FFSFieldArchitectLink::StringField(const FFGDynamicStruct& State, FName Field)
{
	return StringField(State.GetStruct(), State.GetStructValueRaw(), Field);
}

TOptional<FString> FFSFieldArchitectLink::StringField(const UScriptStruct* Struct, const void* Data, FName Field)
{
	const FStrProperty* Property = Struct ? FindFProperty<FStrProperty>(Struct, Field) : nullptr;
	if (!Property || !Data)
	{
		return {};
	}
	return Property->GetPropertyValue_InContainer(Data);
}

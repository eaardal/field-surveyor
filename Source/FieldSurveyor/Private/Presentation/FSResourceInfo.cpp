#include "Presentation/FSResourceInfo.h"

#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "Infrastructure/FSText.h"
#include "Infrastructure/FSWorldReader.h"
#include "Presentation/FSUiStyle.h"
#include "Resources/FGItemDescriptor.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using namespace FieldSurveyor;

namespace
{
	constexpr float ResourceIconPixels = 64.f;

	FText NameFromClass(const UClass* Class, const Domain::ResourceId& Resource)
	{
		FString ClassName = Class ? Class->GetName() : FSText::From(Resource.Value());
		int32 Dot = INDEX_NONE;
		if (ClassName.FindLastChar(TEXT('.'), Dot))
		{
			ClassName.RightChopInline(Dot + 1);
		}
		ClassName.RemoveFromEnd(TEXT("_C"));
		ClassName.RemoveFromStart(TEXT("Desc_"));
		return FText::FromString(ClassName);
	}
}

namespace FSResourceInfo
{
	FText Name(const Domain::ResourceId& Resource)
	{
		static TMap<FString, FText> Names;
		const FString Key = FSText::From(Resource.Value());
		if (const FText* Known = Names.Find(Key))
		{
			return *Known;
		}
		UClass* Class = FFSWorldReader::ResourceClassOf(Resource);
		FText GameName = Class && Class->IsChildOf(UFGItemDescriptor::StaticClass())
			? UFGItemDescriptor::GetItemName(TSubclassOf<UFGItemDescriptor>(Class))
			: FText();
		if (GameName.IsEmpty())
		{
			GameName = NameFromClass(Class, Resource);
		}
		return Names.Add(Key, GameName);
	}

	const FSlateBrush* Icon(const Domain::ResourceId& Resource)
	{
		static TMap<FString, TSharedPtr<FSlateBrush>> Icons;
		const FString Key = FSText::From(Resource.Value());
		if (const TSharedPtr<FSlateBrush>* Known = Icons.Find(Key))
		{
			return Known->Get();
		}
		UClass* Class = FFSWorldReader::ResourceClassOf(Resource);
		UTexture2D* Texture = Class && Class->IsChildOf(UFGItemDescriptor::StaticClass())
			? UFGItemDescriptor::GetSmallIcon(TSubclassOf<UFGItemDescriptor>(Class))
			: nullptr;
		TSharedPtr<FSlateBrush> Brush;
		if (Texture)
		{
			// Kept for the brush's sake: Slate brushes hold no garbage-collector reference.
			Texture->AddToRoot();
			Brush = MakeShared<FSlateImageBrush>(Texture, FVector2D(ResourceIconPixels, ResourceIconPixels));
		}
		return Icons.Add(Key, Brush).Get();
	}

	TArray<Domain::ResourceId> SortedByName(const Domain::ResourceSet& Resources)
	{
		TArray<Domain::ResourceId> Sorted;
		for (const Domain::ResourceId& Resource : Resources)
		{
			Sorted.Add(Resource);
		}
		Sorted.Sort([](const Domain::ResourceId& A, const Domain::ResourceId& B)
		{
			return Name(A).CompareTo(Name(B)) < 0;
		});
		return Sorted;
	}

	FText PurityName(Domain::Purity Purity)
	{
		switch (Purity)
		{
		case Domain::Purity::Impure: return LOCTEXT("Impure", "Impure");
		case Domain::Purity::Normal: return LOCTEXT("Normal", "Normal");
		case Domain::Purity::Pure: return LOCTEXT("Pure", "Pure");
		}
		return FText();
	}

	FLinearColor PurityColor(Domain::Purity Purity)
	{
		switch (Purity)
		{
		case Domain::Purity::Impure: return FSUiStyle::Impure;
		case Domain::Purity::Normal: return FSUiStyle::Normal;
		case Domain::Purity::Pure: return FSUiStyle::Pure;
		}
		return FSUiStyle::Phosphor;
	}

	FText RateText(const Domain::Yield& Rate, Domain::YieldUnit Unit)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 1;
		const FText Number = FMath::IsNearlyEqual(Rate.Low, Rate.High)
			? FText::AsNumber(Rate.Low, &Options)
			: FText::Format(LOCTEXT("YieldRange", "{0}-{1}"), FText::AsNumber(Rate.Low, &Options), FText::AsNumber(Rate.High, &Options));
		switch (Unit)
		{
		case Domain::YieldUnit::ItemsPerMinute: return FText::Format(LOCTEXT("PerMinute", "{0} /min"), Number);
		case Domain::YieldUnit::CubicMetresPerMinute: return FText::Format(LOCTEXT("CubicPerMinute", "{0} m³/min"), Number);
		case Domain::YieldUnit::Megawatts: return FText::Format(LOCTEXT("Megawatts", "{0} MW"), Number);
		}
		return Number;
	}

	FText ClockText(double Clock)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 1;
		return FText::Format(LOCTEXT("Clock", "{0}%"), FText::AsNumber(Clock * 100.0, &Options));
	}

	FText KindBeside(Domain::NodeKind Kind)
	{
		return Domain::IsFind(Kind) && Kind != Domain::NodeKind::CrashSite ? FText() : KindName(Kind);
	}

	FText ClaimName(const Domain::Node& Node)
	{
		if (!Domain::IsFind(Node.Kind))
		{
			return Node.Claimed ? LOCTEXT("ClaimNameClaimed", "claimed") : LOCTEXT("ClaimNameUnclaimed", "unclaimed");
		}
		if (Node.Kind == Domain::NodeKind::CrashSite)
		{
			return Node.Claimed ? LOCTEXT("Looted", "looted") : LOCTEXT("NotLooted", "not looted");
		}
		return Node.Claimed ? LOCTEXT("PickedUp", "picked up") : LOCTEXT("NotPickedUp", "not picked up");
	}

	FText KindName(Domain::NodeKind Kind)
	{
		switch (Kind)
		{
		case Domain::NodeKind::ResourceNode: return LOCTEXT("KindNode", "Resource node");
		case Domain::NodeKind::ResourceWell: return LOCTEXT("KindWell", "Resource Well");
		case Domain::NodeKind::Geyser: return LOCTEXT("KindGeyser", "Geyser");
		case Domain::NodeKind::PowerSlug: return LOCTEXT("KindSlug", "Power Slug");
		case Domain::NodeKind::Somersloop: return LOCTEXT("KindSomersloop", "Somersloop");
		case Domain::NodeKind::MercerSphere: return LOCTEXT("KindMercer", "Mercer Sphere");
		case Domain::NodeKind::CrashSite: return LOCTEXT("KindCrashSite", "Crash site");
		}
		return FText();
	}

	FString TileName(Domain::Tile Tile)
	{
		return FString::Printf(TEXT("%c%d"), static_cast<TCHAR>(TEXT('A') + Tile.Column()), Tile.Row() + 1);
	}

	FText DistanceText(double Cm)
	{
		const double Metres = FMath::Max(0.0, Cm / 100.0);
		if (Metres >= 999.5)
		{
			FNumberFormattingOptions OneDecimal;
			OneDecimal.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
			return FText::Format(LOCTEXT("Kilometres", "{0} km"), FText::AsNumber(Metres / 1000.0, &OneDecimal));
		}
		// To the metre up close, to ten metres further off.
		const int32 Shown = Metres < 100.0 ? FMath::RoundToInt32(Metres) : FMath::RoundToInt32(Metres / 10.0) * 10;
		return FText::Format(LOCTEXT("Metres", "{0} m"), FText::AsNumber(Shown));
	}
}

#undef LOCTEXT_NAMESPACE

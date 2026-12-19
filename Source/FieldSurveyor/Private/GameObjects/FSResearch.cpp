#include "GameObjects/FSResearch.h"

#include "AvailabilityDependencies/FGSchematicPurchasedDependency.h"
#include "FieldSurveyor.h"
#include "GameObjects/FSArt.h"
#include "GameObjects/FSSurveyTabletDescriptor.h"
#include "IncludeInBuild.h"
#include "Resources/FGItemDescriptor.h"
#include "Unlocks/FGUnlockInfoOnly.h"

#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using FieldSurveyor::Domain::Research;

namespace FSResearchContent
{
	const TCHAR* const UnlockInfoClass = TEXT("/Game/FactoryGame/Unlocks/BP_UnlockInfoOnly.BP_UnlockInfoOnly_C");
	const TCHAR* const PurchasedDependency =
		TEXT("/Game/FactoryGame/AvailabilityDependencies/BP_SchematicPurchasedDependency.BP_SchematicPurchasedDependency_C");
	// Where the game's own MAM research sorts.
	const TCHAR* const Category = TEXT("/Game/FactoryGame/Schematics/SchematicCategories/SC_Organisation.SC_Organisation_C");

	// The game's research that ours follows.
	const TCHAR* const MercerSphereAnalysis =
		TEXT("/Game/FactoryGame/Schematics/Research/AlienTech_RS/Research_Alien_MercerSphere.Research_Alien_MercerSphere_C");
	const TCHAR* const SomersloopAnalysis =
		TEXT("/Game/FactoryGame/Schematics/Research/AlienTech_RS/Research_Alien_Somersloop.Research_Alien_Somersloop_C");

	// The costs: a specimen of what a sweep finds, and the radio parts that tune to it.
	const TCHAR* const BlueSlug = TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal.Desc_Crystal_C");
	const TCHAR* const YellowSlug = TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk2.Desc_Crystal_mk2_C");
	const TCHAR* const PowerShard = TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C");
	const TCHAR* const HardDrive = TEXT("/Game/FactoryGame/Resource/Environment/CrashSites/Desc_HardDrive.Desc_HardDrive_C");
	const TCHAR* const Somersloop = TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C");
	const TCHAR* const MercerSphere = TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT2.Desc_WAT2_C");
	const TCHAR* const ReanimatedSam = TEXT("/Game/FactoryGame/Resource/Parts/SAMIngot/Desc_SAMIngot.Desc_SAMIngot_C");
	const TCHAR* const SamFluctuator = TEXT("/Game/FactoryGame/Resource/Parts/SAMFluctuator/Desc_SAMFluctuator.Desc_SAMFluctuator_C");
	const TCHAR* const QuartzCrystal = TEXT("/Game/FactoryGame/Resource/Parts/QuartzCrystal/Desc_QuartzCrystal.Desc_QuartzCrystal_C");
	const TCHAR* const CrystalOscillator =
		TEXT("/Game/FactoryGame/Resource/Parts/CrystalOscillator/Desc_CrystalOscillator.Desc_CrystalOscillator_C");
	const TCHAR* const Silica = TEXT("/Game/FactoryGame/Resource/Parts/Silica/Desc_Silica.Desc_Silica_C");
	const TCHAR* const Wire = TEXT("/Game/FactoryGame/Resource/Parts/Wire/Desc_Wire.Desc_Wire_C");
	const TCHAR* const Cable = TEXT("/Game/FactoryGame/Resource/Parts/Cable/Desc_Cable.Desc_Cable_C");
	const TCHAR* const CopperSheet = TEXT("/Game/FactoryGame/Resource/Parts/CopperSheet/Desc_CopperSheet.Desc_CopperSheet_C");
	const TCHAR* const Quickwire = TEXT("/Game/FactoryGame/Resource/Parts/HighSpeedWire/Desc_HighSpeedWire.Desc_HighSpeedWire_C");
	const TCHAR* const Motor = TEXT("/Game/FactoryGame/Resource/Parts/Motor/Desc_Motor.Desc_Motor_C");
	const TCHAR* const CircuitBoard = TEXT("/Game/FactoryGame/Resource/Parts/CircuitBoard/Desc_CircuitBoard.Desc_CircuitBoard_C");
	// The AI Limiter's class keeps an older name.
	const TCHAR* const AiLimiter =
		TEXT("/Game/FactoryGame/Resource/Parts/CircuitBoardHighSpeed/Desc_CircuitBoardHighSpeed.Desc_CircuitBoardHighSpeed_C");

	// Stand-in icons, until the mod's own are drawn: the game's icon of what the research finds, or
	// the mod's station or tablet.
	const TCHAR* const TabletIcon = TEXT("/FieldSurveyor/Art/Icons/IC_FSSurveyTablet_256.IC_FSSurveyTablet_256");
	const TCHAR* const SlugIcon = TEXT("/Game/FactoryGame/Resource/Environment/Crystal/UI/PowerSlugGreen_256.PowerSlugGreen_256");
	const TCHAR* const HardDriveIcon = TEXT("/Game/FactoryGame/Resource/Environment/CrashSites/UI/HardDrive_256.HardDrive_256");
	const TCHAR* const SomersloopIcon = TEXT("/Game/FactoryGame/Prototype/WAT/UI/Wat_1_256.Wat_1_256");
	const TCHAR* const MercerIcon = TEXT("/Game/FactoryGame/Prototype/WAT/UI/Wat_2_256.Wat_2_256");
	const TCHAR* const CircuitBoardIcon =
		TEXT("/Game/FactoryGame/Resource/Parts/CircuitBoard/UI/IconDesc_CircuitBoard_256.IconDesc_CircuitBoard_256");
	const TCHAR* const CableIcon = TEXT("/Game/FactoryGame/Resource/Parts/Cable/UI/IconDesc_Cables_256.IconDesc_Cables_256");
	const TCHAR* const AiLimiterIcon = TEXT("/Game/FactoryGame/Resource/Parts/AIlimiter/UI/IconDesc_AILimiter_256.IconDesc_AILimiter_256");
	const TCHAR* const QuartzIcon =
		TEXT("/Game/FactoryGame/Resource/Parts/QuartzCrystal/UI/IconDesc_QuartzCrystal_256.IconDesc_QuartzCrystal_256");

	struct FCost
	{
		// An item's class path; none for the Survey Tablet, which is the mod's own.
		const TCHAR* Item;
		int32 Amount;
	};

	struct FEntry
	{
		Research Kind;
		UClass* Class;
		FText Name;
		FText Description;
		TArray<FCost> Costs;
		// The mod's own icon (Content/Art/Icons), once drawn, and the stand-in until then.
		const TCHAR* Icon;
		const TCHAR* StandInIcon;
		FText UnlockName;
		FText UnlockDescription;
		// Bought first: research of ours, and the game's.
		TArray<Research> After;
		TArray<const TCHAR*> AfterGame;
	};

	// Built on each call: LOCTEXT is not for static initialisation.
	TArray<FEntry> Entries()
	{
		return {
			{Research::SlugSignatures, UFSSlugSignaturesResearch::StaticClass(), LOCTEXT("ResearchSlugs", "Slug Signatures"),
			 LOCTEXT("ResearchSlugsDescription", "Tunes the Survey Station to the glow of Power Slugs."),
			 {{BlueSlug, 1}, {YellowSlug, 1}, {QuartzCrystal, 50}, {Wire, 200}},
			 TEXT("/FieldSurveyor/Art/Icons/IC_FSSlugSignatures_256.IC_FSSlugSignatures_256"), SlugIcon,
			 LOCTEXT("UnlockSlugs", "Sweeps for Power Slugs"),
			 LOCTEXT("UnlockSlugsDescription", "Survey Stations sweep for Blue, Yellow and Purple Power Slugs. Charted tiles show them."),
			 {}, {}},
			{Research::CrashSiteTriangulation, UFSCrashSiteTriangulationResearch::StaticClass(),
			 LOCTEXT("ResearchCrashSites", "Crash Site Triangulation"),
			 LOCTEXT("ResearchCrashSitesDescription", "Takes a drop pod's beacon frequency from a Hard Drive, and listens for the others."),
			 {{HardDrive, 1}, {CrystalOscillator, 100}, {Motor, 50}},
			 TEXT("/FieldSurveyor/Art/Icons/IC_FSCrashSiteTriangulation_256.IC_FSCrashSiteTriangulation_256"), HardDriveIcon,
			 LOCTEXT("UnlockCrashSites", "Sweeps for crash sites"),
			 LOCTEXT("UnlockCrashSitesDescription", "Survey Stations sweep for crash sites. Charted tiles show them, looted ones checked off."),
			 {}, {}},
			{Research::MercerResonance, UFSMercerResonanceResearch::StaticClass(), LOCTEXT("ResearchMercer", "Mercer Resonance"),
			 LOCTEXT("ResearchMercerDescription", "Tunes the Survey Station to the resonance of Mercer Spheres."),
			 {{MercerSphere, 3}, {ReanimatedSam, 50}, {CrystalOscillator, 25}},
			 TEXT("/FieldSurveyor/Art/Icons/IC_FSMercerResonance_256.IC_FSMercerResonance_256"), MercerIcon,
			 LOCTEXT("UnlockMercer", "Sweeps for Mercer Spheres"),
			 LOCTEXT("UnlockMercerDescription", "Survey Stations sweep for Mercer Spheres. Charted tiles show them."),
			 {}, {MercerSphereAnalysis}},
			{Research::SomersloopResonance, UFSSomersloopResonanceResearch::StaticClass(),
			 LOCTEXT("ResearchSomersloop", "Somersloop Resonance"),
			 LOCTEXT("ResearchSomersloopDescription", "Tunes the Survey Station to the resonance of Somersloops."),
			 {{Somersloop, 1}, {SamFluctuator, 10}, {CrystalOscillator, 50}},
			 TEXT("/FieldSurveyor/Art/Icons/IC_FSSomersloopResonance_256.IC_FSSomersloopResonance_256"), SomersloopIcon,
			 LOCTEXT("UnlockSomersloop", "Sweeps for Somersloops"),
			 LOCTEXT("UnlockSomersloopDescription", "Survey Stations sweep for Somersloops. Charted tiles show them."),
			 {Research::MercerResonance}, {SomersloopAnalysis}},
			{Research::ExtractorTelemetry, UFSExtractorTelemetryResearch::StaticClass(),
			 LOCTEXT("ResearchTelemetry", "Extractor Telemetry"),
			 LOCTEXT("ResearchTelemetryDescription", "A data link from every building on a node to the Survey Map."),
			 {{PowerShard, 1}, {CircuitBoard, 50}, {Quickwire, 100}},
			 TEXT("/FieldSurveyor/Art/Icons/IC_FSExtractorTelemetry_256.IC_FSExtractorTelemetry_256"), CircuitBoardIcon,
			 LOCTEXT("UnlockTelemetry", "Extractor readouts"),
			 LOCTEXT("UnlockTelemetryDescription",
			         "A claimed node shows the building on it: its mark, clock speed, Power Shards, Somersloops and output."),
			 {}, {}},
			{Research::LongPersistencePhosphor, UFSLongPersistencePhosphorResearch::StaticClass(),
			 LOCTEXT("ResearchPhosphor", "Long-Persistence Phosphor"),
			 LOCTEXT("ResearchPhosphorDescription", "A slow-fading phosphor coat for the Survey Map's tube."),
			 {{Silica, 200}, {QuartzCrystal, 50}},
			 TEXT("/FieldSurveyor/Art/Icons/IC_FSLongPersistencePhosphor_256.IC_FSLongPersistencePhosphor_256"), QuartzIcon,
			 LOCTEXT("UnlockPhosphor", "Blips last 2 minutes"),
			 LOCTEXT("UnlockPhosphorDescription", "A sweep's blips last 2 minutes, from 30 seconds."),
			 {}, {}},
			{Research::EfficientUpkeep1, UFSEfficientUpkeep1Research::StaticClass(), LOCTEXT("ResearchUpkeep1", "Efficient Upkeep I"),
			 LOCTEXT("ResearchUpkeep1Description", "Leaner scanning of charted tiles."),
			 {{Cable, 200}, {CopperSheet, 100}},
			 TEXT("/FieldSurveyor/Art/Icons/IC_FSEfficientUpkeep1_256.IC_FSEfficientUpkeep1_256"), CableIcon,
			 LOCTEXT("UnlockUpkeep1", "20 MW per charted tile"),
			 LOCTEXT("UnlockUpkeep1Description", "Each charted tile draws 20 MW from every Survey Station, from 25 MW."),
			 {}, {}},
			{Research::EfficientUpkeep2, UFSEfficientUpkeep2Research::StaticClass(), LOCTEXT("ResearchUpkeep2", "Efficient Upkeep II"),
			 LOCTEXT("ResearchUpkeep2Description", "Charted tiles scanned under AI Limiter control."),
			 {{Quickwire, 200}, {AiLimiter, 25}},
			 TEXT("/FieldSurveyor/Art/Icons/IC_FSEfficientUpkeep2_256.IC_FSEfficientUpkeep2_256"), AiLimiterIcon,
			 LOCTEXT("UnlockUpkeep2", "15 MW per charted tile"),
			 LOCTEXT("UnlockUpkeep2Description", "Each charted tile draws 15 MW from every Survey Station, from 20 MW."),
			 {Research::EfficientUpkeep1}, {}},
			{Research::RemoteSweep, UFSRemoteSweepResearch::StaticClass(), LOCTEXT("ResearchRemote", "Remote Sweep"),
			 LOCTEXT("ResearchRemoteDescription", "Makes the Survey Tablet a remote for the nearest Survey Station."),
			 {{nullptr, 1}, {CrystalOscillator, 25}, {Quickwire, 100}},
			 TEXT("/FieldSurveyor/Art/Icons/IC_FSRemoteSweep_256.IC_FSRemoteSweep_256"), TabletIcon,
			 LOCTEXT("UnlockRemote", "Sweeps from the Survey Tablet"),
			 LOCTEXT("UnlockRemoteDescription",
			         "The Survey Tablet sweeps through the nearest Survey Station that can, and shows the blips. Its holder pays the Power Shard."),
			 {Research::ExtractorTelemetry}, {}},
		};
	}

	const FEntry* Find(const TArray<FEntry>& All, Research Kind)
	{
		return All.FindByPredicate([Kind](const FEntry& Each) { return Each.Kind == Kind; });
	}

	// Made after startup, so held by the root: the class default's references are not followed in
	// the cooked game (FSArt). Those of an earlier call (a spec's) let go.
	template <typename T>
	void LetGo(TArray<TObjectPtr<T>>& Objects)
	{
		for (T* Old : Objects)
		{
			if (Old)
			{
				Old->RemoveFromRoot();
			}
		}
		Objects.Reset();
	}
}

UFSResearch::UFSResearch()
{
	mType = ESchematicType::EST_MAM;
	mTechTier = 1; // the tree opens with Field Research, a Tier 1 milestone
	mTimeToComplete = 3.f; // as the game's own MAM research
#if WITH_EDITORONLY_DATA
	mIncludeInBuilds = EIncludeInBuilds::IIB_PublicBuilds;
#endif
}

void UFSResearch::ConfigureDefaults()
{
	using namespace FSResearchContent;
	UClass* InfoUnlock = LoadClass<UFGUnlockInfoOnly>(nullptr, UnlockInfoClass);
	UClass* DependencyClass = LoadClass<UFGSchematicPurchasedDependency>(nullptr, PurchasedDependency);
	UClass* SortedUnder = LoadClass<UObject>(nullptr, Category);
	for (const FEntry& Entry : Entries())
	{
		UFSResearch* Defaults = CastChecked<UFSResearch>(Entry.Class->GetDefaultObject());
		Defaults->mDisplayName = Entry.Name;
		Defaults->mDescription = Entry.Description;
		Defaults->mSchematicCategory = SortedUnder;
		Defaults->mCost.Reset();
		for (const FCost& Cost : Entry.Costs)
		{
			UClass* Item = Cost.Item ? LoadClass<UFGItemDescriptor>(nullptr, Cost.Item) : UFSSurveyTabletDescriptor::StaticClass();
			if (Item)
			{
				Defaults->mCost.Add(FItemAmount(Item, Cost.Amount));
			}
			else
			{
				UE_LOG(LogFieldSurveyor, Error, TEXT("Field Surveyor: research cost %s not found"), Cost.Item);
			}
		}

		UTexture2D* Icon = FSArt::LoadOwnOr<UTexture2D>(Entry.Icon, Entry.StandInIcon);
		Defaults->mSchematicIcon = FSlateBrush();
		Defaults->mSchematicIcon.SetResourceObject(Icon);
		Defaults->mSchematicIcon.ImageSize = FVector2D(256.0);
		Defaults->mSmallSchematicIcon = Icon;

		LetGo(Defaults->mUnlocks);
		UFGUnlockInfoOnly* Unlock = NewObject<UFGUnlockInfoOnly>(Defaults, InfoUnlock ? InfoUnlock : UFGUnlockInfoOnly::StaticClass());
		Unlock->mUnlockName = Entry.UnlockName;
		Unlock->mUnlockDescription = Entry.UnlockDescription;
		Unlock->mUnlockIconBig = Icon;
		Unlock->mUnlockIconSmall = Icon;
		Unlock->mUnlockIconCategory = Icon;
		Unlock->AddToRoot();
		Defaults->mUnlocks.Add(Unlock);

		// What must be bought first, as the game's own research says it: ours before it in the
		// tree, and the game's research of the same find.
		LetGo(Defaults->mSchematicDependencies);
		TArray<TSubclassOf<UFGSchematic>> Before;
		for (const Research Earlier : Entry.After)
		{
			Before.Add(ClassOf(Earlier));
		}
		for (const TCHAR* Path : Entry.AfterGame)
		{
			if (UClass* Game = LoadClass<UFGSchematic>(nullptr, Path))
			{
				Before.Add(Game);
			}
			else
			{
				UE_LOG(LogFieldSurveyor, Warning, TEXT("Field Surveyor: %s waits for no research: %s not found"),
				       *Entry.Name.ToString(), Path);
			}
		}
		if (Before.Num() > 0 && DependencyClass)
		{
			UFGSchematicPurchasedDependency* After = NewObject<UFGSchematicPurchasedDependency>(Defaults, DependencyClass);
			After->mSchematics = Before;
			After->mRequireAllSchematicsToBePurchased = true;
			After->AddToRoot();
			Defaults->mSchematicDependencies.Add(After);
		}
	}
}

TSubclassOf<UFSResearch> UFSResearch::ClassOf(Research Research)
{
	// Not from Entries(): the survey asks often.
	switch (Research)
	{
	case Research::SlugSignatures: return UFSSlugSignaturesResearch::StaticClass();
	case Research::CrashSiteTriangulation: return UFSCrashSiteTriangulationResearch::StaticClass();
	case Research::MercerResonance: return UFSMercerResonanceResearch::StaticClass();
	case Research::SomersloopResonance: return UFSSomersloopResonanceResearch::StaticClass();
	case Research::ExtractorTelemetry: return UFSExtractorTelemetryResearch::StaticClass();
	case Research::LongPersistencePhosphor: return UFSLongPersistencePhosphorResearch::StaticClass();
	case Research::EfficientUpkeep1: return UFSEfficientUpkeep1Research::StaticClass();
	case Research::EfficientUpkeep2: return UFSEfficientUpkeep2Research::StaticClass();
	case Research::RemoteSweep: return UFSRemoteSweepResearch::StaticClass();
	}
	return nullptr;
}

FText UFSResearch::NameOf(Research Research)
{
	const TArray<FSResearchContent::FEntry> All = FSResearchContent::Entries();
	const FSResearchContent::FEntry* Found = FSResearchContent::Find(All, Research);
	return Found ? Found->Name : FText::GetEmpty();
}

TArray<TSubclassOf<UFGSchematic>> UFSResearch::All()
{
	TArray<TSubclassOf<UFGSchematic>> Classes;
	for (const Research Each : FieldSurveyor::Domain::AllResearch)
	{
		Classes.Add(ClassOf(Each));
	}
	return Classes;
}

TArray<FString> UFSResearch::GameResearchBefore(Research Research)
{
	const TArray<FSResearchContent::FEntry> All = FSResearchContent::Entries();
	const FSResearchContent::FEntry* Found = FSResearchContent::Find(All, Research);
	TArray<FString> Paths;
	for (const TCHAR* Path : Found ? Found->AfterGame : TArray<const TCHAR*>())
	{
		Paths.Add(Path);
	}
	return Paths;
}

#undef LOCTEXT_NAMESPACE

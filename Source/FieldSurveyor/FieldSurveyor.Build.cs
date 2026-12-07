using UnrealBuildTool;

public class FieldSurveyor : ModuleRules
{
	public FieldSurveyor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		// FactoryGame's transitive dependencies (from Alpakit's C++ template)
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject",
			"Engine",
			"DeveloperSettings",
			"PhysicsCore",
			"InputCore",
			"GeometryCollectionEngine",
			"AnimGraphRuntime",
			"AssetRegistry",
			"NavigationSystem",
			"AIModule",
			"GameplayTasks",
			"SlateCore", "Slate", "UMG",
			"RenderCore",
			"CinematicCamera",
			"Foliage",
			"EnhancedInput",
			"NetCore",
			"GameplayTags",
			"Json", "JsonUtilities"
		});

		// Header stubs
		PublicDependencyModuleNames.Add("DummyHeaders");

		if (Target.Type == TargetRules.TargetType.Editor)
		{
			PublicDependencyModuleNames.Add("AnimGraph");
		}
		PublicDependencyModuleNames.AddRange(new string[] {"FactoryGame", "SML"});
		// The pure C++ core: Domain and Application.
		PublicDependencyModuleNames.Add("FieldSurveyorCore");
		PrivateDependencyModuleNames.AddRange(new string[] {
			"ReplicationGraph", // the survey is relevant to every player (UFGReplicationGraph)
		});
	}
}

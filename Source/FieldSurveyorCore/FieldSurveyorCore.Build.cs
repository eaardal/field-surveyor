using UnrealBuildTool;

// The pure C++ core: Domain and Application. Standard library only, so it also builds and is
// tested in the standalone CMake build. Only Private/ may touch Unreal (the module boilerplate).
public class FieldSurveyorCore : ModuleRules
{
	public FieldSurveyorCore(ReadOnlyTargetRules Target) : base(Target)
	{
		CppStandard = CppStandardVersion.Cpp20;
		PCHUsage = PCHUsageMode.NoPCHs;
		// Each .cpp has its own anonymous-namespace helpers; unity builds would merge them.
		bUseUnity = false;
		bEnableExceptions = false;
		bUseRTTI = false;

		PublicIncludePaths.Add(ModuleDirectory);
		PrivateDependencyModuleNames.Add("Core");
	}
}

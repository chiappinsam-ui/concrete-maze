using UnrealBuildTool;
public class ConcreteMaze : ModuleRules
{
	public ConcreteMaze(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "RHI", "AudioMixer" });
		PublicIncludePaths.Add(ModuleDirectory);
	}
}

using UnrealBuildTool;
public class ConcreteMaze : ModuleRules
{
	public ConcreteMaze(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "RHI", "RenderCore", "AudioMixer", "NetCore", "OnlineSubsystem", "OnlineSubsystemUtils", "Sockets", "HTTP", "Json", "EngineSettings", "Voice", "AudioCapture", "AudioCaptureCore" });
		PublicSystemLibraries.Add("bcrypt.lib");
		PublicIncludePaths.Add(ModuleDirectory);
	}
}

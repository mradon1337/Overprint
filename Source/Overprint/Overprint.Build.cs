using UnrealBuildTool;

public class Overprint : ModuleRules
{
	public Overprint(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] { "RHI", "RenderCore", "Core", "CoreUObject", "Engine", "InputCore", "NetCore", "AIModule", "Slate", "SlateCore", "PhysicsCore", "AnimationCore", "Json" });
	}
}

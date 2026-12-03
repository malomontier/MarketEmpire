using UnrealBuildTool;
public class MarketEmpire : ModuleRules
{
    public MarketEmpire(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Json", "AIModule" });
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "UMG", "NavigationSystem" });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("ApplicationCore");
    }
}


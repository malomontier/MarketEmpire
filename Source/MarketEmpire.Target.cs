using UnrealBuildTool;
public class MarketEmpireTarget : TargetRules
{
    public MarketEmpireTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("MarketEmpire");
    }
}

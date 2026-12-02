using UnrealBuildTool;
public class MarketEmpireEditorTarget : TargetRules
{
    public MarketEmpireEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("MarketEmpire");
    }
}

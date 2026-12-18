using UnrealBuildTool;
public class PhysiologyLabTarget : TargetRules
{
    public PhysiologyLabTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("PhysiologyLab");
    }
}

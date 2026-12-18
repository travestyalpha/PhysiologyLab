using UnrealBuildTool;
public class DistrictDemoEditorTarget : TargetRules
{
    public DistrictDemoEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("DistrictDemo");
    }
}

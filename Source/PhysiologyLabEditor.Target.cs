using UnrealBuildTool;
public class PhysiologyLabEditorTarget : TargetRules
{
    public PhysiologyLabEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("PhysiologyLab");
    }
}

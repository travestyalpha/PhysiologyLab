using UnrealBuildTool;
public class DistrictDemo : ModuleRules
{
    public DistrictDemo(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "InputCore", "HumanPhysiology", "HumanMonitor" });
    }
}

using UnrealBuildTool;
public class HumanMonitor : ModuleRules
{
    public HumanMonitor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "HumanPhysiology" });
    }
}

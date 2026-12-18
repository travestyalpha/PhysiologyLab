using UnrealBuildTool;
public class HumanPhysiology : ModuleRules
{
    public HumanPhysiology(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine" });
    }
}

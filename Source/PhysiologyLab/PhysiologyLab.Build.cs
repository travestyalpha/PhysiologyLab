using UnrealBuildTool;
public class PhysiologyLab : ModuleRules
{
    public PhysiologyLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "HumanPhysiology", "Slate", "SlateCore", "InputCore", "PhysicsCore", "Json", "JsonUtilities" });
    }
}

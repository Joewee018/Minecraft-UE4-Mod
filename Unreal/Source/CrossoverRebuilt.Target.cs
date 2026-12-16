using UnrealBuildTool;
public class CrossoverRebuiltTarget : TargetRules {
    public CrossoverRebuiltTarget(TargetInfo Target) : base(Target) {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("CrossoverRebuilt");
    }
}

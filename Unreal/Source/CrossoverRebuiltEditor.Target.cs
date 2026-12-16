using UnrealBuildTool;
public class CrossoverRebuiltEditorTarget : TargetRules {
    public CrossoverRebuiltEditorTarget(TargetInfo Target) : base(Target) {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("CrossoverRebuilt");
    }
}

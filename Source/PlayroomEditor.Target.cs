using UnrealBuildTool;
public class PlayroomEditorTarget : TargetRules
{
    public PlayroomEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("Playroom");
    }
}

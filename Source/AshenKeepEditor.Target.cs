using UnrealBuildTool;

public class AshenKeepEditorTarget : TargetRules
{
    public AshenKeepEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("AshenKeep");
    }
}

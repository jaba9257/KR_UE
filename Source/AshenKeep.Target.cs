using UnrealBuildTool;

public class AshenKeepTarget : TargetRules
{
    public AshenKeepTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("AshenKeep");
    }
}

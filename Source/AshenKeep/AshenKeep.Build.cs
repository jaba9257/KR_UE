using UnrealBuildTool;

public class AshenKeep : ModuleRules
{
    public AshenKeep(ReadOnlyTargetRules target) : base(target)
    {
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core", "CoreUObject", "Engine", "InputCore", "UMG", "Slate", "SlateCore",
            "AnimGraphRuntime", "AssetRegistry", "Niagara"
        });

        if (target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[]
            {
                "UnrealEd", "AnimGraph", "BlueprintGraph", "KismetCompiler", "NiagaraEditor"
            });
        }
    }
}

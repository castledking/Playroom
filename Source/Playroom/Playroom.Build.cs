using UnrealBuildTool;
public class Playroom : ModuleRules
{
    public Playroom(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateIncludePaths.Add(ModuleDirectory);
        bUseUnity = false;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Slate", "SlateCore", "ProceduralMeshComponent", "MeshDescription", "StaticMeshDescription", "MeshConversion"
        });
        // The playable title scene is read from the pak, never from a user slot.
        RuntimeDependencies.Add("$(ProjectDir)/Examples/GrandTourR40.sav", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Examples/CityExpress.sav", StagedFileType.UFS);
        CppStandard = CppStandardVersion.Cpp20;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput"
        });
    }
}

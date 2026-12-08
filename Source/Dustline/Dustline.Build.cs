using UnrealBuildTool;
public class Dustline : ModuleRules
{
	public Dustline(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;   // las .cpp comparten nombres a nivel de fichero: en unity el reparto cambia con cada edición y rompe la compilación
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Landscape", "ProceduralMeshComponent", "Slate", "SlateCore", "Json", "JsonUtilities", "AudioMixer", "RHI", "ApplicationCore" });
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "LandscapeEditor", "MeshDescription", "StaticMeshDescription", "AssetRegistry" });
		}
	}
}

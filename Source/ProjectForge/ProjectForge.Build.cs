using UnrealBuildTool;

public class ProjectForge : ModuleRules
{
	public ProjectForge(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		// Sin compilación unity: varios .cpp tienen ayudantes con el mismo nombre en espacios anónimos
		// (Utf8, LockOnTag, colores) y al juntarlos en un solo archivo chocan.
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "Slate", "SlateCore", "ProceduralMeshComponent", "RHI", "RenderCore", "ForgeCore"
		});
	}
}

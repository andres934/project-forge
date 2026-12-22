// Núcleo de reglas del juego en C++ puro (sin dependencias del motor).
// Unreal lo compila como módulo; Core/CMakeLists.txt lo compila fuera del motor
// para tests y simulaciones de balance.
using UnrealBuildTool;

public class ForgeCore : ModuleRules
{
	public ForgeCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		// Sin compilación unity, igual que ProjectForge: hay ayudantes con el mismo nombre (kPi, split, buildCatalog) en varios .cpp.
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] { "Core" });
	}
}

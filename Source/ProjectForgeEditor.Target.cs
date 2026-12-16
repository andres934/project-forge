using UnrealBuildTool;

public class ProjectForgeEditorTarget : TargetRules
{
	public ProjectForgeEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "ProjectForge", "ForgeCore" });
	}
}

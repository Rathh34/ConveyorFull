using UnrealBuildTool;

public class ConveyorUETarget : TargetRules
{
	public ConveyorUETarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("ConveyorUE");
	}
}

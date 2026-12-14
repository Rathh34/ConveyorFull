using System.IO;
using UnrealBuildTool;

public class ConveyorUE : ModuleRules
{
	public ConveyorUE(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		// The ConveyorCore folder is a copy of the native library, plain C++ built as part of this module
		PublicIncludePaths.Add(Path.Combine(ModuleDirectory, "ConveyorCore", "include"));
	}
}

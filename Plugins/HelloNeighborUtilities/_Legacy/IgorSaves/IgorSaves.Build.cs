// (c) XenFFly

using UnrealBuildTool;

public class IgorSaves : ModuleRules
{
	public IgorSaves(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "JsonUtilities", "Json" });

		PrivateDependencyModuleNames.AddRange(new string[] {  });
	}
}

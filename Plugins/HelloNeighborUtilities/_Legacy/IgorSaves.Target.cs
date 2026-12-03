// (c) XenFFly

using UnrealBuildTool;
using System.Collections.Generic;

public class IgorSavesTarget : TargetRules
{
	public IgorSavesTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V2;

		ExtraModuleNames.AddRange( new string[] { "IgorSaves" } );
	}
}

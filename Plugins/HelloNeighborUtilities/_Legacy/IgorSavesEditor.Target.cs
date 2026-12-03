// (c) XenFFly

using UnrealBuildTool;
using System.Collections.Generic;

public class IgorSavesEditorTarget : TargetRules
{
	public IgorSavesEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V2;

		ExtraModuleNames.AddRange( new string[] { "IgorSaves" } );
	}
}

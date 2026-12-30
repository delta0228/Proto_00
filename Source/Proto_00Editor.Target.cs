// Copyright Proto_00. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class Proto_00EditorTarget : TargetRules
{
	public Proto_00EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[]
		{
			"ProtoCore",
			"ProtoCombat",
			"ProtoAI",
			"ProtoWorldGen",
			"ProtoUI"
		});
	}
}

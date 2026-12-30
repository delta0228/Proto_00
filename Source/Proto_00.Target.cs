// Copyright Proto_00. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class Proto_00Target : TargetRules
{
	public Proto_00Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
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

// Copyright Proto_00. All Rights Reserved.

using UnrealBuildTool;

public class ProtoAI : ModuleRules
{
	public ProtoAI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"SignificanceManager",
			"ProtoCore"
		});
	}
}

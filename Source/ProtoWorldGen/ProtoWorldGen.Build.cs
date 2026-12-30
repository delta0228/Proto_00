// Copyright Proto_00. All Rights Reserved.

using UnrealBuildTool;

public class ProtoWorldGen : ModuleRules
{
	public ProtoWorldGen(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"NavigationSystem",
			"ProtoCore"
		});
	}
}

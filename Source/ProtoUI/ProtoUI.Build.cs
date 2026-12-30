// Copyright Proto_00. All Rights Reserved.

using UnrealBuildTool;

public class ProtoUI : ModuleRules
{
	public ProtoUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Slate",
			"SlateCore",
			"UMG",
			"GameplayAbilities",
			"ProtoCore",
			"ProtoCombat"
		});
	}
}

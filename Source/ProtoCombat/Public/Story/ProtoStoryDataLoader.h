// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Story/ProtoStoryTypes.h"

struct PROTOCOMBAT_API FProtoNpcStoryProfile
{
	FString DisplayName;
	FString RoleTag;
	FName InterviewedFlag = NAME_None;
	FString AmbientBark;
	FString PostInterviewBark;
	FString ConfrontBark;
	FString EpilogueBark;
	TArray<FProtoDialogueNode> Nodes;
};

/**
 * Runtime JSON SSoT loader for RPG dialogue trees (data/story/morgue_dock07_dialogue.json).
 * Decouples story authoring & Korean localization from C++ compilation while retaining
 * clean fallback defaults for isolated headless automation worlds.
 */
class PROTOCOMBAT_API FProtoStoryDataLoader
{
public:
	static bool LoadNpcProfileFromJson(
		FName NpcId,
		const FLinearColor& DefaultAccent,
		FProtoNpcStoryProfile& OutProfile);

	static void InvalidateCache();

private:
	static bool EnsureLoaded();
	static bool bLoadedAttempted;
	static TMap<FName, FProtoNpcStoryProfile> CachedProfiles;
};

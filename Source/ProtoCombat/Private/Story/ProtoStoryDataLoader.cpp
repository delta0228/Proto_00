// Copyright Proto_00. All Rights Reserved.

#include "Story/ProtoStoryDataLoader.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

bool FProtoStoryDataLoader::bLoadedAttempted = false;
TMap<FName, FProtoNpcStoryProfile> FProtoStoryDataLoader::CachedProfiles;

void FProtoStoryDataLoader::InvalidateCache()
{
	bLoadedAttempted = false;
	CachedProfiles.Reset();
}

bool FProtoStoryDataLoader::EnsureLoaded()
{
	if (bLoadedAttempted)
	{
		return CachedProfiles.Num() > 0;
	}
	bLoadedAttempted = true;
	CachedProfiles.Reset();

	const FString JsonPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("data/story/morgue_dock07_dialogue.json"));
	FString RawJson;
	if (!FFileHelper::LoadFileToString(RawJson, *JsonPath))
	{
		return false;
	}

	TSharedPtr<FJsonObject> RootObj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawJson);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* NpcArray = nullptr;
	if (!RootObj->TryGetArrayField(TEXT("npcs"), NpcArray) || !NpcArray)
	{
		return false;
	}

	for (const TSharedPtr<FJsonValue>& NpcVal : *NpcArray)
	{
		const TSharedPtr<FJsonObject> NpcObj = NpcVal.IsValid() ? NpcVal->AsObject() : nullptr;
		if (!NpcObj.IsValid())
		{
			continue;
		}

		FString NpcIdStr;
		if (!NpcObj->TryGetStringField(TEXT("npc_id"), NpcIdStr) || NpcIdStr.IsEmpty())
		{
			continue;
		}

		FProtoNpcStoryProfile Profile;
		NpcObj->TryGetStringField(TEXT("display_name"), Profile.DisplayName);
		NpcObj->TryGetStringField(TEXT("role_tag"), Profile.RoleTag);

		FString FlagStr;
		if (NpcObj->TryGetStringField(TEXT("interviewed_flag"), FlagStr) && !FlagStr.IsEmpty())
		{
			Profile.InterviewedFlag = FName(*FlagStr);
		}
		NpcObj->TryGetStringField(TEXT("ambient_bark"), Profile.AmbientBark);
		NpcObj->TryGetStringField(TEXT("post_interview_bark"), Profile.PostInterviewBark);
		NpcObj->TryGetStringField(TEXT("confront_bark"), Profile.ConfrontBark);
		NpcObj->TryGetStringField(TEXT("epilogue_bark"), Profile.EpilogueBark);

		const TArray<TSharedPtr<FJsonValue>>* NodesArray = nullptr;
		if (NpcObj->TryGetArrayField(TEXT("nodes"), NodesArray) && NodesArray)
		{
			for (const TSharedPtr<FJsonValue>& NodeVal : *NodesArray)
			{
				const TSharedPtr<FJsonObject> NodeObj = NodeVal.IsValid() ? NodeVal->AsObject() : nullptr;
				if (!NodeObj.IsValid())
				{
					continue;
				}

				FProtoDialogueNode Node;
				FString NodeIdStr;
				if (!NodeObj->TryGetStringField(TEXT("node_id"), NodeIdStr) || NodeIdStr.IsEmpty())
				{
					continue;
				}
				Node.NodeId = FName(*NodeIdStr);
				NodeObj->TryGetStringField(TEXT("speaker_name"), Node.SpeakerName);
				NodeObj->TryGetStringField(TEXT("speaker_role"), Node.SpeakerRole);
				NodeObj->TryGetStringField(TEXT("mood"), Node.SpeakerMood);
				NodeObj->TryGetStringField(TEXT("portrait_code"), Node.PortraitCode);
				NodeObj->TryGetStringField(TEXT("stage_direction"), Node.StageDirection);
				NodeObj->TryGetStringField(TEXT("line_text"), Node.LineText);

				double ZoomVal = 880.0;
				if (NodeObj->TryGetNumberField(TEXT("camera_zoom_arm_cm"), ZoomVal))
				{
					Node.CameraZoomArmCm = static_cast<float>(ZoomVal);
				}
				double PitchVal = -24.0;
				if (NodeObj->TryGetNumberField(TEXT("camera_pitch_deg"), PitchVal))
				{
					Node.CameraPitchDeg = static_cast<float>(PitchVal);
				}

				FString AutoNextStr;
				if (NodeObj->TryGetStringField(TEXT("auto_next_node_id"), AutoNextStr) && !AutoNextStr.IsEmpty())
				{
					Node.AutoNextNodeId = FName(*AutoNextStr);
				}
				FString EnterFlagStr;
				if (NodeObj->TryGetStringField(TEXT("grant_flag_on_enter"), EnterFlagStr) && !EnterFlagStr.IsEmpty())
				{
					Node.GrantStoryFlagOnEnter = FName(*EnterFlagStr);
				}
				bool bBossExit = false;
				if (NodeObj->TryGetBoolField(TEXT("triggers_boss_on_exit"), bBossExit))
				{
					Node.bTriggersBossOnExit = bBossExit;
				}

				const TArray<TSharedPtr<FJsonValue>>* ChoicesArray = nullptr;
				if (NodeObj->TryGetArrayField(TEXT("choices"), ChoicesArray) && ChoicesArray)
				{
					for (const TSharedPtr<FJsonValue>& ChoiceVal : *ChoicesArray)
					{
						const TSharedPtr<FJsonObject> ChoiceObj = ChoiceVal.IsValid() ? ChoiceVal->AsObject() : nullptr;
						if (!ChoiceObj.IsValid())
						{
							continue;
						}
						FProtoDialogueChoice C;
						ChoiceObj->TryGetStringField(TEXT("tag"), C.ChoiceTag);
						ChoiceObj->TryGetStringField(TEXT("text"), C.ChoiceText);

						FString NextStr;
						if (ChoiceObj->TryGetStringField(TEXT("next_node_id"), NextStr) && !NextStr.IsEmpty())
						{
							C.NextNodeId = FName(*NextStr);
						}
						double ClueIdx = -1.0;
						if (ChoiceObj->TryGetNumberField(TEXT("required_clue_index"), ClueIdx))
						{
							C.RequiredClueIndex = FMath::RoundToInt(ClueIdx);
						}
						FString ReqFlagStr;
						if (ChoiceObj->TryGetStringField(TEXT("required_story_flag"), ReqFlagStr) && !ReqFlagStr.IsEmpty())
						{
							C.RequiredStoryFlag = FName(*ReqFlagStr);
						}
						FString GrantFlagStr;
						if (ChoiceObj->TryGetStringField(TEXT("grant_story_flag"), GrantFlagStr) && !GrantFlagStr.IsEmpty())
						{
							C.GrantStoryFlag = FName(*GrantFlagStr);
						}
						bool bFlag = false;
						if (ChoiceObj->TryGetBoolField(TEXT("triggers_boss"), bFlag))
						{
							C.bTriggersBossConfrontation = bFlag;
						}
						if (ChoiceObj->TryGetBoolField(TEXT("critical"), bFlag))
						{
							C.bIsCriticalBeat = bFlag;
						}
						Node.Choices.Add(C);
					}
				}

				Profile.Nodes.Add(Node);
			}
		}

		CachedProfiles.Add(FName(*NpcIdStr), MoveTemp(Profile));
	}

	return CachedProfiles.Num() > 0;
}

bool FProtoStoryDataLoader::LoadNpcProfileFromJson(
	FName NpcId,
	const FLinearColor& DefaultAccent,
	FProtoNpcStoryProfile& OutProfile)
{
	if (!EnsureLoaded())
	{
		return false;
	}
	const FProtoNpcStoryProfile* Found = CachedProfiles.Find(NpcId);
	if (!Found)
	{
		return false;
	}

	OutProfile = *Found;
	for (FProtoDialogueNode& Node : OutProfile.Nodes)
	{
		if (Node.NodeId == FName(TEXT("KYLE_CONFESSION")) || Node.NodeId == FName(TEXT("KYLE_COMBAT_TAUNT")))
		{
			Node.AccentColor = FLinearColor(0.95f, 0.22f, 0.18f, 1.0f);
		}
		else if (Node.NodeId == FName(TEXT("VAUBAN_EPILOGUE_1")) || Node.NodeId == FName(TEXT("VAUBAN_EPILOGUE_2")))
		{
			Node.AccentColor = FLinearColor(0.26f, 0.84f, 0.66f, 1.0f);
		}
		else
		{
			Node.AccentColor = DefaultAccent;
		}
	}
	return OutProfile.Nodes.Num() > 0;
}

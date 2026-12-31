// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ProtoStoryTypes.generated.h"

UENUM(BlueprintType)
enum class EProtoNpcArchetype : uint8
{
	VaubanPartner = 0,
	HumanOfficer,
	BelariWorker,
	OrpinEngineer,
	MachineMonk,
	KyleSuspect
};

/**
 * Single interactive choice inside an RPG branching dialogue node.
 * Supports clue-gated evidence presentation (EV-01..EV-05), story-flag gating,
 * RPG disposition flags, and direct transition into the Boss Encounter cutscene.
 */
USTRUCT(BlueprintType)
struct PROTOCORE_API FProtoDialogueChoice
{
	GENERATED_BODY()

	/** Short RPG tag prefix such as "[LOGIC]", "[EMPATHY]", "[EVIDENCE: EV-01]", "[ACCUSATION]". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString ChoiceTag;

	/** Player-facing choice text. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString ChoiceText;

	/** Next dialogue node ID to jump to (NAME_None exits dialogue). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName NextNodeId = NAME_None;

	/** Optional clue index (0..4 for EV-01..EV-05) required to unlock this choice (-1 = no clue required). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	int32 RequiredClueIndex = -1;

	/** Optional story flag required to unlock this choice. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName RequiredStoryFlag = NAME_None;

	/** Optional story flag granted on the server when this choice is picked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName GrantStoryFlag = NAME_None;

	/** If true, selecting this choice transitions into the 3D Boss Confrontation cutscene & fight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	bool bTriggersBossConfrontation = false;

	/** If true, highlights this choice as a dramatic confrontation / accusation beat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	bool bIsCriticalBeat = false;
};

/**
 * Single authored RPG dialogue beat with speaker metadata, stage direction,
 * smooth dialogue camera framing overrides, and branching choices.
 */
USTRUCT(BlueprintType)
struct PROTOCORE_API FProtoDialogueNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName NodeId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString SpeakerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString SpeakerRole;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString SpeakerMood = TEXT("CALM");

	/** Tactical OVA portrait silhouette key (VAUBAN, MARCEL, TARSEM, NUL, SERAPH, KYLE, SYSTEM). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString PortraitCode = TEXT("VAUBAN");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FLinearColor AccentColor = FLinearColor(0.32f, 0.78f, 0.96f, 1.0f);

	/** Dramatic RPG stage cue shown above the spoken dialogue line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString StageDirection;

	/** Spoken dialogue line revealed via typewriter effect. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString LineText;

	/** Target camera arm distance during this dialogue beat (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	float CameraZoomArmCm = 920.0f;

	/** Target camera pitch during this dialogue beat (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	float CameraPitchDeg = -25.0f;

	/** Next node when advancing linearly with Space/E/Click (used when Choices is empty). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName AutoNextNodeId = NAME_None;

	/** Story flag granted automatically upon entering this node. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName GrantStoryFlagOnEnter = NAME_None;

	/** Optional chapter banner title triggered upon entering this node. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString TriggerBannerTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString TriggerBannerSubtitle;

	/** If true, completing/exiting this node launches the Boss Confrontation cutscene. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	bool bTriggersBossOnExit = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	TArray<FProtoDialogueChoice> Choices;
};

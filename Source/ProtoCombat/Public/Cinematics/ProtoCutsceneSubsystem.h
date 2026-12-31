// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "Subsystems/WorldSubsystem.h"
#include "ProtoCutsceneSubsystem.generated.h"

class ALevelSequenceActor;
class AProtoBossCharacter;
class ULevelSequence;
class ULevelSequencePlayer;

/**
 * Configurable playback, skip grace-period, and camera handoff parameters for non-interactive cutscenes.
 * Exposed as a USTRUCT so zero timing or blend values are hardcoded in gameplay logic.
 */
USTRUCT(BlueprintType)
struct PROTOCOMBAT_API FProtoCutscenePlaybackConfig
{
	GENERATED_BODY()

	/** Grace window before skip input (ESC/Space) is accepted, preventing accidental instant skips. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Cinematics")
	float SkipGraceDelaySec = 0.40f;

	/** Smooth view-target blend duration when handing camera back to the fixed -52 deg isometric player camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Cinematics")
	float CameraBlendOutSec = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Cinematics")
	TEnumAsByte<EViewTargetBlendFunction> CameraBlendFunc = VTBlend_Cubic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Cinematics")
	float CameraBlendExp = 2.0f;

	/** When true, skipping calls GoToEndAndStop() so end-frame state rules execute cleanly; otherwise calls Stop(). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Cinematics")
	bool bUseGoToEndOnSkip = true;

	/** Server-authoritative safety ceiling matching the sequence duration (6.50s = 156 frames @ 24fps). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Cinematics")
	float ServerFallbackDurationSec = 6.50f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Cinematics")
	FString CutsceneTitle = TEXT("HEAVY MOBILE UNIT // MECHA WARDEN");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Cinematics")
	FString CutsceneSubtitle = TEXT("CLASS: 450CM ASSAULT FRAME  //  SECTOR-07 HANGAR BAY");
};

struct FProtoCutsceneInputSnapshot
{
	bool bValid = false;
	bool bShowMouseCursor = true;
	bool bEnableClickEvents = true;
	bool bEnableMouseOverEvents = true;
	float PreviousGlobalTimeDilation = 1.0f;
	TWeakObjectPtr<AActor> PreviousViewTarget;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProtoCutsceneFinished, bool, bWasSkipped);

/**
 * Runtime Cutscene Controller (UE 5.9, Listen Server + Local Playback).
 *
 * Guarantees (per cinematic-sequence-director / ue5-9-sequencer.md):
 *  - Pure Runtime module (ProtoCombat): zero UnrealEd / SequencerScripting dependencies.
 *  - Server-authoritative encounter trigger, AI freeze & invulnerability gate (via AProtoGameStateBase),
 *    and Listen Server Host/Any-Player Skip synchronization.
 *  - Snapshot-and-restore input/cursor/TimeDilation wrapper (does NOT rely on Sequencer's built-in input lock).
 *  - Single idempotent EndCutsceneCleanup() shared across normal finish, skip, null/invalid asset guard,
 *    duplicate trigger guard, and Deinitialize() (level unload).
 *  - Seamless 0-snap handoff: calls SetViewTargetWithBlend() to player pawn BEFORE tearing down the sequence actor.
 */
UCLASS()
class PROTOCOMBAT_API UProtoCutsceneSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	/** Server-authoritative entry point triggered when a player enters Boss encounter range. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	bool ServerTriggerBossEncounterCutscene(
		ULevelSequence* SequenceAsset,
		AProtoBossCharacter* BossActor,
		const FProtoCutscenePlaybackConfig& Config);

	/** Local client playback start (invoked directly on Listen Server Host and via reliable Client RPC on remote clients). */
	bool StartLocalSequencePlayback(ULevelSequence* SequenceAsset, const FProtoCutscenePlaybackConfig& Config);

	/** Local client playback stop (invoked via Client RPC when any player skips on Listen Server). */
	void StopLocalSequencePlayback(bool bWasSkipped);

	/** Local player skip request (ESC / Space); enforces SkipGraceDelaySec and syncs skip to all Listen Server players. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	bool RequestSkipCutscene(bool bIgnoreGraceDelay = false);

	/** Server-authoritative immediate skip for all players (Policy: Host or any player skip ends cutscene for all). */
	void ServerForceSkipCutscene();

	/** Returns true while either server cutscene gate or local playback is active. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	bool IsCutsceneActive() const;

	/** Returns elapsed local/server playback time in seconds (0 if inactive). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	float GetCutsceneElapsedSec() const;

	/** Returns true if the skip grace delay has elapsed and skip input is currently accepted. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	bool CanAcceptSkipInput() const;

	/** Returns true if the Boss Encounter cutscene has already played once in this world. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	bool HasBossEncounterCutscenePlayed() const { return bBossCutsceneCompleted; }

	/** Resets one-shot completion state (for automation tests or arena resets). */
	void ResetCutsceneTriggerState();

	/** Single idempotent cleanup invoked by all 5 exit paths (normal end, skip, invalid asset, duplicate guard, unload). */
	void EndCutsceneCleanup(bool bWasSkipped, bool bIsWorldTeardown = false);

	UPROPERTY(BlueprintAssignable, Category = "Proto|Cinematics")
	FOnProtoCutsceneFinished OnCutsceneFinished;

private:
	UFUNCTION()
	void HandleSequenceFinished();

	UFUNCTION()
	void HandleSequenceStopped();

	void HandleServerFallbackTimerElapsed();
	void UnbindSequenceDelegates();
	void CaptureInputSnapshot();
	void RestoreInputSnapshot(bool bSnapImmediate);

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequencePlayer> ActiveSequencePlayer;

	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> ActiveSequenceActor;

	FProtoCutscenePlaybackConfig ActiveConfig;
	FProtoCutsceneInputSnapshot InputSnapshot;

	FTimerHandle ServerFallbackTimerHandle;
	double CutsceneStartLocalTimeSec = 0.0;
	bool bServerCutsceneActive = false;
	bool bLocalPlaybackActive = false;
	bool bBossCutsceneCompleted = false;
	bool bIsCleaningUp = false;
};

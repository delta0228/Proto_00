// Copyright Proto_00. All Rights Reserved.

#include "Cinematics/ProtoCutsceneSubsystem.h"
#include "Boss/ProtoBossCharacter.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Character/ProtoPlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/ProtoGameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieSceneSequencePlaybackSettings.h"
#include "TimerManager.h"

void UProtoCutsceneSubsystem::Deinitialize()
{
	// Exit Path 5: Level unload / world teardown — idempotent cleanup with immediate restore
	EndCutsceneCleanup(true, true);
	Super::Deinitialize();
}

bool UProtoCutsceneSubsystem::ServerTriggerBossEncounterCutscene(
	ULevelSequence* SequenceAsset,
	AProtoBossCharacter* BossActor,
	const FProtoCutscenePlaybackConfig& Config)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return false;
	}

	// Exit Path 3: Duplicate trigger guard
	if (bServerCutsceneActive || bLocalPlaybackActive || bBossCutsceneCompleted)
	{
		return false;
	}

	// Exit Path 4: Null / missing LevelSequence asset guard — never leave AI or inputs stuck
	if (!IsValid(SequenceAsset))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProtoCutscene] Boss encounter sequence asset is null or invalid; aborting cleanly."));
		EndCutsceneCleanup(false);
		return false;
	}

	ActiveConfig = Config;
	bServerCutsceneActive = true;
	bBossCutsceneCompleted = true;
	CutsceneStartLocalTimeSec = World->GetTimeSeconds();

	if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
	{
		GS->SetBossIntroCutsceneActive(true, Config.CutsceneTitle, Config.CutsceneSubtitle);
	}

	// Server authoritative ceiling timer ensures AI/invulnerability always release even on client frame drops
	const float SafeDuration = FMath::Max(Config.ServerFallbackDurationSec, 0.25f) + 0.35f;
	World->GetTimerManager().ClearTimer(ServerFallbackTimerHandle);
	World->GetTimerManager().SetTimer(
		ServerFallbackTimerHandle,
		this,
		&UProtoCutsceneSubsystem::HandleServerFallbackTimerElapsed,
		SafeDuration,
		false);

	bool bAnyControllerStarted = false;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (AProtoPlayerController* PC = Cast<AProtoPlayerController>(It->Get()))
		{
			PC->ClientStartBossEncounterCutscene(SequenceAsset, Config);
			bAnyControllerStarted = true;
		}
	}

	// In headless/automation test worlds with no PlayerController, still keep server state valid for testing
	if (!bAnyControllerStarted)
	{
		UE_LOG(LogTemp, Log, TEXT("[ProtoCutscene] Server cutscene gate opened (no PlayerController present in test world)."));
	}

	return true;
}

bool UProtoCutsceneSubsystem::StartLocalSequencePlayback(
	ULevelSequence* SequenceAsset,
	const FProtoCutscenePlaybackConfig& Config)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// Duplicate local playback guard
	if (bLocalPlaybackActive)
	{
		return false;
	}

	// Null / missing asset guard
	if (!IsValid(SequenceAsset))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProtoCutscene] Local playback received null ULevelSequence; running idempotent cleanup."));
		EndCutsceneCleanup(false);
		return false;
	}

	ActiveConfig = Config;
	CutsceneStartLocalTimeSec = World->GetTimeSeconds();

	// Snapshot player input/cursor/TimeDilation BEFORE touching anything
	CaptureInputSnapshot();

	// Explicitly disable Sequencer's built-in input/HUD locks; Proto_00's own wrapper owns input + HUD cleanly
	FMovieSceneSequencePlaybackSettings PlaybackSettings;
	PlaybackSettings.bAutoPlay = false;
	PlaybackSettings.PlayRate = 1.0f;
	PlaybackSettings.StartTime = 0.0f;
	PlaybackSettings.bDisableMovementInput = false;
	PlaybackSettings.bDisableLookAtInput = false;
	PlaybackSettings.bHidePlayer = false;
	PlaybackSettings.bHideHud = false;
	PlaybackSettings.bDisableCameraCuts = false;
	PlaybackSettings.bPauseAtEnd = false;
	PlaybackSettings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;

	ALevelSequenceActor* SpawnedActor = nullptr;
	ULevelSequencePlayer* CreatedPlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(
		World,
		SequenceAsset,
		PlaybackSettings,
		SpawnedActor);

	if (!CreatedPlayer || !SpawnedActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProtoCutscene] CreateLevelSequencePlayer failed; restoring state cleanly."));
		EndCutsceneCleanup(false);
		return false;
	}

	ActiveSequencePlayer = CreatedPlayer;
	ActiveSequenceActor = SpawnedActor;
	bLocalPlaybackActive = true;

	// Clear any stale delegates before binding
	UnbindSequenceDelegates();
	ActiveSequencePlayer->OnFinished.AddDynamic(this, &UProtoCutsceneSubsystem::HandleSequenceFinished);
	ActiveSequencePlayer->OnStop.AddDynamic(this, &UProtoCutsceneSubsystem::HandleSequenceStopped);

	// Hide cursor during cinematic playback (restored by RestoreInputSnapshot in EndCutsceneCleanup)
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (PC->IsLocalController())
		{
			PC->bShowMouseCursor = false;
			PC->bEnableClickEvents = false;
			PC->bEnableMouseOverEvents = false;
		}
	}

	ActiveSequencePlayer->Play();
	return true;
}

void UProtoCutsceneSubsystem::StopLocalSequencePlayback(bool bWasSkipped)
{
	if (!bLocalPlaybackActive && !ActiveSequencePlayer && !ActiveSequenceActor)
	{
		return;
	}

	if (IsValid(ActiveSequencePlayer))
	{
		// Unbind BEFORE calling Stop/GoToEndAndStop to prevent recursive cleanup re-entry
		UnbindSequenceDelegates();
		if (bWasSkipped && ActiveConfig.bUseGoToEndOnSkip)
		{
			ActiveSequencePlayer->GoToEndAndStop();
		}
		else
		{
			ActiveSequencePlayer->Stop();
		}
	}

	EndCutsceneCleanup(bWasSkipped);
}

bool UProtoCutsceneSubsystem::RequestSkipCutscene(bool bIgnoreGraceDelay)
{
	if (!IsCutsceneActive())
	{
		return false;
	}
	if (!bIgnoreGraceDelay && !CanAcceptSkipInput())
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	if (World->GetNetMode() == NM_Client)
	{
		if (AProtoPlayerController* LocalPC = Cast<AProtoPlayerController>(World->GetFirstPlayerController()))
		{
			LocalPC->ServerRequestSkipBossCutscene();
			return true;
		}
		return false;
	}

	ServerForceSkipCutscene();
	return true;
}

void UProtoCutsceneSubsystem::ServerForceSkipCutscene()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	// Approved Skip Policy: Host or any player skip immediately ends cutscene for ALL connected players
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (AProtoPlayerController* PC = Cast<AProtoPlayerController>(It->Get()))
		{
			PC->ClientStopBossEncounterCutscene(true);
		}
	}

	EndCutsceneCleanup(true);
}

bool UProtoCutsceneSubsystem::IsCutsceneActive() const
{
	if (bLocalPlaybackActive || bServerCutsceneActive)
	{
		return true;
	}
	if (const UWorld* World = GetWorld())
	{
		if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
		{
			return GS->IsBossIntroCutsceneActive();
		}
	}
	return false;
}

float UProtoCutsceneSubsystem::GetCutsceneElapsedSec() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}
	if (bLocalPlaybackActive || bServerCutsceneActive)
	{
		return FMath::Max(0.0f, static_cast<float>(World->GetTimeSeconds() - CutsceneStartLocalTimeSec));
	}
	if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
	{
		return GS->GetBossIntroCutsceneElapsedSec();
	}
	return 0.0f;
}

bool UProtoCutsceneSubsystem::CanAcceptSkipInput() const
{
	return IsCutsceneActive() && (GetCutsceneElapsedSec() >= FMath::Max(0.0f, ActiveConfig.SkipGraceDelaySec));
}

void UProtoCutsceneSubsystem::ResetCutsceneTriggerState()
{
	EndCutsceneCleanup(false);
	bBossCutsceneCompleted = false;
}

void UProtoCutsceneSubsystem::HandleSequenceFinished()
{
	// Exit Path 1: Normal playback completion
	EndCutsceneCleanup(false);
}

void UProtoCutsceneSubsystem::HandleSequenceStopped()
{
	// Exit Path 2: External or programmatic stop
	EndCutsceneCleanup(true);
}

void UProtoCutsceneSubsystem::HandleServerFallbackTimerElapsed()
{
	// Server ceiling guard: guarantee gameplay always resumes even if local playback finished late
	if (bServerCutsceneActive || bLocalPlaybackActive)
	{
		ServerForceSkipCutscene();
	}
}

void UProtoCutsceneSubsystem::UnbindSequenceDelegates()
{
	if (IsValid(ActiveSequencePlayer))
	{
		ActiveSequencePlayer->OnFinished.RemoveDynamic(this, &UProtoCutsceneSubsystem::HandleSequenceFinished);
		ActiveSequencePlayer->OnStop.RemoveDynamic(this, &UProtoCutsceneSubsystem::HandleSequenceStopped);
	}
}

void UProtoCutsceneSubsystem::CaptureInputSnapshot()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	InputSnapshot.bValid = true;
	InputSnapshot.PreviousGlobalTimeDilation = UGameplayStatics::GetGlobalTimeDilation(World);

	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		InputSnapshot.bShowMouseCursor = PC->bShowMouseCursor;
		InputSnapshot.bEnableClickEvents = PC->bEnableClickEvents;
		InputSnapshot.bEnableMouseOverEvents = PC->bEnableMouseOverEvents;
		InputSnapshot.PreviousViewTarget = PC->GetViewTarget();
	}
}

void UProtoCutsceneSubsystem::RestoreInputSnapshot(bool bSnapImmediate)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		InputSnapshot.bValid = false;
		return;
	}

	// Always restore Time Dilation back to 1.0 (or pre-cutscene baseline) so slow-motion never leaks
	const float TargetDilation = InputSnapshot.bValid && InputSnapshot.PreviousGlobalTimeDilation > 0.01f
		? InputSnapshot.PreviousGlobalTimeDilation
		: 1.0f;
	UGameplayStatics::SetGlobalTimeDilation(World, TargetDilation);

	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (PC->IsLocalController())
		{
			// 1-Frame Snap Prevention: blend view target back to Player Pawn BEFORE destroying the sequence actor
			AActor* TargetView = PC->GetPawn();
			if (!IsValid(TargetView))
			{
				TargetView = InputSnapshot.PreviousViewTarget.Get();
			}
			if (IsValid(TargetView))
			{
				const float BlendSec = bSnapImmediate ? 0.0f : FMath::Max(0.0f, ActiveConfig.CameraBlendOutSec);
				PC->SetViewTargetWithBlend(
					TargetView,
					BlendSec,
					ActiveConfig.CameraBlendFunc,
					ActiveConfig.CameraBlendExp,
					true);
			}

			PC->bShowMouseCursor = InputSnapshot.bValid ? InputSnapshot.bShowMouseCursor : true;
			PC->bEnableClickEvents = InputSnapshot.bValid ? InputSnapshot.bEnableClickEvents : true;
			PC->bEnableMouseOverEvents = InputSnapshot.bValid ? InputSnapshot.bEnableMouseOverEvents : true;

			FInputModeGameAndUI InputMode;
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			InputMode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(InputMode);
		}
	}

	InputSnapshot.bValid = false;
	InputSnapshot.PreviousViewTarget = nullptr;
}

void UProtoCutsceneSubsystem::EndCutsceneCleanup(bool bWasSkipped, bool bIsWorldTeardown)
{
	if (bIsCleaningUp)
	{
		return;
	}

	const bool bHadAnyState =
		bLocalPlaybackActive || bServerCutsceneActive || ActiveSequencePlayer != nullptr || ActiveSequenceActor != nullptr || InputSnapshot.bValid;
	if (!bHadAnyState)
	{
		return;
	}

	bIsCleaningUp = true;

	UWorld* World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(ServerFallbackTimerHandle);
	}

	// 1. Unbind sequence delegates first
	UnbindSequenceDelegates();

	// 2. Hand camera & input back to player BEFORE tearing down the LevelSequenceActor (prevents 1-frame snap!)
	if (!bIsWorldTeardown)
	{
		RestoreInputSnapshot(bWasSkipped);
	}
	else
	{
		InputSnapshot.bValid = false;
	}

	// 3. Tear down LevelSequencePlayer & destroy transient LevelSequenceActor
	if (IsValid(ActiveSequencePlayer))
	{
		if (ActiveSequencePlayer->IsPlaying())
		{
			ActiveSequencePlayer->Stop();
		}
		ActiveSequencePlayer->TearDown();
	}
	ActiveSequencePlayer = nullptr;

	if (IsValid(ActiveSequenceActor))
	{
		ActiveSequenceActor->Destroy();
	}
	ActiveSequenceActor = nullptr;

	// 4. Release server-authoritative cutscene gate (AI freeze + invulnerability + replicated HUD letterbox)
	if (World && World->GetNetMode() != NM_Client)
	{
		if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
		{
			GS->SetBossIntroCutsceneActive(false);
		}
	}

	const bool bShouldBroadcast = (bLocalPlaybackActive || bServerCutsceneActive) && !bIsWorldTeardown;
	bLocalPlaybackActive = false;
	bServerCutsceneActive = false;
	bIsCleaningUp = false;

	if (bShouldBroadcast)
	{
		OnCutsceneFinished.Broadcast(bWasSkipped);
	}
}

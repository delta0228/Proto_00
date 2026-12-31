// Copyright Proto_00. All Rights Reserved.

#include "Character/ProtoPlayerController.h"
#include "Boss/ProtoBossCharacter.h"
#include "Camera/ProtoCameraRigComponent.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Cinematics/ProtoCutsceneSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Game/ProtoGameStateBase.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "InputActionValue.h"
#include "Investigation/ProtoClueInteractable.h"
#include "LevelSequence.h"
#include "Movement/ProtoCharacterMovementComponent.h"
#include "ProtoGameplayTags.h"
#include "Story/ProtoStoryNPC.h"

AProtoPlayerController::AProtoPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
}

void AProtoPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);

		if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			if (DefaultMappingContext)
			{
				InputSubsystem->AddMappingContext(DefaultMappingContext, 0);
			}
		}
	}
}

void AProtoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (MoveAction)
		{
			EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AProtoPlayerController::HandleMoveInput);
		}

		if (DodgeSprintAction)
		{
			EIC->BindAction(DodgeSprintAction, ETriggerEvent::Started, this, &AProtoPlayerController::HandleDodgeSprintStarted);
			EIC->BindAction(DodgeSprintAction, ETriggerEvent::Completed, this, &AProtoPlayerController::HandleDodgeSprintReleased);
			EIC->BindAction(DodgeSprintAction, ETriggerEvent::Canceled, this, &AProtoPlayerController::HandleDodgeSprintReleased);
		}

		if (PrimaryAttackAction)
		{
			EIC->BindAction(PrimaryAttackAction, ETriggerEvent::Started, this, &AProtoPlayerController::HandlePrimaryAttackStarted);
		}

		if (ToggleTelemetryAction)
		{
			EIC->BindAction(ToggleTelemetryAction, ETriggerEvent::Started, this, &AProtoPlayerController::HandleToggleTelemetry);
		}
	}

	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &AProtoPlayerController::HandleToggleTelemetry);
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AProtoPlayerController::HandleSkipCutscenePressed);
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AProtoPlayerController::HandleInteractCluePressed);
		InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AProtoPlayerController::HandleToggleCaseNotebookPressed);
		InputComponent->BindKey(EKeys::One, IE_Pressed, this, &AProtoPlayerController::HandleDeductionChoice1);
		InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AProtoPlayerController::HandleDeductionChoice2);
		InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AProtoPlayerController::HandleDeductionChoice3);
		InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AProtoPlayerController::HandleDialogueChoice4);
		if (!DodgeSprintAction)
		{
			InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AProtoPlayerController::AdvanceOrCompleteDialogue);
		}
		if (!PrimaryAttackAction)
		{
			InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AProtoPlayerController::HandlePrimaryAttackStarted);
		}
		InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AProtoPlayerController::HandleSecondaryAttackStarted);
	}
}

void AProtoPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (!IsLocalController())
	{
		return;
	}

	if (IsCutsceneInputLocked())
	{
		bDodgeSprintHeld = false;
		bSprintActivatedDuringHold = false;
		if (bDialogueActive)
		{
			EndDialogue();
		}
		if (bClueInspectionActive)
		{
			EndClueInspection();
		}
		return;
	}

	if (bDialogueActive)
	{
		bDodgeSprintHeld = false;
		bSprintActivatedDuringHold = false;
		if (AProtoStoryNPC* Npc = ActiveDialogueNpc.Get())
		{
			Npc->SetDialogueActingState(true, CurrentDialogueNode.SpeakerMood, !IsDialogueTypewriterFinished());
		}
		return;
	}

	if (bClueInspectionActive)
	{
		bDodgeSprintHeld = false;
		bSprintActivatedDuringHold = false;
		return;
	}

	// P1-07: Holding Dodge/Sprint key for >= 0.30s transitions into Sprint (+50%, 600 cm/s)
	if (bDodgeSprintHeld && !bSprintActivatedDuringHold)
	{
		if (const UWorld* World = GetWorld())
		{
			if ((World->GetTimeSeconds() - DodgeSprintPressTimeSec) >= ProtoADR::SprintHoldThresholdSec)
			{
				bSprintActivatedDuringHold = true;
				if (AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
				{
					if (UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(ProtoChar->GetAbilitySystemComponent()))
					{
						ASC->TryActivateOrBufferAbilityByTag(ProtoGameplayTags::Ability_Movement_Sprint, EProtoCancelPriority::Move);
					}
				}
			}
		}
	}

	// Bulletproof WASD fallback along ADR Yaw=45 deg isometric axes when EnhancedInput MoveAction did not fire this frame
	if (!bMoveInputReceivedThisFrame && !bCaseNotebookOpen)
	{
		float MoveY = 0.0f;
		float MoveX = 0.0f;
		if (IsInputKeyDown(EKeys::W)) MoveY += 1.0f;
		if (IsInputKeyDown(EKeys::S)) MoveY -= 1.0f;
		if (IsInputKeyDown(EKeys::D)) MoveX += 1.0f;
		if (IsInputKeyDown(EKeys::A)) MoveX -= 1.0f;
		if (!FMath::IsNearlyZero(MoveX) || !FMath::IsNearlyZero(MoveY))
		{
			if (APawn* ControlledPawn = GetPawn())
			{
				const FRotator CameraYawRot(0.0, ProtoADR::CameraYawDeg, 0.0);
				const FVector ScreenUpDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::X);
				const FVector ScreenRightDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::Y);
				FVector2D Axis(MoveX, MoveY);
				Axis.Normalize();
				ControlledPawn->AddMovementInput(ScreenUpDir, Axis.Y);
				ControlledPawn->AddMovementInput(ScreenRightDir, Axis.X);
			}
		}
	}
	bMoveInputReceivedThisFrame = false;

	UpdateCharacterAimRotation(DeltaTime);
}

FProtoAimResult AProtoPlayerController::QueryCurrentAim(EProtoTargetingPlane TargetingPlane) const
{
	if (const AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
	{
		if (const UProtoAimTargetingComponent* AimComp = ProtoChar->GetAimTargetingComponent())
		{
			return AimComp->ResolveCursorAim(this, TargetingPlane);
		}
	}
	return FProtoAimResult();
}

FVector AProtoPlayerController::GetAuthoritativeAimForward() const
{
	if (!ServerAuthoritativeAimDir.IsNearlyZero())
	{
		return ServerAuthoritativeAimDir.GetSafeNormal2D();
	}
	if (const APawn* ControlledPawn = GetPawn())
	{
		return ControlledPawn->GetActorForwardVector().GetSafeNormal2D();
	}
	return FVector::ForwardVector;
}

void AProtoPlayerController::ServerUpdateAimYaw_Implementation(float AimYawDeg)
{
	const float NormalizedYaw = FRotator::NormalizeAxis(AimYawDeg);
	const FRotator NewRot(0.0, NormalizedYaw, 0.0);
	ServerAuthoritativeAimDir = NewRot.Vector().GetSafeNormal2D();

	if (AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
	{
		if (const UProtoCharacterMovementComponent* MoveComp = ProtoChar->GetProtoMovementComponent())
		{
			if (MoveComp->IsDodgeRolling())
			{
				return;
			}
		}
		ProtoChar->SetActorRotation(NewRot);
	}
}

void AProtoPlayerController::ServerSetCombatAimDirection_Implementation(FVector_NetQuantizeNormal AimDir)
{
	const FVector FlatDir = FVector(AimDir.X, AimDir.Y, 0.0).GetSafeNormal();
	if (FlatDir.IsNearlyZero())
	{
		return;
	}
	ServerAuthoritativeAimDir = FlatDir;

	if (AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
	{
		ProtoChar->SetActorRotation(FRotator(0.0, FlatDir.Rotation().Yaw, 0.0));
	}
}

void AProtoPlayerController::ServerFireSecondaryProjectile_Implementation(FVector_NetQuantizeNormal AimDir)
{
	if (IsCutsceneInputLocked())
	{
		return;
	}
	const FVector FlatDir = FVector(AimDir.X, AimDir.Y, 0.0).GetSafeNormal();
	if (!FlatDir.IsNearlyZero())
	{
		ServerAuthoritativeAimDir = FlatDir;
	}
	if (AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
	{
		ProtoChar->FireSecondaryBeamBolt(GetAuthoritativeAimForward());
	}
}

void AProtoPlayerController::ClientStartBossEncounterCutscene_Implementation(
	ULevelSequence* SequenceAsset,
	const FProtoCutscenePlaybackConfig& Config)
{
	if (!IsLocalController())
	{
		return;
	}
	bDodgeSprintHeld = false;
	bSprintActivatedDuringHold = false;
	if (UWorld* World = GetWorld())
	{
		if (UProtoCutsceneSubsystem* CutsceneSub = World->GetSubsystem<UProtoCutsceneSubsystem>())
		{
			CutsceneSub->StartLocalSequencePlayback(SequenceAsset, Config);
		}
	}
}

void AProtoPlayerController::ClientStopBossEncounterCutscene_Implementation(bool bWasSkipped)
{
	if (!IsLocalController())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (UProtoCutsceneSubsystem* CutsceneSub = World->GetSubsystem<UProtoCutsceneSubsystem>())
		{
			CutsceneSub->StopLocalSequencePlayback(bWasSkipped);
		}
	}
}

void AProtoPlayerController::ServerRequestSkipBossCutscene_Implementation()
{
	if (UWorld* World = GetWorld())
	{
		if (UProtoCutsceneSubsystem* CutsceneSub = World->GetSubsystem<UProtoCutsceneSubsystem>())
		{
			CutsceneSub->ServerForceSkipCutscene();
		}
	}
}

void AProtoPlayerController::ServerInteractNearestClue_Implementation()
{
	UWorld* World = GetWorld();
	APawn* ControlledPawn = GetPawn();
	if (!World || !ControlledPawn)
	{
		return;
	}

	AProtoClueInteractable* BestClue = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	const FVector MyLoc = ControlledPawn->GetActorLocation();

	for (TActorIterator<AProtoClueInteractable> It(World); It; ++It)
	{
		AProtoClueInteractable* Clue = *It;
		if (!IsValid(Clue))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(MyLoc, Clue->GetActorLocation());
		if (DistSq <= FMath::Square(Clue->InteractionRadiusCm) && DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestClue = Clue;
		}
	}

	if (BestClue)
	{
		BestClue->Interact(ControlledPawn);
	}
}

void AProtoPlayerController::ServerSubmitMorgueDeduction_Implementation(int32 ChoiceIndex)
{
	UWorld* World = GetWorld();
	AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (!GS || !GS->IsMorgueMissionActive())
	{
		return;
	}
	if (GS->GetMorgueMissionPhase() != EProtoMorgueMissionPhase::DeductionConfrontation)
	{
		return;
	}

	const int32 Step = GS->GetDeductionStep();
	if (Step == 0)
	{
		// Deduction 1: 4-Species Witness Contradiction
		if (ChoiceIndex == 2)
		{
			GS->SetDeductionProgress(
				1,
				TEXT("[VAUBAN] Correct! All 4 species spoke the truth: Celeste's Emergency Translator broadcast simultaneously. Now expose the -84kg culprit!"),
				false);
		}
		else if (ChoiceIndex == 1)
		{
			GS->SetDeductionProgress(
				0,
				TEXT("[VAUBAN] Wrong: Blaming Belari worker Tar-Sem is tabloid prejudice. Belari vocal cords cannot emit Orpin hull vibrations or Machine-Monk wave codes."),
				true);
		}
		else
		{
			GS->SetDeductionProgress(
				0,
				TEXT("[VAUBAN] Wrong: Four species storming a tiny shuttle would not leave an exact -84 kg mass delta. Re-examine EV-04 Translator Log."),
				true);
		}
		return;
	}

	if (Step == 1)
	{
		// Deduction 2: Sealed Shuttle (-84 kg) & Final Accusation
		if (ChoiceIndex == 1)
		{
			GS->SetDeductionProgress(
				2,
				TEXT("[KYLE REN] ...You found the 84kg log and the 45cm hatch? Then this Heavy Exoskeleton will clear my escape route!"),
				false);
			GS->SetMorgueMissionPhase(EProtoMorgueMissionPhase::BossConfrontation);

			// Immediately trigger the integrated 3D Boss Encounter Cutscene & Combat!
			for (TActorIterator<AProtoBossCharacter> It(World); It; ++It)
			{
				if (IsValid(*It) && !(*It)->IsDead())
				{
					(*It)->TriggerMorgueBossConfrontation();
					break;
				}
			}
		}
		else if (ChoiceIndex == 2)
		{
			GS->SetDeductionProgress(
				1,
				TEXT("[BAD BRANCH: PREJUDICE TRAP] Belari joints cannot wear human work exoskeletons (EV-02)! Re-check EV-01/EV-03/EV-05 and accuse the true culprit."),
				true);
		}
		else
		{
			GS->SetDeductionProgress(
				1,
				TEXT("[BAD BRANCH: ESCAPED -84KG] Motive alone will not hold Kyle Ren! Confront him with the -84kg mass log, 45cm hatch fibers, and star chart memo."),
				true);
		}
	}
}

void AProtoPlayerController::ServerAddStoryFlag_Implementation(FName FlagName)
{
	if (UWorld* World = GetWorld())
	{
		if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
		{
			GS->AddStoryFlag(FlagName);
		}
	}
}

void AProtoPlayerController::ServerStartMorgueBossFromDialogue_Implementation()
{
	UWorld* World = GetWorld();
	AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (!GS || !GS->IsMorgueMissionActive())
	{
		return;
	}
	if (GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::BossConfrontation
		|| GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::MissionCleared)
	{
		return;
	}

	GS->SetDeductionProgress(
		2,
		TEXT("[KYLE REN] Minus 84 kg and the 45cm hatch... Fine! Let this Heavy Exoskeleton settle it!"),
		false);
	GS->SetMorgueMissionPhase(EProtoMorgueMissionPhase::BossConfrontation);

	for (TActorIterator<AProtoBossCharacter> It(World); It; ++It)
	{
		if (IsValid(*It) && !(*It)->IsDead())
		{
			(*It)->TriggerMorgueBossConfrontation();
			break;
		}
	}
}

bool AProtoPlayerController::StartDialogueWithNpc(AProtoStoryNPC* TargetNpc)
{
	if (!IsValid(TargetNpc) || IsCutsceneInputLocked())
	{
		return false;
	}

	UWorld* World = GetWorld();
	const AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	const FName EntryNodeId = TargetNpc->ResolveEntryNodeId(GS);
	if (EntryNodeId.IsNone())
	{
		return false;
	}

	bCaseNotebookOpen = false;
	if (bClueInspectionActive)
	{
		EndClueInspection();
	}
	bDialogueActive = true;
	DialogueBeatCounter = 0;
	ActiveDialogueNpc = TargetNpc;
	DialogueLockedFeedback.Reset();

	// Turn player and NPC to face each other like a classic RPG conversation
	if (APawn* ControlledPawn = GetPawn())
	{
		const FVector ToNpc = (TargetNpc->GetActorLocation() - ControlledPawn->GetActorLocation()).GetSafeNormal2D();
		if (!ToNpc.IsNearlyZero())
		{
			ControlledPawn->SetActorRotation(FRotator(0.0, ToNpc.Rotation().Yaw, 0.0));
			TargetNpc->SetActorRotation(FRotator(0.0, (-ToNpc).Rotation().Yaw, 0.0));
		}
	}

	EnterDialogueNode(EntryNodeId);
	return bDialogueActive;
}

void AProtoPlayerController::EnterDialogueNode(FName NodeId)
{
	AProtoStoryNPC* Npc = ActiveDialogueNpc.Get();
	if (!IsValid(Npc) || NodeId.IsNone())
	{
		EndDialogue();
		return;
	}

	FProtoDialogueNode NextNode;
	if (!Npc->FindDialogueNode(NodeId, NextNode))
	{
		EndDialogue();
		return;
	}

	CurrentDialogueNode = NextNode;
	++DialogueBeatCounter;
	DialogueNodeStartTimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	bDialogueTypewriterForcedComplete = false;
	DialogueLockedFeedback.Reset();
	Npc->SetDialogueActingState(true, CurrentDialogueNode.SpeakerMood, true);

	if (!CurrentDialogueNode.GrantStoryFlagOnEnter.IsNone())
	{
		if (HasAuthority())
		{
			ServerAddStoryFlag_Implementation(CurrentDialogueNode.GrantStoryFlagOnEnter);
		}
		else
		{
			ServerAddStoryFlag(CurrentDialogueNode.GrantStoryFlagOnEnter);
		}
	}

	if (!CurrentDialogueNode.TriggerBannerTitle.IsEmpty() && HasAuthority())
	{
		if (UWorld* World = GetWorld())
		{
			if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
			{
				GS->TriggerStoryChapterBanner(CurrentDialogueNode.TriggerBannerTitle, CurrentDialogueNode.TriggerBannerSubtitle);
			}
		}
	}

	UpdateDialogueCameraForCurrentNode();
}

void AProtoPlayerController::UpdateDialogueCameraForCurrentNode()
{
	AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn());
	UProtoCameraRigComponent* CamRig = ProtoChar ? ProtoChar->GetCameraRigComponent() : nullptr;
	AProtoStoryNPC* Npc = ActiveDialogueNpc.Get();
	if (!CamRig || !IsValid(Npc))
	{
		return;
	}

	// Asymmetric Over-the-Shoulder (OTS) RPG framing looking past player toward speaker!
	const FVector ToNpc = (Npc->GetActorLocation() - ProtoChar->GetActorLocation()).GetSafeNormal2D();
	float DesiredYaw = ProtoADR::CameraYawDeg;
	if (!ToNpc.IsNearlyZero())
	{
		const float OtsSideSign = ((DialogueBeatCounter % 2) == 1) ? -1.0f : 1.0f;
		DesiredYaw = FRotator::NormalizeAxis(ToNpc.Rotation().Yaw + OtsSideSign * 26.0f);
	}

	// Bias focus 65% toward the speaking NPC so their gestures & silhouette command the frame
	const FVector WeightedFocus = FMath::Lerp(ProtoChar->GetActorLocation(), Npc->GetActorLocation(), 0.65);
	CamRig->SetDialogueCameraFocus(
		true,
		WeightedFocus,
		CurrentDialogueNode.CameraZoomArmCm * 0.78f,
		FMath::Clamp(CurrentDialogueNode.CameraPitchDeg + 5.0f, -28.0f, -14.0f),
		DesiredYaw,
		2.6f);
}

void AProtoPlayerController::StartClueInspection(AProtoClueInteractable* TargetClue)
{
	if (!IsValid(TargetClue) || IsCutsceneInputLocked())
	{
		return;
	}

	bCaseNotebookOpen = false;
	bClueInspectionActive = true;
	ActiveInspectedClue = TargetClue;
	ClueInspectionStartTimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	TargetClue->TriggerScanPulseVisual();

	if (AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
	{
		const FVector ToClue = (TargetClue->GetActorLocation() - ProtoChar->GetActorLocation()).GetSafeNormal2D();
		if (!ToClue.IsNearlyZero())
		{
			ProtoChar->SetActorRotation(FRotator(0.0, ToClue.Rotation().Yaw, 0.0));
		}
		if (UProtoCameraRigComponent* CamRig = ProtoChar->GetCameraRigComponent())
		{
			// Tight forensic close-up framing the 3D clue cleanly on left-center (right side shows live forensic diagram!)
			const float ViewYaw = !ToClue.IsNearlyZero() ? FRotator::NormalizeAxis(ToClue.Rotation().Yaw - 32.0f) : ProtoADR::CameraYawDeg;
			CamRig->SetDialogueCameraFocus(
				true,
				TargetClue->GetActorLocation() + FVector(0.0, 0.0, 35.0),
				460.0f,
				-24.0f,
				ViewYaw,
				2.2f);
		}
	}
}

void AProtoPlayerController::EndClueInspection()
{
	if (!bClueInspectionActive)
	{
		return;
	}
	bClueInspectionActive = false;
	ActiveInspectedClue = nullptr;

	if (AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
	{
		if (UProtoCameraRigComponent* CamRig = ProtoChar->GetCameraRigComponent())
		{
			CamRig->SetDialogueCameraFocus(false);
		}
	}
}

float AProtoPlayerController::GetClueInspectionElapsedSec() const
{
	if (!bClueInspectionActive)
	{
		return 0.0f;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : ClueInspectionStartTimeSec;
	return FMath::Max(0.0f, static_cast<float>(Now - ClueInspectionStartTimeSec));
}

void AProtoPlayerController::AdvanceOrCompleteDialogue()
{
	if (!bDialogueActive)
	{
		return;
	}

	if (!IsDialogueTypewriterFinished())
	{
		bDialogueTypewriterForcedComplete = true;
		return;
	}

	// If branching choices are present, wait for [1]..[4] selection
	if (CurrentDialogueNode.Choices.Num() > 0)
	{
		return;
	}

	const bool bLaunchBoss = CurrentDialogueNode.bTriggersBossOnExit;
	const FName NextId = CurrentDialogueNode.AutoNextNodeId;

	if (!NextId.IsNone())
	{
		EnterDialogueNode(NextId);
		return;
	}

	EndDialogue();
	if (bLaunchBoss)
	{
		if (AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
		{
			if (UProtoCameraRigComponent* CamRig = ProtoChar->GetCameraRigComponent())
			{
				CamRig->ForceRestoreADRCameraImmediate();
			}
		}
		if (HasAuthority())
		{
			ServerStartMorgueBossFromDialogue_Implementation();
		}
		else
		{
			ServerStartMorgueBossFromDialogue();
		}
	}
}

bool AProtoPlayerController::SelectDialogueChoice(int32 ChoiceIndexZeroBased)
{
	if (!bDialogueActive || !CurrentDialogueNode.Choices.IsValidIndex(ChoiceIndexZeroBased))
	{
		return false;
	}

	// First complete typewriter if still mid-sentence so player doesn't accidentally mis-click
	if (!IsDialogueTypewriterFinished())
	{
		bDialogueTypewriterForcedComplete = true;
	}

	const FProtoDialogueChoice& Choice = CurrentDialogueNode.Choices[ChoiceIndexZeroBased];
	FString LockReason;
	if (!IsDialogueChoiceUnlocked(Choice, LockReason))
	{
		DialogueLockedFeedback = LockReason;
		DialogueLockedFeedbackExpireSec = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + 3.2;
		return false;
	}

	if (!Choice.GrantStoryFlag.IsNone())
	{
		if (HasAuthority())
		{
			ServerAddStoryFlag_Implementation(Choice.GrantStoryFlag);
		}
		else
		{
			ServerAddStoryFlag(Choice.GrantStoryFlag);
		}
	}

	const bool bLaunchBoss = Choice.bTriggersBossConfrontation || CurrentDialogueNode.bTriggersBossOnExit;
	const FName NextId = Choice.NextNodeId;

	if (!NextId.IsNone())
	{
		EnterDialogueNode(NextId);
		return true;
	}

	EndDialogue();
	if (bLaunchBoss)
	{
		if (AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
		{
			if (UProtoCameraRigComponent* CamRig = ProtoChar->GetCameraRigComponent())
			{
				CamRig->ForceRestoreADRCameraImmediate();
			}
		}
		if (HasAuthority())
		{
			ServerStartMorgueBossFromDialogue_Implementation();
		}
		else
		{
			ServerStartMorgueBossFromDialogue();
		}
	}
	return true;
}

void AProtoPlayerController::EndDialogue()
{
	if (AProtoStoryNPC* Npc = ActiveDialogueNpc.Get())
	{
		Npc->SetDialogueActingState(false, TEXT(""), false);
	}
	bDialogueActive = false;
	ActiveDialogueNpc = nullptr;
	CurrentDialogueNode = FProtoDialogueNode();
	bDialogueTypewriterForcedComplete = false;
	DialogueLockedFeedback.Reset();
	HoveredDialogueChoiceIndex = INDEX_NONE;

	if (AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn()))
	{
		if (UProtoCameraRigComponent* CamRig = ProtoChar->GetCameraRigComponent())
		{
			CamRig->SetDialogueCameraFocus(false);
		}
	}
}

FString AProtoPlayerController::GetTypewriterRevealedLine() const
{
	if (!bDialogueActive)
	{
		return FString();
	}
	if (bDialogueTypewriterForcedComplete)
	{
		return CurrentDialogueNode.LineText;
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : DialogueNodeStartTimeSec;
	const float Elapsed = FMath::Max(0.0f, static_cast<float>(Now - DialogueNodeStartTimeSec));
	constexpr float CharsPerSec = 58.0f;
	const int32 NumChars = FMath::Clamp(FMath::FloorToInt(Elapsed * CharsPerSec), 1, CurrentDialogueNode.LineText.Len());
	return CurrentDialogueNode.LineText.Left(NumChars);
}

bool AProtoPlayerController::IsDialogueTypewriterFinished() const
{
	if (!bDialogueActive || bDialogueTypewriterForcedComplete)
	{
		return true;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : DialogueNodeStartTimeSec;
	const float Elapsed = FMath::Max(0.0f, static_cast<float>(Now - DialogueNodeStartTimeSec));
	constexpr float CharsPerSec = 58.0f;
	return (Elapsed * CharsPerSec) >= static_cast<float>(CurrentDialogueNode.LineText.Len());
}

bool AProtoPlayerController::IsDialogueChoiceUnlocked(const FProtoDialogueChoice& Choice, FString& OutLockReason) const
{
	const UWorld* World = GetWorld();
	const AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (Choice.RequiredClueIndex >= 0)
	{
		if (!GS || !GS->IsClueCollected(Choice.RequiredClueIndex))
		{
			OutLockReason = FString::Printf(TEXT("잠금 — 클램프-07에서 3D 단서 EV-0%d를 먼저 확보하세요"), Choice.RequiredClueIndex + 1);
			return false;
		}
	}
	if (!Choice.RequiredStoryFlag.IsNone())
	{
		if (!GS || !GS->HasStoryFlag(Choice.RequiredStoryFlag))
		{
			OutLockReason = TEXT("잠금 — 관련 목격자 증언을 먼저 확보하세요");
			return false;
		}
	}
	return true;
}

FString AProtoPlayerController::GetActiveLockedChoiceFeedback() const
{
	if (DialogueLockedFeedback.IsEmpty())
	{
		return FString();
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return (Now <= DialogueLockedFeedbackExpireSec) ? DialogueLockedFeedback : FString();
}

void AProtoPlayerController::SetCaseNotebookOpen(bool bOpen)
{
	bCaseNotebookOpen = bOpen;
}

void AProtoPlayerController::HandleInteractCluePressed()
{
	if (IsCutsceneInputLocked())
	{
		return;
	}
	if (bClueInspectionActive)
	{
		EndClueInspection();
		return;
	}
	if (bDialogueActive)
	{
		AdvanceOrCompleteDialogue();
		return;
	}

	UWorld* World = GetWorld();
	APawn* ControlledPawn = GetPawn();
	if (World && ControlledPawn)
	{
		const FVector MyLoc = ControlledPawn->GetActorLocation();

		// Find nearest Story NPC within interaction radius
		AProtoStoryNPC* BestNpc = nullptr;
		float BestNpcDistSq = TNumericLimits<float>::Max();
		for (TActorIterator<AProtoStoryNPC> It(World); It; ++It)
		{
			AProtoStoryNPC* Npc = *It;
			if (!IsValid(Npc))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared2D(MyLoc, Npc->GetActorLocation());
			if (DistSq <= FMath::Square(Npc->InteractionRadiusCm) && DistSq < BestNpcDistSq)
			{
				BestNpcDistSq = DistSq;
				BestNpc = Npc;
			}
		}

		// Find nearest uncollected/collectible Clue within interaction radius
		AProtoClueInteractable* BestClue = nullptr;
		float BestClueDistSq = TNumericLimits<float>::Max();
		for (TActorIterator<AProtoClueInteractable> It(World); It; ++It)
		{
			AProtoClueInteractable* Clue = *It;
			if (!IsValid(Clue))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared2D(MyLoc, Clue->GetActorLocation());
			if (DistSq <= FMath::Square(Clue->InteractionRadiusCm) && DistSq < BestClueDistSq)
			{
				BestClueDistSq = DistSq;
				BestClue = Clue;
			}
		}

		// Prefer uncollected Clues over already-collected Clues, and prefer nearby NPCs over already-collected Clues!
		const bool bBestClueAlreadyCollected = (BestClue != nullptr) && BestClue->IsCollected();
		if (BestNpc && (!BestClue || bBestClueAlreadyCollected || BestNpcDistSq <= BestClueDistSq))
		{
			StartDialogueWithNpc(BestNpc);
			return;
		}
		if (BestClue)
		{
			ServerInteractNearestClue();
			StartClueInspection(BestClue);
			return;
		}

		// Fallback: once 5/5 clues are secured and standing in open floor, E opens Case Notebook smoothly
		if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
		{
			if (GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::DeductionConfrontation && !bCaseNotebookOpen)
			{
				HandleToggleCaseNotebookPressed();
				return;
			}
		}
	}

	ServerInteractNearestClue();
}

void AProtoPlayerController::HandleToggleCaseNotebookPressed()
{
	if (IsCutsceneInputLocked() || bDialogueActive || bClueInspectionActive)
	{
		return;
	}
	bCaseNotebookOpen = !bCaseNotebookOpen;
	OnToggleCaseNotebookDelegate.Broadcast();
}

void AProtoPlayerController::HandleDeductionChoice1()
{
	if (IsCutsceneInputLocked())
	{
		return;
	}
	if (bDialogueActive)
	{
		SelectDialogueChoice(0);
		return;
	}
	if (bCaseNotebookOpen)
	{
		ServerSubmitMorgueDeduction(1);
		if (const UWorld* World = GetWorld())
		{
			if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
			{
				if (GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::BossConfrontation)
				{
					bCaseNotebookOpen = false;
				}
			}
		}
	}
}

void AProtoPlayerController::HandleDeductionChoice2()
{
	if (IsCutsceneInputLocked())
	{
		return;
	}
	if (bDialogueActive)
	{
		SelectDialogueChoice(1);
		return;
	}
	if (bCaseNotebookOpen)
	{
		ServerSubmitMorgueDeduction(2);
	}
}

void AProtoPlayerController::HandleDeductionChoice3()
{
	if (IsCutsceneInputLocked())
	{
		return;
	}
	if (bDialogueActive)
	{
		SelectDialogueChoice(2);
		return;
	}
	if (bCaseNotebookOpen)
	{
		ServerSubmitMorgueDeduction(3);
	}
}

void AProtoPlayerController::HandleDialogueChoice4()
{
	if (bDialogueActive && !IsCutsceneInputLocked())
	{
		SelectDialogueChoice(3);
	}
}

bool AProtoPlayerController::IsCutsceneInputLocked() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	if (const UProtoCutsceneSubsystem* CutsceneSub = World->GetSubsystem<UProtoCutsceneSubsystem>())
	{
		if (CutsceneSub->IsCutsceneActive())
		{
			return true;
		}
	}
	if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
	{
		return GS->IsBossIntroCutsceneActive();
	}
	return false;
}

void AProtoPlayerController::HandleMoveInput(const FInputActionValue& Value)
{
	if (IsCutsceneInputLocked() || bDialogueActive || bClueInspectionActive)
	{
		return;
	}
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	const FVector2D MoveAxis = Value.Get<FVector2D>();
	if (MoveAxis.IsNearlyZero())
	{
		return;
	}
	bMoveInputReceivedThisFrame = true;

	const FRotator CameraYawRot(0.0, ProtoADR::CameraYawDeg, 0.0);
	const FVector ScreenUpDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::X);
	const FVector ScreenRightDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::Y);

	ControlledPawn->AddMovementInput(ScreenUpDir, MoveAxis.Y);
	ControlledPawn->AddMovementInput(ScreenRightDir, MoveAxis.X);
}

void AProtoPlayerController::HandleDodgeSprintStarted()
{
	if (IsCutsceneInputLocked())
	{
		HandleSkipCutscenePressed();
		return;
	}
	if (bClueInspectionActive)
	{
		EndClueInspection();
		return;
	}
	if (bDialogueActive)
	{
		AdvanceOrCompleteDialogue();
		return;
	}
	bDodgeSprintHeld = true;
	bSprintActivatedDuringHold = false;
	if (const UWorld* World = GetWorld())
	{
		DodgeSprintPressTimeSec = World->GetTimeSeconds();
	}
}

void AProtoPlayerController::HandleDodgeSprintReleased()
{
	if (IsCutsceneInputLocked())
	{
		bDodgeSprintHeld = false;
		bSprintActivatedDuringHold = false;
		if (bDialogueActive)
		{
			EndDialogue();
		}
		if (bClueInspectionActive)
		{
			EndClueInspection();
		}
		return;
	}

	if (bDialogueActive)
	{
		bDodgeSprintHeld = false;
		bSprintActivatedDuringHold = false;
		if (AProtoStoryNPC* Npc = ActiveDialogueNpc.Get())
		{
			Npc->SetDialogueActingState(true, CurrentDialogueNode.SpeakerMood, !IsDialogueTypewriterFinished());
		}
		return;
	}

	if (bClueInspectionActive)
	{
		bDodgeSprintHeld = false;
		bSprintActivatedDuringHold = false;
		return;
	}
	const bool bWasSprinting = bSprintActivatedDuringHold;
	bDodgeSprintHeld = false;
	bSprintActivatedDuringHold = false;

	AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn());
	UProtoAbilitySystemComponent* ASC = ProtoChar ? Cast<UProtoAbilitySystemComponent>(ProtoChar->GetAbilitySystemComponent()) : nullptr;
	if (!ASC)
	{
		return;
	}

	if (bWasSprinting)
	{
		FGameplayTagContainer SprintTags;
		SprintTags.AddTag(ProtoGameplayTags::Ability_Movement_Sprint);
		ASC->CancelAbilities(&SprintTags);
	}
	else
	{
		ASC->TryActivateOrBufferAbilityByTag(ProtoGameplayTags::Ability_Movement_DodgeRoll, EProtoCancelPriority::DodgeRoll);
	}
}

void AProtoPlayerController::HandlePrimaryAttackStarted()
{
	if (IsCutsceneInputLocked())
	{
		return;
	}
	if (bClueInspectionActive)
	{
		EndClueInspection();
		return;
	}
	if (bDialogueActive)
	{
		// Mouse click on a hovered RPG choice selects it directly; otherwise advances dialogue/typewriter!
		if (HoveredDialogueChoiceIndex != INDEX_NONE && CurrentDialogueNode.Choices.IsValidIndex(HoveredDialogueChoiceIndex))
		{
			SelectDialogueChoice(HoveredDialogueChoiceIndex);
			return;
		}
		AdvanceOrCompleteDialogue();
		return;
	}
	if (bCaseNotebookOpen)
	{
		// Mouse click on a hovered Case Notebook deduction choice submits it directly!
		if (HoveredNotebookChoiceIndex >= 1 && HoveredNotebookChoiceIndex <= 3)
		{
			ServerSubmitMorgueDeduction(HoveredNotebookChoiceIndex);
			if (const UWorld* World = GetWorld())
			{
				if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
				{
					if (GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::BossConfrontation)
					{
						bCaseNotebookOpen = false;
					}
				}
			}
		}
		return;
	}
	AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn());
	if (!ProtoChar)
	{
		return;
	}

	// Send reliable exact cursor aim direction to Server before firing hitbox sweep
	const FProtoAimResult Aim = QueryCurrentAim(EProtoTargetingPlane::CursorPlane);
	if (Aim.bValid)
	{
		FVector FlatDir = Aim.AimWorldPoint - ProtoChar->GetActorLocation();
		FlatDir.Z = 0.0;
		if (FlatDir.Normalize())
		{
			ServerAuthoritativeAimDir = FlatDir;
			ProtoChar->SetActorRotation(FRotator(0.0, FlatDir.Rotation().Yaw, 0.0));
			if (!HasAuthority())
			{
				ServerSetCombatAimDirection(FlatDir);
			}
		}
	}

	if (UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(ProtoChar->GetAbilitySystemComponent()))
	{
		ASC->TryActivateOrBufferAbilityByTag(ProtoGameplayTags::Ability_Combat_Primary, EProtoCancelPriority::Combo);
	}
}

void AProtoPlayerController::HandleSecondaryAttackStarted()
{
	if (IsCutsceneInputLocked() || bDialogueActive || bClueInspectionActive)
	{
		return;
	}
	AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn());
	if (!ProtoChar || ProtoChar->IsDead())
	{
		return;
	}

	FVector FireDir = GetAuthoritativeAimForward();
	const FProtoAimResult Aim = QueryCurrentAim(EProtoTargetingPlane::CursorPlane);
	if (Aim.bValid)
	{
		FVector FlatDir = Aim.AimWorldPoint - ProtoChar->GetActorLocation();
		FlatDir.Z = 0.0;
		if (FlatDir.Normalize())
		{
			FireDir = FlatDir;
			ServerAuthoritativeAimDir = FlatDir;
		}
	}

	if (HasAuthority())
	{
		ProtoChar->FireSecondaryBeamBolt(FireDir);
	}
	else
	{
		ServerFireSecondaryProjectile(FireDir);
	}
}

void AProtoPlayerController::HandleSkipCutscenePressed()
{
	if (bClueInspectionActive)
	{
		EndClueInspection();
		return;
	}
	if (bDialogueActive)
	{
		EndDialogue();
		return;
	}
	if (!IsCutsceneInputLocked())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (UProtoCutsceneSubsystem* CutsceneSub = World->GetSubsystem<UProtoCutsceneSubsystem>())
		{
			CutsceneSub->RequestSkipCutscene(false);
		}
	}
}

void AProtoPlayerController::HandleToggleTelemetry()
{
	OnToggleTelemetryDelegate.Broadcast();
}

void AProtoPlayerController::UpdateCharacterAimRotation(float DeltaTime)
{
	AProtoPlayerCharacter* ProtoChar = Cast<AProtoPlayerCharacter>(GetPawn());
	if (!ProtoChar)
	{
		return;
	}

	if (const UProtoCharacterMovementComponent* MoveComp = ProtoChar->GetProtoMovementComponent())
	{
		if (MoveComp->IsDodgeRolling())
		{
			return;
		}
	}

	const FProtoAimResult Aim = QueryCurrentAim(EProtoTargetingPlane::CursorPlane);
	if (!Aim.bValid)
	{
		return;
	}

	FVector FlatDir = Aim.AimWorldPoint - ProtoChar->GetActorLocation();
	FlatDir.Z = 0.0;
	if (!FlatDir.IsNearlyZero())
	{
		const FRotator TargetRot = FlatDir.Rotation();
		const FRotator Smoothed = FMath::RInterpTo(ProtoChar->GetActorRotation(), TargetRot, DeltaTime, 18.0f);
		const float NewYaw = FRotator::NormalizeAxis(Smoothed.Yaw);
		ProtoChar->SetActorRotation(FRotator(0.0, NewYaw, 0.0));
		ServerAuthoritativeAimDir = FRotator(0.0, NewYaw, 0.0).Vector().GetSafeNormal2D();

		// Replicate client aim yaw to Listen Server (throttled to <= 20 Hz and >= 1.5 deg change)
		if (!HasAuthority())
		{
			const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			const float YawDelta = FMath::Abs(FRotator::NormalizeAxis(NewYaw - LastSentAimYawDeg));
			if ((Now - LastAimRpcSentTimeSec) >= 0.05 && YawDelta >= 1.5f)
			{
				LastSentAimYawDeg = NewYaw;
				LastAimRpcSentTimeSec = Now;
				ServerUpdateAimYaw(NewYaw);
			}
		}
	}
}

void AProtoPlayerController::ProtoHostListenServer(const FString& MapPath)
{
	const FString TravelURL = FString::Printf(TEXT("%s?listen"), *MapPath);
	ClientTravel(TravelURL, TRAVEL_Absolute);
}

void AProtoPlayerController::ProtoJoinServer(const FString& ServerAddress)
{
	ClientTravel(ServerAddress, TRAVEL_Absolute);
}

// Copyright Proto_00. All Rights Reserved.

#include "Character/ProtoPlayerController.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "InputActionValue.h"
#include "Movement/ProtoCharacterMovementComponent.h"
#include "ProtoGameplayTags.h"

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

		if (ToggleTelemetryAction)
		{
			EIC->BindAction(ToggleTelemetryAction, ETriggerEvent::Started, this, &AProtoPlayerController::HandleToggleTelemetry);
		}
	}

	// Direct F1 fallback so P1-09 telemetry always works even before InputAsset assembly
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &AProtoPlayerController::HandleToggleTelemetry);
	}
}

void AProtoPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (!IsLocalController())
	{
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

void AProtoPlayerController::HandleMoveInput(const FInputActionValue& Value)
{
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

	// Align WASD to fixed isometric camera Yaw = 45.0 deg
	const FRotator CameraYawRot(0.0, ProtoADR::CameraYawDeg, 0.0);
	const FVector ScreenUpDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::X);
	const FVector ScreenRightDir = FRotationMatrix(CameraYawRot).GetUnitAxis(EAxis::Y);

	ControlledPawn->AddMovementInput(ScreenUpDir, MoveAxis.Y);
	ControlledPawn->AddMovementInput(ScreenRightDir, MoveAxis.X);
}

void AProtoPlayerController::HandleDodgeSprintStarted()
{
	bDodgeSprintHeld = true;
	bSprintActivatedDuringHold = false;
	if (const UWorld* World = GetWorld())
	{
		DodgeSprintPressTimeSec = World->GetTimeSeconds();
	}
}

void AProtoPlayerController::HandleDodgeSprintReleased()
{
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
		// Released before 0.30s -> tap activates Asymmetric Dodge Roll (with 0.20s buffer)
		ASC->TryActivateOrBufferAbilityByTag(ProtoGameplayTags::Ability_Movement_DodgeRoll, EProtoCancelPriority::DodgeRoll);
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
		ProtoChar->SetActorRotation(FRotator(0.0, Smoothed.Yaw, 0.0));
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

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
		ASC->TryActivateOrBufferAbilityByTag(ProtoGameplayTags::Ability_Movement_DodgeRoll, EProtoCancelPriority::DodgeRoll);
	}
}

void AProtoPlayerController::HandlePrimaryAttackStarted()
{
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

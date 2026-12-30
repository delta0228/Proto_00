// Copyright Proto_00. All Rights Reserved.

#include "Character/ProtoPlayerCharacter.h"
#include "AbilitySystemComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/ProtoCameraRigComponent.h"
#include "Character/ProtoPlayerState.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "GAS/Abilities/GA_ProtoDodgeRoll.h"
#include "GAS/Abilities/GA_ProtoPrimaryAttack.h"
#include "GAS/Abilities/GA_ProtoSprint.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "GAS/ProtoAttributeSet.h"
#include "Movement/ProtoCharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "ProtoCoreTypes.h"
#include "ProtoGameplayTags.h"
#include "Targeting/ProtoAimTargetingComponent.h"
#include "TimerManager.h"

AProtoPlayerCharacter::AProtoPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UProtoCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	bReplicates = true;
	SetReplicateMovement(true);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// ADR Lock: 180 cm total height (half-height 90 cm), 38 cm radius
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->InitCapsuleSize(ProtoADR::PlayerCapsuleRadiusCm, ProtoADR::PlayerCapsuleHalfHeightCm);
		Capsule->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		Capsule->SetCollisionResponseToChannel(PROTO_ECC_SmallEnemy, ECR_Block);
	}

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	CameraRigComponent = CreateDefaultSubobject<UProtoCameraRigComponent>(TEXT("CameraRigComponent"));
	CameraRigComponent->InitializeRig(CameraBoom, FollowCamera);

	AimTargetingComponent = CreateDefaultSubobject<UProtoAimTargetingComponent>(TEXT("AimTargetingComponent"));

	PoiseComponent = CreateDefaultSubobject<UProtoPoiseComponent>(TEXT("PoiseComponent"));
	PoiseComponent->EntityTier = EProtoPoiseEntityTier::Player;

	DefaultPhase1Abilities.Add(UGA_ProtoDodgeRoll::StaticClass());
	DefaultPhase1Abilities.Add(UGA_ProtoSprint::StaticClass());
	DefaultPhase1Abilities.Add(UGA_ProtoPrimaryAttack::StaticClass());
}

void AProtoPlayerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AProtoPlayerCharacter, bIsDead);
}

UAbilitySystemComponent* AProtoPlayerCharacter::GetAbilitySystemComponent() const
{
	if (const AProtoPlayerState* PS = GetPlayerState<AProtoPlayerState>())
	{
		return PS->GetAbilitySystemComponent();
	}
	return nullptr;
}

UProtoCharacterMovementComponent* AProtoPlayerCharacter::GetProtoMovementComponent() const
{
	return Cast<UProtoCharacterMovementComponent>(GetCharacterMovement());
}

void AProtoPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitialSpawnLocation = GetActorLocation();
	InitializeAbilityActorInfo();
	GrantDefaultPhase1Abilities();
}

void AProtoPlayerCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitializeAbilityActorInfo();
}

void AProtoPlayerCharacter::InitializeAbilityActorInfo()
{
	AProtoPlayerState* PS = GetPlayerState<AProtoPlayerState>();
	if (!PS)
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent())
	{
		ASC->InitAbilityActorInfo(PS, this);
	}

	if (HasAuthority())
	{
		PS->RefreshSpiritFromEquipment();
	}
}

void AProtoPlayerCharacter::GrantDefaultPhase1Abilities()
{
	if (!HasAuthority() || bDefaultAbilitiesGranted)
	{
		return;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : DefaultPhase1Abilities)
	{
		if (AbilityClass)
		{
			ASC->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
		}
	}

	bDefaultAbilitiesGranted = true;
}

void AProtoPlayerCharacter::NotifyServerDamageTaken(EProtoDamageCategory DamageCategory)
{
	if (!HasAuthority())
	{
		return;
	}

	UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!ASC)
	{
		return;
	}

	if (ASC->CanEvadeDamageCategory(DamageCategory))
	{
		return;
	}

	if (ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Sprinting))
	{
		for (FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive())
			{
				if (UGA_ProtoSprint* SprintAbility = Cast<UGA_ProtoSprint>(Spec.GetPrimaryInstance()))
				{
					SprintAbility->NotifyHitWhileSprinting();
					break;
				}
			}
		}
	}
}

void AProtoPlayerCharacter::AppendDamageLogLocal(const FProtoDamageLogEntry& Entry)
{
	DamageRecapLog.Add(Entry);
	if (DamageRecapLog.Num() > 32)
	{
		DamageRecapLog.RemoveAt(0, DamageRecapLog.Num() - 32);
	}
}

void AProtoPlayerCharacter::RecordDamageLog(const FProtoDamageLogEntry& Entry)
{
	AppendDamageLogLocal(Entry);
	// Replicate Death Recap entry to remote owning client so client HUD is never empty
	if (HasAuthority() && !IsLocallyControlled())
	{
		ClientRecordDamageLog(Entry);
	}
}

void AProtoPlayerCharacter::ClientRecordDamageLog_Implementation(const FProtoDamageLogEntry& Entry)
{
	FProtoDamageLogEntry ClientEntry = Entry;
	// Stamp with client's local world clock so GetRecentDeathRecap(5.0s) works accurately across clock skew
	if (const UWorld* World = GetWorld())
	{
		ClientEntry.TimestampSec = World->GetTimeSeconds();
	}
	AppendDamageLogLocal(ClientEntry);
}

void AProtoPlayerCharacter::GetRecentDeathRecap(TArray<FProtoDamageLogEntry>& OutEntries, float WindowSec) const
{
	OutEntries.Reset();
	const double NowSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	for (const FProtoDamageLogEntry& Entry : DamageRecapLog)
	{
		if ((NowSec - Entry.TimestampSec) <= static_cast<double>(WindowSec) || NowSec <= 0.0)
		{
			OutEntries.Add(Entry);
		}
	}
}

void AProtoPlayerCharacter::HandleServerDeath()
{
	if (!HasAuthority() || bIsDead)
	{
		return;
	}

	bIsDead = true;
	if (UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_Dead, true);
		ASC->CancelAllAbilities();
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			RespawnTimerHandle,
			this,
			&AProtoPlayerCharacter::OnRespawnTimerExpired,
			FMath::Max(RespawnDelaySec, 0.5f),
			false);
	}
}

void AProtoPlayerCharacter::OnRespawnTimerExpired()
{
	if (!HasAuthority())
	{
		return;
	}

	bIsDead = false;
	SetActorLocation(InitialSpawnLocation, false, nullptr, ETeleportType::TeleportPhysics);
	if (UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_Dead, false);
		if (UProtoAttributeSet* Attrs = const_cast<UProtoAttributeSet*>(ASC->GetSet<UProtoAttributeSet>()))
		{
			Attrs->SetHealth(Attrs->GetMaxHealth());
			Attrs->SetEnergyShield(Attrs->GetMaxEnergyShield());
			Attrs->SetMana(Attrs->GetMaxMana());
		}
	}
}

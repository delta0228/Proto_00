// Copyright Proto_00. All Rights Reserved.

#include "Character/ProtoPlayerCharacter.h"
#include "AbilitySystemComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/ProtoCameraRigComponent.h"
#include "Character/ProtoPlayerState.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GAS/Abilities/GA_ProtoDodgeRoll.h"
#include "GAS/Abilities/GA_ProtoSprint.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "Movement/ProtoCharacterMovementComponent.h"
#include "ProtoCoreTypes.h"
#include "ProtoGameplayTags.h"
#include "Targeting/ProtoAimTargetingComponent.h"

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

	// Fixed Isometric Camera Rig anchored at capsule center (Z = 90 cm)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	CameraRigComponent = CreateDefaultSubobject<UProtoCameraRigComponent>(TEXT("CameraRigComponent"));
	CameraRigComponent->InitializeRig(CameraBoom, FollowCamera);

	AimTargetingComponent = CreateDefaultSubobject<UProtoAimTargetingComponent>(TEXT("AimTargetingComponent"));

	DefaultPhase1Abilities.Add(UGA_ProtoDodgeRoll::StaticClass());
	DefaultPhase1Abilities.Add(UGA_ProtoSprint::StaticClass());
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

	// P1-06: Check [0.000, 0.529] Strike/Projectile evade window
	if (ASC->CanEvadeDamageCategory(DamageCategory))
	{
		return;
	}

	// P1-07: Taking a hit while sprinting triggers immediate 3.0s HeavyStun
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

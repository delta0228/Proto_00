// Copyright Proto_00. All Rights Reserved.

#include "Character/ProtoEnemyCharacter.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Game/ProtoGameStateBase.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "GAS/ProtoAttributeSet.h"
#include "ProtoCoreTypes.h"

AProtoEnemyCharacter::AProtoEnemyCharacter()
{
	bReplicates = true;
	SetReplicateMovement(true);

	// ADR Lock: NetCullDistance = 3500 cm
	SetNetCullDistanceSquared(ProtoADR::EnemyNetCullDistanceSquared);

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->InitCapsuleSize(ProtoADR::PlayerCapsuleRadiusCm, ProtoADR::PlayerCapsuleHalfHeightCm);
		Capsule->SetCollisionObjectType(PROTO_ECC_SmallEnemy);
		Capsule->SetCollisionResponseToChannel(PROTO_ECC_EnemyTarget, ECR_Block);
	}

	AbilitySystemComponent = CreateDefaultSubobject<UProtoAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// ADR Lock (ARCHITECTURE.md Section 2): Enemy ASC MUST use Minimal replication mode
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UProtoAttributeSet>(TEXT("AttributeSet"));

	PoiseComponent = CreateDefaultSubobject<UProtoPoiseComponent>(TEXT("PoiseComponent"));
	PoiseComponent->EntityTier = EProtoPoiseEntityTier::Normal;
}

UAbilitySystemComponent* AProtoEnemyCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AProtoEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionObjectType(bIsSmallEnemy ? PROTO_ECC_SmallEnemy : ECC_Pawn);
		Capsule->SetCollisionResponseToChannel(PROTO_ECC_EnemyTarget, ECR_Block);
	}

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}

	if (HasAuthority())
	{
		if (UWorld* World = GetWorld())
		{
			if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
			{
				GS->RegisterEnemy(this);
			}
		}
	}
}

void AProtoEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UWorld* World = GetWorld())
		{
			if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
			{
				GS->UnregisterEnemy(this);
			}
		}
	}

	Super::EndPlay(EndPlayReason);
}

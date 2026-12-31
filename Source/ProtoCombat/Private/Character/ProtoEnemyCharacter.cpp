// Copyright Proto_00. All Rights Reserved.

#include "Character/ProtoEnemyCharacter.h"
#include "AbilitySystemComponent.h"
#include "Combat/ProtoDamageExecution.h"
#include "Combat/ProtoHitboxLibrary.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Combat/ProtoProjectile.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Game/ProtoGameStateBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "GAS/ProtoAttributeSet.h"
#include "Net/UnrealNetwork.h"
#include "ProtoCoreTypes.h"
#include "ProtoGameplayTags.h"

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

	// Enable UE5 RVO crowd separation so orbiting/chasing drones do not clump into a single pile
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bUseRVOAvoidance = true;
		MoveComp->AvoidanceConsiderationRadius = 210.0f;
		MoveComp->AvoidanceWeight = 0.5f;
		MoveComp->MaxWalkSpeed = 310.0f;
	}

	RangedProjectileClass = AProtoProjectile::StaticClass();
}

void AProtoEnemyCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AProtoEnemyCharacter, bIsDead);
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

bool AProtoEnemyCharacter::IsActionBlockedByCC() const
{
	if (bIsDead)
	{
		return true;
	}
	if (PoiseComponent)
	{
		return PoiseComponent->IsHeavyStunned()
			|| PoiseComponent->IsLightStunned()
			|| PoiseComponent->IsFrozen()
			|| PoiseComponent->IsElectrocuted();
	}
	return false;
}

bool AProtoEnemyCharacter::ExecuteServerBasicAttack(AActor* TargetActor, bool bRangedAttack)
{
	if (!HasAuthority() || !IsValid(TargetActor) || IsActionBlockedByCC())
	{
		return false;
	}

	const FVector ToTarget = (TargetActor->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!ToTarget.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.0, ToTarget.Rotation().Yaw, 0.0));
	}

	if (bRangedAttack)
	{
		UWorld* World = GetWorld();
		if (!World || !RangedProjectileClass)
		{
			return false;
		}
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.Instigator = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		const FVector MuzzleLoc = GetActorLocation() + ToTarget * 75.0f + FVector(0.0, 0.0, 40.0);
		if (AProtoProjectile* Proj = World->SpawnActor<AProtoProjectile>(RangedProjectileClass, MuzzleLoc, ToTarget.Rotation(), SpawnParams))
		{
			Proj->InitializeProjectile(this, BasicAttackDamage, EProtoDamageType::Physical, BasicAttackPoiseDamage);
			return true;
		}
		return false;
	}

	// Melee Strike evaluated with capsule-aware hitbox geometry and applied strictly through GAS UGE_ProtoDamage
	FProtoHitboxSpec MeleeSpec;
	MeleeSpec.Shape = EProtoHitboxShape::Cone;
	MeleeSpec.DamageCategory = EProtoDamageCategory::Strike;
	MeleeSpec.RadiusCm = BasicAttackRangeCm;
	MeleeSpec.HalfAngleDeg = 60.0f;

	float TargetRadius = 38.0f;
	float TargetHalfHeight = 90.0f;
	TargetActor->GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);

	if (!UProtoHitboxLibrary::EvaluateCapsuleInHitbox(
		GetActorLocation(),
		ToTarget.IsNearlyZero() ? GetActorForwardVector() : ToTarget,
		MeleeSpec,
		TargetActor->GetActorLocation(),
		TargetRadius,
		TargetHalfHeight))
	{
		return false;
	}

	const IAbilitySystemInterface* TargetASI = Cast<IAbilitySystemInterface>(TargetActor);
	UAbilitySystemComponent* TargetASC = TargetASI ? TargetASI->GetAbilitySystemComponent() : nullptr;
	if (!TargetASC)
	{
		return false;
	}

	FProtoDamageApplyParams DmgParams;
	DmgParams.PhysicalDamage = BasicAttackDamage;
	DmgParams.DamageCategory = EProtoDamageCategory::Strike;
	DmgParams.bIsMeleeHit = true;
	DmgParams.bEvadeableByDodgeRoll = true;
	DmgParams.PoiseDamage = BasicAttackPoiseDamage;
	DmgParams.InstigatorActor = this;
	return UProtoDamageExecution::ApplyDamageEffect(AbilitySystemComponent, TargetASC, DmgParams);
}

void AProtoEnemyCharacter::HandleServerDeath()
{
	if (!HasAuthority() || bIsDead)
	{
		return;
	}

	bIsDead = true;

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_Dead, true);
		AbilitySystemComponent->CancelAllAbilities();
	}

	if (UWorld* World = GetWorld())
	{
		if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
		{
			GS->UnregisterEnemy(this);
		}
	}

	ApplyDeadVisualAndCollisionState();
	OnEnemyDied.Broadcast(this);
	SetLifeSpan(FMath::Max(DeathDespawnDelaySec, 0.25f));
}

void AProtoEnemyCharacter::OnRep_IsDead()
{
	if (bIsDead)
	{
		ApplyDeadVisualAndCollisionState();
	}
}

void AProtoEnemyCharacter::ApplyDeadVisualAndCollisionState()
{
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->DisableMovement();
	}
	// Visual keel-over feedback directly in UE 5.9 so killed units are unmistakably down before despawn
	const FRotator CurRot = GetActorRotation();
	SetActorRotation(FRotator(-68.0f, CurRot.Yaw, 22.0f));
}

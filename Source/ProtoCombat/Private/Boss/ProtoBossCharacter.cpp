// Copyright Proto_00. All Rights Reserved.

#include "Boss/ProtoBossCharacter.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Combat/ProtoDamageExecution.h"
#include "Combat/ProtoHitboxLibrary.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "GAS/ProtoAttributeSet.h"
#include "ProtoGameplayTags.h"
#include "TimerManager.h"

AProtoTelegraphActor::AProtoTelegraphActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	TelegraphDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("TelegraphDecal"));
	TelegraphDecal->SetupAttachment(Root);
	TelegraphDecal->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
}

void AProtoTelegraphActor::InitializeFromSpec(const UDA_BossAttackSpec* InSpec)
{
	if (!InSpec)
	{
		return;
	}
	CachedSpec = InSpec->HitboxSpec;
	TotalWindupSec = FMath::Max(InSpec->WindupSec, 0.05f);
	ElapsedSec = 0.0f;
	bUnblockable = InSpec->bIsUnblockable;

	// Sync decal bounds strictly 1:1 with FProtoHitboxSpec (0 cm discrepancy)
	if (TelegraphDecal)
	{
		if (CachedSpec.Shape == EProtoHitboxShape::LineBox)
		{
			TelegraphDecal->DecalSize = FVector(120.0f, CachedSpec.WidthCm * 0.5f, CachedSpec.LengthCm * 0.5f);
		}
		else
		{
			const float R = FMath::Max(CachedSpec.RadiusCm, 10.0f);
			TelegraphDecal->DecalSize = FVector(120.0f, R, R);
		}
	}

	SetLifeSpan(TotalWindupSec + 0.15f);
}

void AProtoTelegraphActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ElapsedSec += DeltaTime;
}

float AProtoTelegraphActor::GetNormalizedProgress() const
{
	return FMath::Clamp(ElapsedSec / FMath::Max(TotalWindupSec, 0.05f), 0.0f, 1.0f);
}

// ============================================================================
// AProtoBossCharacter
// ============================================================================

AProtoBossCharacter::AProtoBossCharacter()
{
	bIsSmallEnemy = false;
	TelegraphActorClass = AProtoTelegraphActor::StaticClass();

	// Boss 450 cm tall Super Tile silhouette
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->InitCapsuleSize(95.0f, 225.0f);
		Capsule->SetCollisionObjectType(PROTO_ECC_BossHitbox);
		Capsule->SetCollisionResponseToChannel(PROTO_ECC_EnemyTarget, ECR_Block);
	}

	if (PoiseComponent)
	{
		PoiseComponent->EntityTier = EProtoPoiseEntityTier::Boss;
		PoiseComponent->BaseHeavyStunThreshold = 500.0f;
	}
}

void AProtoBossCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && AttributeSet)
	{
		AttributeSet->InitMaxHealth(2500.0f);
		AttributeSet->InitHealth(2500.0f);
		AttributeSet->InitArmour(120.0f);
	}
}

void AProtoBossCharacter::StartBossAttack(const UDA_BossAttackSpec* AttackSpec)
{
	if (!HasAuthority() || !AttackSpec)
	{
		return;
	}
	if (PoiseComponent && (PoiseComponent->IsHeavyStunned() || PoiseComponent->IsFrozen() || PoiseComponent->IsElectrocuted()))
	{
		return;
	}

	ActiveAttackSpec = AttackSpec;
	LockedAttackOrigin = GetActorLocation();
	LockedAttackForward = GetActorForwardVector().GetSafeNormal2D();

	if (AttackSpec->bIsUnblockable)
	{
		OnBossUnblockableFlash.Broadcast(AttackSpec->SidechainDuckingDb);
	}

	if (UWorld* World = GetWorld())
	{
		if (TelegraphActorClass)
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = this;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			const FVector Right2D(-LockedAttackForward.Y, LockedAttackForward.X, 0.0);
			const FVector SpawnLoc = LockedAttackOrigin
				+ LockedAttackForward * AttackSpec->HitboxSpec.OffsetCm.X
				+ Right2D * AttackSpec->HitboxSpec.OffsetCm.Y;
			ActiveTelegraph = World->SpawnActor<AProtoTelegraphActor>(
				TelegraphActorClass,
				SpawnLoc,
				LockedAttackForward.Rotation(),
				SpawnParams);
			if (ActiveTelegraph)
			{
				ActiveTelegraph->InitializeFromSpec(AttackSpec);
			}
		}

		World->GetTimerManager().SetTimer(
			AttackWindupTimerHandle,
			this,
			&AProtoBossCharacter::OnBossWindupFinished,
			FMath::Max(AttackSpec->WindupSec, 0.05f),
			false);
	}
}

void AProtoBossCharacter::OnBossWindupFinished()
{
	if (!HasAuthority() || !ActiveAttackSpec)
	{
		return;
	}
	if (PoiseComponent && PoiseComponent->IsHeavyStunned())
	{
		ActiveAttackSpec = nullptr;
		return;
	}

	TArray<AActor*> Ignored{ this };
	TArray<AActor*> HitActors;
	UProtoHitboxLibrary::EvaluateActorsInHitbox(
		this,
		LockedAttackOrigin,
		LockedAttackForward,
		ActiveAttackSpec->HitboxSpec,
		Ignored,
		HitActors);

	for (AActor* Target : HitActors)
	{
		AProtoPlayerCharacter* PlayerTarget = Cast<AProtoPlayerCharacter>(Target);
		if (!PlayerTarget)
		{
			continue;
		}
		UAbilitySystemComponent* TargetASC = PlayerTarget->GetAbilitySystemComponent();
		UProtoAttributeSet* TargetAttrs = TargetASC ? const_cast<UProtoAttributeSet*>(TargetASC->GetSet<UProtoAttributeSet>()) : nullptr;
		if (!TargetASC || !TargetAttrs)
		{
			continue;
		}

		FProtoDamageEvalInput EvalIn;
		EvalIn.WeaponBaseDamage = ActiveAttackSpec->BaseDamage;
		EvalIn.DamageCategory = ActiveAttackSpec->HitboxSpec.DamageCategory;
		EvalIn.bTargetEvading = ActiveAttackSpec->bEvadeableByDodgeRoll
			&& TargetASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Evading);
		EvalIn.TargetArmour = TargetAttrs->GetArmour();
		EvalIn.TargetLightResist = TargetAttrs->GetLightningResist();
		EvalIn.TargetColdResist = TargetAttrs->GetColdResist();
		EvalIn.TargetFireResist = TargetAttrs->GetFireResist();
		EvalIn.TargetChaosResist = TargetAttrs->GetChaosResist();
		EvalIn.TargetCurrentES = TargetAttrs->GetEnergyShield();
		EvalIn.TargetCurrentHP = TargetAttrs->GetHealth();
		EvalIn.BasePoiseDamage = ActiveAttackSpec->PoiseDamage;
		EvalIn.CritRoll = 1.0f;

		const FProtoDamageEvalResult EvalOut = UProtoDamageExecution::EvaluateEightStageDamage(EvalIn);

		FProtoDamageLogEntry LogEntry;
		LogEntry.TimestampSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		LogEntry.SourceName = GetName();
		LogEntry.AttackId = ActiveAttackSpec->AttackId;
		LogEntry.DamageToES = EvalOut.DamageToES;
		LogEntry.DamageToHP = EvalOut.DamageToHP;
		LogEntry.bWasCrit = EvalOut.bWasCrit;
		LogEntry.bWasEvaded = EvalOut.bWasEvaded;
		PlayerTarget->RecordDamageLog(LogEntry);

		if (!EvalOut.bWasEvaded)
		{
			TargetAttrs->SetEnergyShield(FMath::Max(0.0f, TargetAttrs->GetEnergyShield() - EvalOut.DamageToES));
			TargetAttrs->SetHealth(FMath::Max(0.0f, TargetAttrs->GetHealth() - EvalOut.DamageToHP));
			PlayerTarget->NotifyServerDamageTaken(ActiveAttackSpec->HitboxSpec.DamageCategory);
			if (EvalOut.bFatalHit)
			{
				PlayerTarget->HandleServerDeath();
			}
		}
	}

	ActiveAttackSpec = nullptr;
}

void AProtoBossCharacter::CheckPhaseTransition()
{
	if (!HasAuthority() || CurrentPhase >= 2 || !AttributeSet)
	{
		return;
	}

	const float MaxHP = FMath::Max(AttributeSet->GetMaxHealth(), 1.0f);
	if ((AttributeSet->GetHealth() / MaxHP) <= 0.50f)
	{
		CurrentPhase = 2;
		bDestructiblePartsDetached = true;
		if (AbilitySystemComponent)
		{
			AbilitySystemComponent->AddLooseGameplayTag(ProtoGameplayTags::State_Boss_Phase2);
		}
		OnBossPhaseChanged.Broadcast(CurrentPhase);
	}
}

// Copyright Proto_00. All Rights Reserved.

#include "GAS/Abilities/GA_ProtoPrimaryAttack.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Character/ProtoPlayerController.h"
#include "Combat/ProtoDamageExecution.h"
#include "Combat/ProtoHitboxLibrary.h"
#include "Data/ProtoSkillDataAsset.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "GAS/ProtoAttributeSet.h"
#include "ProtoGameplayTags.h"
#include "TimerManager.h"

UGA_ProtoPrimaryAttack::UGA_ProtoPrimaryAttack()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(ProtoGameplayTags::Ability_Combat_Primary);
	SetAssetTags(AssetTags);

	ActivationBlockedTags.AddTag(ProtoGameplayTags::State_Combat_HeavyStun);
	ActivationBlockedTags.AddTag(ProtoGameplayTags::State_Combat_DodgeRolling);
	ActivationBlockedTags.AddTag(ProtoGameplayTags::State_Combat_Dead);
}

void UGA_ProtoPrimaryAttack::ComputeScaledSkillTimings(
	const UProtoSkillDataAsset* SkillAsset,
	float AttackSpeed,
	float& OutWindupSec,
	float& OutActiveSec,
	float& OutRecoverySec)
{
	const float SafeSpeed = FMath::Max(AttackSpeed, 0.1f);
	if (!SkillAsset)
	{
		OutWindupSec = 0.18f / SafeSpeed;
		OutActiveSec = 0.08f / SafeSpeed;
		OutRecoverySec = 0.22f / SafeSpeed;
		return;
	}

	OutWindupSec = SkillAsset->GetScaledPhaseDuration(SkillAsset->WindupSec, SafeSpeed);
	OutActiveSec = SkillAsset->GetScaledPhaseDuration(SkillAsset->ActiveSec, SafeSpeed);
	OutRecoverySec = SkillAsset->GetScaledPhaseDuration(SkillAsset->RecoverySec, SafeSpeed);
}

void UGA_ProtoPrimaryAttack::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	bManaCommitted = false;
	CurrentPhase = EProtoSkillPhase::Windup;

	float AttackSpeed = 1.0f;
	if (UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		if (const UProtoAttributeSet* Attrs = ASC->GetSet<UProtoAttributeSet>())
		{
			AttackSpeed = Attrs->GetAttackSpeed();
			// Reject activation if player lacks enough mana, but DO NOT deduct until Windup finishes
			if (SkillData && Attrs->GetMana() < SkillData->ManaCost)
			{
				EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
				return;
			}
		}
		ASC->SetReplicatedStateTag(ProtoGameplayTags::State_Cancel_AllowDodge, true);
	}

	float WindupSec = 0.18f;
	ComputeScaledSkillTimings(SkillData, AttackSpeed, WindupSec, CachedActiveSec, CachedRecoverySec);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			PhaseTimerHandle,
			this,
			&UGA_ProtoPrimaryAttack::OnWindupFinished,
			FMath::Max(WindupSec, 0.01f),
			false);
	}
	else
	{
		OnWindupFinished();
	}
}

void UGA_ProtoPrimaryAttack::OnWindupFinished()
{
	// Commit mana strictly upon completing Windup (canceling during Windup preserves 100% mana)
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		if (UProtoAttributeSet* Attrs = const_cast<UProtoAttributeSet*>(ASC->GetSet<UProtoAttributeSet>()))
		{
			const float Cost = SkillData ? SkillData->ManaCost : 0.0f;
			if (Cost > 0.0f && HasAuthority(&CurrentActivationInfo))
			{
				Attrs->SetMana(FMath::Max(0.0f, Attrs->GetMana() - Cost));
			}
		}
	}
	bManaCommitted = true;
	CurrentPhase = EProtoSkillPhase::Active;

	ExecuteActiveHitboxSweep();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			PhaseTimerHandle,
			this,
			&UGA_ProtoPrimaryAttack::OnActiveFinished,
			FMath::Max(CachedActiveSec, 0.01f),
			false);
	}
}

void UGA_ProtoPrimaryAttack::ExecuteActiveHitboxSweep()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || !Avatar->HasAuthority())
	{
		return;
	}

	FProtoHitboxSpec Spec;
	if (SkillData)
	{
		Spec = SkillData->HitboxSpec;
	}
	else
	{
		Spec.Shape = EProtoHitboxShape::Cone;
		Spec.RadiusCm = 160.0f;
		Spec.HalfAngleDeg = 55.0f;
		Spec.OffsetCm = FVector(40.0, 0.0, 0.0);
		Spec.CollisionChannel = FName(TEXT("ECC_EnemyTarget"));
	}

	// Use server-authoritative cursor aim forward synced from client RPC
	FVector AimForward = Avatar->GetActorForwardVector().GetSafeNormal2D();
	if (const APawn* AvatarPawn = Cast<APawn>(Avatar))
	{
		if (const AProtoPlayerController* PC = Cast<AProtoPlayerController>(AvatarPawn->GetController()))
		{
			AimForward = PC->GetAuthoritativeAimForward();
		}
	}

	if (AProtoPlayerCharacter* PlayerChar = Cast<AProtoPlayerCharacter>(Avatar))
	{
		PlayerChar->MulticastPlayBeamSlashVFX(AimForward, Spec.RadiusCm);
	}

	TArray<AActor*> Ignored{ Avatar };
	TArray<AActor*> HitActors;
	UProtoHitboxLibrary::EvaluateActorsInHitbox(Avatar, Avatar->GetActorLocation(), AimForward, Spec, Ignored, HitActors);

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	const UProtoAttributeSet* SourceAttrs = SourceASC ? SourceASC->GetSet<UProtoAttributeSet>() : nullptr;

	// Extract base physical damage from SkillData StatModifiers if present
	float BasePhysDamage = 80.0f;
	if (SkillData)
	{
		for (const FProtoStatModifier& Mod : SkillData->StatModifiers)
		{
			if (Mod.Operation == EProtoStatModOp::Base && Mod.Value > 0.0f)
			{
				BasePhysDamage = Mod.Value;
				break;
			}
		}
	}

	for (AActor* Target : HitActors)
	{
		const IAbilitySystemInterface* TargetASI = Cast<IAbilitySystemInterface>(Target);
		UAbilitySystemComponent* TargetASC = TargetASI ? TargetASI->GetAbilitySystemComponent() : nullptr;
		if (!TargetASC)
		{
			continue;
		}

		// Route strictly through GAS UGE_ProtoDamage -> UProtoDamageExecution (no direct SetHealth bypass)
		FProtoDamageApplyParams DmgParams;
		DmgParams.PhysicalDamage = BasePhysDamage;
		DmgParams.DamageCategory = Spec.DamageCategory;
		DmgParams.bIsMeleeHit = (Spec.DamageCategory == EProtoDamageCategory::Strike || Spec.DamageCategory == EProtoDamageCategory::Slam);
		DmgParams.bEvadeableByDodgeRoll = (Spec.DamageCategory == EProtoDamageCategory::Strike || Spec.DamageCategory == EProtoDamageCategory::Projectile);
		DmgParams.CritChance = SkillData ? SkillData->BaseCritChance : (SourceAttrs ? SourceAttrs->GetCritChance() : 0.05f);
		DmgParams.CritMultiplier = SkillData ? SkillData->BaseCritMultiplier : (SourceAttrs ? SourceAttrs->GetCritMultiplier() : 2.0f);
		DmgParams.PoiseDamage = SkillData ? SkillData->PoiseDamage : 18.0f;
		DmgParams.InstigatorActor = Avatar;
		DmgParams.SourceDataObject = SkillData;

		UProtoDamageExecution::ApplyDamageEffect(SourceASC, TargetASC, DmgParams);
	}
}

void UGA_ProtoPrimaryAttack::OnActiveFinished()
{
	CurrentPhase = EProtoSkillPhase::Recovery;
	if (UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ASC->SetReplicatedStateTag(ProtoGameplayTags::State_Cancel_AllowMove, true);
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			PhaseTimerHandle,
			this,
			&UGA_ProtoPrimaryAttack::OnRecoveryFinished,
			FMath::Max(CachedRecoverySec, 0.01f),
			false);
	}
}

void UGA_ProtoPrimaryAttack::OnRecoveryFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_ProtoPrimaryAttack::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
	}

	if (UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ASC->SetReplicatedStateTag(ProtoGameplayTags::State_Cancel_AllowDodge, false);
		ASC->SetReplicatedStateTag(ProtoGameplayTags::State_Cancel_AllowMove, false);
	}

	CurrentPhase = EProtoSkillPhase::Idle;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);

	if (UProtoAbilitySystemComponent* ProtoASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ProtoASC->TryConsumeBufferedInput();
	}
}

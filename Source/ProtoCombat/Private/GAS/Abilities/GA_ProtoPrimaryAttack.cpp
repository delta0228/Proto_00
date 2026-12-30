// Copyright Proto_00. All Rights Reserved.

#include "GAS/Abilities/GA_ProtoPrimaryAttack.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Combat/ProtoDamageExecution.h"
#include "Combat/ProtoHitboxLibrary.h"
#include "Combat/ProtoPoiseComponent.h"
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
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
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
		ASC->AddLooseGameplayTag(ProtoGameplayTags::State_Cancel_AllowDodge);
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

	TArray<AActor*> Ignored{ Avatar };
	TArray<AActor*> HitActors;
	UProtoHitboxLibrary::EvaluateActorsInHitbox(Avatar, Avatar->GetActorLocation(), Avatar->GetActorForwardVector(), Spec, Ignored, HitActors);

	const UProtoAttributeSet* SourceAttrs = GetAbilitySystemComponentFromActorInfo()
		? GetAbilitySystemComponentFromActorInfo()->GetSet<UProtoAttributeSet>()
		: nullptr;

	for (AActor* Target : HitActors)
	{
		const IAbilitySystemInterface* TargetASI = Cast<IAbilitySystemInterface>(Target);
		UAbilitySystemComponent* TargetASC = TargetASI ? TargetASI->GetAbilitySystemComponent() : nullptr;
		if (!TargetASC)
		{
			continue;
		}
		UProtoAttributeSet* TargetAttrs = const_cast<UProtoAttributeSet*>(TargetASC->GetSet<UProtoAttributeSet>());
		if (!TargetAttrs)
		{
			continue;
		}

		FProtoDamageEvalInput EvalIn;
		EvalIn.WeaponBaseDamage = 32.0f;
		EvalIn.DamageCategory = Spec.DamageCategory;
		EvalIn.bTargetEvading = TargetASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Evading);
		EvalIn.CritChance = SkillData ? SkillData->BaseCritChance : (SourceAttrs ? SourceAttrs->GetCritChance() : 0.05f);
		EvalIn.CritMultiplier = SkillData ? SkillData->BaseCritMultiplier : (SourceAttrs ? SourceAttrs->GetCritMultiplier() : 2.0f);
		EvalIn.CritRoll = FMath::FRand();
		EvalIn.TargetArmour = TargetAttrs->GetArmour();
		EvalIn.TargetLightResist = TargetAttrs->GetLightningResist();
		EvalIn.TargetColdResist = TargetAttrs->GetColdResist();
		EvalIn.TargetFireResist = TargetAttrs->GetFireResist();
		EvalIn.TargetChaosResist = TargetAttrs->GetChaosResist();
		EvalIn.TargetCurrentES = TargetAttrs->GetEnergyShield();
		EvalIn.TargetCurrentHP = TargetAttrs->GetHealth();
		EvalIn.BasePoiseDamage = SkillData ? SkillData->PoiseDamage : 18.0f;
		EvalIn.bIsMeleeHit = (Spec.DamageCategory == EProtoDamageCategory::Strike || Spec.DamageCategory == EProtoDamageCategory::Slam);

		const FProtoDamageEvalResult EvalOut = UProtoDamageExecution::EvaluateEightStageDamage(EvalIn);
		if (!EvalOut.bWasEvaded)
		{
			TargetAttrs->SetEnergyShield(FMath::Max(0.0f, TargetAttrs->GetEnergyShield() - EvalOut.DamageToES));
			TargetAttrs->SetHealth(FMath::Max(0.0f, TargetAttrs->GetHealth() - EvalOut.DamageToHP));
			if (UProtoPoiseComponent* PoiseComp = Target->FindComponentByClass<UProtoPoiseComponent>())
			{
				PoiseComp->AddHeavyStunBuildup(EvalOut.ComputedPoiseBuildup);
			}
		}
	}
}

void UGA_ProtoPrimaryAttack::OnActiveFinished()
{
	CurrentPhase = EProtoSkillPhase::Recovery;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->AddLooseGameplayTag(ProtoGameplayTags::State_Cancel_AllowMove);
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

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(ProtoGameplayTags::State_Cancel_AllowDodge);
		ASC->RemoveLooseGameplayTag(ProtoGameplayTags::State_Cancel_AllowMove);
	}

	CurrentPhase = EProtoSkillPhase::Idle;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);

	if (UProtoAbilitySystemComponent* ProtoASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ProtoASC->TryConsumeBufferedInput();
	}
}

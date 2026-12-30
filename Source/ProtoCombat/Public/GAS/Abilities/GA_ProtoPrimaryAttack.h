// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "ProtoCoreTypes.h"
#include "GA_ProtoPrimaryAttack.generated.h"

class UProtoSkillDataAsset;

UENUM(BlueprintType)
enum class EProtoSkillPhase : uint8
{
	Idle,
	Windup,
	Active,
	Recovery
};

/**
 * Phase 2 Attack-Speed-Scaled 3-Stage Skill State Machine (Windup -> Active -> Recovery).
 * - Fixed hardcoded attack duration is forbidden: all phases scale by 1 / AttackSpeed.
 * - Mana is committed at end of Windup (canceling via DodgeRoll/HeavyStun during Windup spends 0 Mana).
 * - Active phase evaluates hits via UProtoHitboxLibrary + UProtoDamageExecution.
 */
UCLASS()
class PROTOCOMBAT_API UGA_ProtoPrimaryAttack : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_ProtoPrimaryAttack();

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

	/** Pure timing helper shared by runtime and Phase 2 Automation Tests. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat|Skill")
	static void ComputeScaledSkillTimings(
		const UProtoSkillDataAsset* SkillAsset,
		float AttackSpeed,
		float& OutWindupSec,
		float& OutActiveSec,
		float& OutRecoverySec);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Skill")
	TObjectPtr<UProtoSkillDataAsset> SkillData;

	UFUNCTION(BlueprintCallable, Category = "Proto|Combat|Skill")
	EProtoSkillPhase GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Combat|Skill")
	bool HasCommittedMana() const { return bManaCommitted; }

private:
	void OnWindupFinished();
	void OnActiveFinished();
	void OnRecoveryFinished();
	void ExecuteActiveHitboxSweep();

	EProtoSkillPhase CurrentPhase = EProtoSkillPhase::Idle;
	bool bManaCommitted = false;
	float CachedActiveSec = 0.08f;
	float CachedRecoverySec = 0.22f;

	FTimerHandle PhaseTimerHandle;
};

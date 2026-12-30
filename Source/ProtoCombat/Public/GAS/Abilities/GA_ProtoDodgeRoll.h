// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GA_ProtoDodgeRoll.generated.h"

/**
 * P1-06 Asymmetric Dodge Roll GameplayAbility.
 * - D = 4.6 m (460 cm), T = 1.15 s, average 4.0 m/s
 * - Evade window [0.000, 0.529] grants State.Combat.Evading (Strike/Projectile only)
 * - Cancels lower priority actions (Move, Combo, Guard/Parry); cannot self-cancel
 */
UCLASS()
class PROTOCOMBAT_API UGA_ProtoDodgeRoll : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_ProtoDodgeRoll();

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

	/**
	 * Phase 2 stat-scaled Dodge Roll formula (EXECUTION_PLAN.md 1.2):
	 * D = floor((4.6 + A) * sqrt(M) * 10) / 10 (m -> cm), T = 1.15 / (sqrt(M * R) * S).
	 */
	UFUNCTION(BlueprintCallable, Category = "Proto|Movement")
	static void ComputeScaledDodgeMetrics(
		float MoveSpeedMultiplierM,
		float DodgeSpeedMultiplierR,
		float ActionSpeedMultiplierS,
		float AdditionalDistMetersA,
		float& OutDistanceCm,
		float& OutDurationSec);

private:
	void OnEvadeWindowExpired();
	void OnDodgeDurationFinished();

	FTimerHandle EvadeWindowTimerHandle;
	FTimerHandle DodgeEndTimerHandle;
	bool bEvadingTagApplied = false;
};

// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GA_ProtoSprint.generated.h"

/**
 * P1-07 Sprint GameplayAbility.
 * - Activated after holding Dodge/Sprint key for >= 0.30s
 * - Grants +50% movement speed (600 cm/s) and State.Combat.Sprinting
 * - Taking damage while sprinting immediately ends Sprint and applies 3.0s HeavyStun
 */
UCLASS()
class PROTOCOMBAT_API UGA_ProtoSprint : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_ProtoSprint();

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void InputReleased(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

	/** Server-authoritative trigger when damaged while sprinting: applies 3.0s HeavyStun. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Sprint")
	void NotifyHitWhileSprinting();
};

// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "ProtoCoreTypes.h"
#include "ProtoAbilitySystemComponent.generated.h"

USTRUCT()
struct FProtoBufferedAbilityInput
{
	GENERATED_BODY()

	FGameplayTag AbilityTag;
	double TimestampSec = 0.0;
	EProtoCancelPriority Priority = EProtoCancelPriority::Move;
};

/**
 * Custom GAS AbilitySystemComponent with 0.20s input buffer, cancel priority enforcement,
 * and replicated state tag management (AddReplicatedLooseGameplayTag on authority).
 */
UCLASS(ClassGroup = (Proto), meta = (BlueprintSpawnableComponent))
class PROTOCOMBAT_API UProtoAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UProtoAbilitySystemComponent();

	/** Attempts immediate activation or buffers for ProtoADR::InputBufferWindowSec (0.20s). */
	UFUNCTION(BlueprintCallable, Category = "Proto|GAS")
	bool TryActivateOrBufferAbilityByTag(const FGameplayTag& AbilityTag, EProtoCancelPriority Priority);

	/** Consumes any valid buffered input when a cancel window opens or active ability finishes. */
	UFUNCTION(BlueprintCallable, Category = "Proto|GAS")
	bool TryConsumeBufferedInput();

	UFUNCTION(BlueprintCallable, Category = "Proto|GAS")
	void ClearBufferedInput();

	/** Checks whether an incoming damage category is evaded by current State.Combat.Evading. */
	UFUNCTION(BlueprintCallable, Category = "Proto|GAS")
	bool CanEvadeDamageCategory(EProtoDamageCategory Category) const;

	/**
	 * Idempotently sets or clears a replicated gameplay state tag (0 or 1 count).
	 * Uses AddReplicatedLooseGameplayTag / RemoveReplicatedLooseGameplayTag on Authority
	 * so state tags replicate to remote clients instead of staying local-only.
	 */
	UFUNCTION(BlueprintCallable, Category = "Proto|GAS")
	void SetReplicatedStateTag(const FGameplayTag& Tag, bool bEnabled);

private:
	bool bHasBufferedInput = false;
	FProtoBufferedAbilityInput BufferedInput;
};

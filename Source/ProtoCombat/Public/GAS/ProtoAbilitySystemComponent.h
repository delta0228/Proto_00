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
 * Custom GAS AbilitySystemComponent with 0.20s input buffer and cancel priority enforcement.
 * Priority Order: HeavyStun > DodgeRoll > Guard/Parry > Combo > Move.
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

private:
	bool bHasBufferedInput = false;
	FProtoBufferedAbilityInput BufferedInput;
};

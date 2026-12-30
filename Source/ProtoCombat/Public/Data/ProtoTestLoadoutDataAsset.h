// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Interfaces/ProtoEquipmentProvider.h"
#include "ProtoTestLoadoutDataAsset.generated.h"

/**
 * Phase 2 Equipment Stub implementing IProtoEquipmentProvider (EXECUTION_PLAN.md 2.2).
 * Injects test WeaponBaseAttackTime, Spirit bonus, and stat modifiers for scaling verification.
 */
UCLASS(BlueprintType)
class PROTOCOMBAT_API UDA_ProtoTestLoadout : public UPrimaryDataAsset, public IProtoEquipmentProvider
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment|Test")
	float EquippedSpiritBonus = 25.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment|Test", meta = (ClampMin = "0.1"))
	float WeaponBaseAttackTimeSec = 0.80f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment|Test")
	float AttackSpeedBonus = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment|Test")
	TArray<FProtoStatModifier> StatModifiers;

	virtual float GetEquippedSpiritBonus_Implementation() const override { return EquippedSpiritBonus; }

	virtual void GetEquippedStatModifiers_Implementation(TArray<FProtoStatModifier>& OutModifiers) const override
	{
		OutModifiers = StatModifiers;
	}

	virtual float GetEquippedWeaponBaseAttackTime_Implementation() const override { return WeaponBaseAttackTimeSec; }
};

// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ProtoCoreTypes.h"
#include "ProtoEquipmentProvider.generated.h"

/**
 * SSOT Equipment Stub Interface (docs/MASTER_SPEC.md Section 1 & 3).
 * Supplies Spirit bonus and stat modifiers to AProtoPlayerState / GAS without
 * locking Phase 1 to a full inventory implementation.
 */
UINTERFACE(MinimalAPI, BlueprintType)
class UProtoEquipmentProvider : public UInterface
{
	GENERATED_BODY()
};

class PROTOCORE_API IProtoEquipmentProvider
{
	GENERATED_BODY()

public:
	/** Returns bonus Spirit granted by equipped gear (added to base 100 Spirit). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Proto|Equipment")
	float GetEquippedSpiritBonus() const;

	/** Returns aggregated stat modifiers from equipped items. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Proto|Equipment")
	void GetEquippedStatModifiers(TArray<FProtoStatModifier>& OutModifiers) const;

	/** Returns active weapon base attack time in seconds (for attack speed scaling). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Proto|Equipment")
	float GetEquippedWeaponBaseAttackTime() const;
};

/**
 * Interface for south-facing exterior walls split into a 150 cm lower rail
 * and hideable upper wall segment (P1-08).
 */
UINTERFACE(MinimalAPI, BlueprintType)
class UProtoOcclusionWallInterface : public UInterface
{
	GENERATED_BODY()
};

class PROTOCORE_API IProtoOcclusionWallInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Proto|Occlusion")
	void SetUpperWallOccluded(bool bOccluded);
};

// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ProtoCoreTypes.h"
#include "ProtoBossAttackSpec.generated.h"

class UMaterialInterface;
class UNiagaraSystem;

/**
 * 1:1 C++ contract matching data/schemas/boss_attack_spec.schema.json.
 * Single Source of Truth for boss hitbox geometry, timing, telegraph decal/VFX, and audio ducking.
 */
UCLASS(BlueprintType)
class PROTOCOMBAT_API UDA_BossAttackSpec : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FName AttackId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FName BossId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hitbox")
	FProtoHitboxSpec HitboxSpec;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.0"))
	float WindupSec = 0.80f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.01"))
	float ActiveSec = 0.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.0"))
	float RecoverySec = 0.50f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	bool bIsUnblockable = false;

	/** Boss Unblockable audio sidechain ducking target (-8 dB). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	float SidechainDuckingDb = ProtoADR::BossUnblockableDuckingDb;

	/** True for Strike/Projectile evaded during [0.000, 0.529] of Dodge Roll. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	bool bEvadeableByDodgeRoll = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float BaseDamage = 50.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float PoiseDamage = 25.0f;

	/** Player hit HeavyStun = 3.0s; Boss self HeavyStun = 6.0s; Normal enemy = 2.0s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float HeavyStunDurationSec = ProtoADR::SprintHitHeavyStunSec;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0", ClampMax = "3"))
	int32 MaxFreezeElectrocuteConsume = 3;

	/** ADR Lock: telegraph decal & VFX scale must derive strictly from HitboxSpec. */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "Telegraph")
	bool bSyncTelegraphToHitbox = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Telegraph")
	TSoftObjectPtr<UMaterialInterface> TelegraphDecalAsset;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Telegraph")
	TSoftObjectPtr<UNiagaraSystem> TelegraphVfxAsset;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	FString AttackSfxEvent;

	/** ADR Lock: Sound Concurrency Stop Quietest cap = 3. */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	int32 SoundConcurrencyCap = ProtoADR::SoundConcurrencyCap;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Modifiers")
	TArray<FProtoStatModifier> StatModifiers;
};

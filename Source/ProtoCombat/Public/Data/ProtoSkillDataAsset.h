// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ProtoCoreTypes.h"
#include "ProtoSkillDataAsset.generated.h"

class UNiagaraSystem;

/**
 * 1:1 C++ contract matching data/schemas/skill_data_asset.schema.json.
 * Fixed hardcoded attack duration is forbidden; all timings scale with AttackSpeed.
 */
UCLASS(BlueprintType)
class PROTOCOMBAT_API UProtoSkillDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FName SkillId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hitbox")
	FProtoHitboxSpec HitboxSpec;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.01"))
	float BaseAttackTimeScale = 1.0f;

	/** ADR Lock: must remain true (fixed attack time is strictly forbidden). */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "Timing")
	bool UseAttackSpeedScaling = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.0"))
	float InputBufferSec = ProtoADR::InputBufferWindowSec;

	/** Higher priority cancels lower: Move(0) < Combo(1) < Guard/Parry(2) < DodgeRoll(3) < HeavyStun(4). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0"))
	int32 CancelPriority = static_cast<int32>(EProtoCancelPriority::Combo);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.0"))
	float WindupSec = 0.20f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.01"))
	float ActiveSec = 0.10f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.0"))
	float RecoverySec = 0.25f;

	/** Settled progressively during Windup to minimize cancel loss. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0.0"))
	float ManaCost = 0.0f;

	/** Reserved from Spirit pool (100 + gear). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0.0"))
	float SpiritReservation = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float BaseCritChance = 0.05f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "1.0"))
	float BaseCritMultiplier = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float PoiseDamage = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	EProtoDamageType DamageType = EProtoDamageType::Physical;

	/** Instant weapon swap (ADR locked to 0.0s). */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	float WeaponSwapSec = 0.0f;

	/** Allowed values: 0.0, 0.03, 0.06 sec. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.0", ClampMax = "0.06"))
	float HitstopSec = 0.03f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.12", ClampMax = "0.25"))
	float CameraShakeDurationSec = 0.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.0", ClampMax = "8.0"))
	float CameraShakeAmplitudeCm = 4.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Modifiers")
	TArray<FProtoStatModifier> StatModifiers;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Assets")
	TSoftObjectPtr<UNiagaraSystem> NiagaraVfxAsset;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Assets")
	FString FmodEventAsset;

	/** Computes scaled phase duration using (BaseWeaponTime + AddedTime) / AttackSpeed rule. */
	UFUNCTION(BlueprintCallable, Category = "Timing")
	float GetScaledPhaseDuration(float BasePhaseSec, float AttackSpeed) const
	{
		const float SafeAttackSpeed = FMath::Max(AttackSpeed, 0.1f);
		return (BasePhaseSec * BaseAttackTimeScale) / SafeAttackSpeed;
	}
};

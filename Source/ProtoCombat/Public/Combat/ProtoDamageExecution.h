// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayEffectExecutionCalculation.h"
#include "ProtoCoreTypes.h"
#include "ProtoDamageExecution.generated.h"

class UAbilitySystemComponent;

/**
 * Deterministic input payload for the 8-Stage Proto_00 Damage Pipeline (MASTER_SPEC.md Section 3).
 */
USTRUCT(BlueprintType)
struct PROTOCOMBAT_API FProtoDamageEvalInput
{
	GENERATED_BODY()

	// Stage 1: Base + Flat * Effectiveness
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage1")
	float WeaponBaseDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage1")
	float FlatPhysical = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage1")
	float FlatLightning = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage1")
	float FlatCold = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage1")
	float FlatFire = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage1")
	float FlatChaos = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage1")
	float DamageEffectiveness = 1.0f;

	// Stage 2: One-way Conversion (Phys -> Light -> Cold -> Fire -> Chaos; >1.0 normalized)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvPhysToLight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvPhysToCold = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvPhysToFire = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvPhysToChaos = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvLightToCold = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvLightToFire = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvLightToChaos = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvColdToFire = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvColdToChaos = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage2")
	float ConvFireToChaos = 0.0f;

	// Stage 3 & 4: Increased (additive) & More (multiplicative)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage3")
	float SumIncreased = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage4")
	TArray<float> MoreMultipliers;

	// Stage 5: Evade Gate
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage5")
	EProtoDamageCategory DamageCategory = EProtoDamageCategory::Strike;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage5")
	bool bTargetEvading = false;

	// Stage 6: Critical Strike (P_crit clamped [0.05, 1.0], default multiplier 2.0x)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage6")
	float CritChance = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage6")
	float CritMultiplier = 2.0f;

	/** Roll in [0, 1); if < clamped CritChance, hit crits. Allows deterministic tests. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage6")
	float CritRoll = 1.0f;

	// Stage 7: Mitigation (Armour DR = A / (A + 10D) max 0.90; Resist cap 75%, max 90%)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage7")
	float TargetArmour = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage7")
	float TargetLightResist = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage7")
	float TargetColdResist = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage7")
	float TargetFireResist = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage7")
	float TargetChaosResist = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage7")
	float TargetMaxResistCap = 0.75f;

	// Stage 8: Vitals & Poise
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage8")
	float TargetCurrentES = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage8")
	float TargetCurrentHP = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage8")
	bool bIsMeleeHit = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Stage8")
	float BasePoiseDamage = 0.0f;
};

USTRUCT(BlueprintType)
struct PROTOCOMBAT_API FProtoDamageEvalResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	bool bWasEvaded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	bool bWasCrit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	float PostMitPhysical = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	float PostMitLightning = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	float PostMitCold = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	float PostMitFire = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	float PostMitChaos = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	float TotalFinalDamage = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	float DamageToES = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	float DamageToHP = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	float ComputedPoiseBuildup = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage|Result")
	bool bFatalHit = false;
};

/**
 * Runtime payload for applying damage strictly through GAS UGE_ProtoDamage -> UProtoDamageExecution.
 */
USTRUCT(BlueprintType)
struct PROTOCOMBAT_API FProtoDamageApplyParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float PhysicalDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float LightningDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float ColdDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float FireDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float ChaosDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	EProtoDamageCategory DamageCategory = EProtoDamageCategory::Strike;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	bool bIsMeleeHit = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	bool bEvadeableByDodgeRoll = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float CritChance = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float CritMultiplier = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float PoiseDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	TObjectPtr<AActor> InstigatorActor = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	TObjectPtr<const UObject> SourceDataObject = nullptr;
};

/**
 * Server-Authoritative 8-Stage GAS Damage Execution Calculation (MASTER_SPEC.md Section 3).
 */
UCLASS()
class PROTOCOMBAT_API UProtoDamageExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UProtoDamageExecution();

	virtual void Execute_Implementation(
		const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;

	/** Pure deterministic 8-stage math evaluator (shared by ExecCalc and Automation Tests). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	static FProtoDamageEvalResult EvaluateEightStageDamage(const FProtoDamageEvalInput& Input);

	/**
	 * Server-authoritative entry point: builds a real UGE_ProtoDamage GameplayEffectSpec
	 * and applies it to TargetASC so all damage flows through UProtoDamageExecution & PostGameplayEffectExecute.
	 */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	static bool ApplyDamageEffect(
		UAbilitySystemComponent* SourceASC,
		UAbilitySystemComponent* TargetASC,
		const FProtoDamageApplyParams& Params);
};

/**
 * Concrete Instant GameplayEffect wired to UProtoDamageExecution.
 * Used by Player Skills, Projectiles, Enemy AI Attacks, and Boss Attacks.
 */
UCLASS()
class PROTOCOMBAT_API UGE_ProtoDamage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_ProtoDamage();
};

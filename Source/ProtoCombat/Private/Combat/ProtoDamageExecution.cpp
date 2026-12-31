// Copyright Proto_00. All Rights Reserved.

#include "Combat/ProtoDamageExecution.h"
#include "AbilitySystemComponent.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Data/ProtoBossAttackSpec.h"
#include "Data/ProtoSkillDataAsset.h"
#include "Engine/World.h"
#include "Game/ProtoGameStateBase.h"
#include "GAS/ProtoAttributeSet.h"
#include "ProtoGameplayTags.h"

namespace ProtoDamageCallerKeys
{
	static const FName DamageCategory(TEXT("Proto.Damage.Category"));
	static const FName IsMelee(TEXT("Proto.Damage.IsMelee"));
	static const FName Evadeable(TEXT("Proto.Damage.Evadeable"));
	static const FName CritChance(TEXT("Proto.Damage.CritChance"));
	static const FName CritMult(TEXT("Proto.Damage.CritMult"));
	static const FName PoiseDamage(TEXT("Proto.Damage.PoiseDamage"));
}

namespace
{
	void ApplyOneWayConversion(float SourceAmount, float& OutRemaining, float C1, float C2, float C3, float C4, float& T1, float& T2, float& T3, float& T4)
	{
		const float P1 = FMath::Max(0.0f, C1);
		const float P2 = FMath::Max(0.0f, C2);
		const float P3 = FMath::Max(0.0f, C3);
		const float P4 = FMath::Max(0.0f, C4);
		const float Sum = P1 + P2 + P3 + P4;
		if (Sum <= KINDA_SMALL_NUMBER || SourceAmount <= 0.0f)
		{
			OutRemaining = SourceAmount;
			return;
		}

		const float Scale = (Sum > 1.0f) ? (1.0f / Sum) : 1.0f;
		const float A1 = SourceAmount * P1 * Scale;
		const float A2 = SourceAmount * P2 * Scale;
		const float A3 = SourceAmount * P3 * Scale;
		const float A4 = SourceAmount * P4 * Scale;

		T1 += A1;
		T2 += A2;
		T3 += A3;
		T4 += A4;
		OutRemaining = FMath::Max(0.0f, SourceAmount - (A1 + A2 + A3 + A4));
	}
}

struct FProtoDamageStatics
{
	DECLARE_ATTRIBUTE_CAPTUREDEF(Armour);
	DECLARE_ATTRIBUTE_CAPTUREDEF(EnergyShield);
	DECLARE_ATTRIBUTE_CAPTUREDEF(Health);

	FProtoDamageStatics()
	{
		DEFINE_ATTRIBUTE_CAPTUREDEF(UProtoAttributeSet, Armour, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UProtoAttributeSet, EnergyShield, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UProtoAttributeSet, Health, Target, false);
	}
};

static const FProtoDamageStatics& DamageStatics()
{
	static FProtoDamageStatics Statics;
	return Statics;
}

UProtoDamageExecution::UProtoDamageExecution()
{
	RelevantAttributesToCapture.Add(DamageStatics().ArmourDef);
	RelevantAttributesToCapture.Add(DamageStatics().EnergyShieldDef);
	RelevantAttributesToCapture.Add(DamageStatics().HealthDef);
}

UGE_ProtoDamage::UGE_ProtoDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayEffectExecutionDefinition ExecDef;
	ExecDef.CalculationClass = UProtoDamageExecution::StaticClass();
	Executions.Add(ExecDef);
}

bool UProtoDamageExecution::ApplyDamageEffect(
	UAbilitySystemComponent* SourceASC,
	UAbilitySystemComponent* TargetASC,
	const FProtoDamageApplyParams& Params)
{
	if (!TargetASC || !TargetASC->IsOwnerActorAuthoritative())
	{
		return false;
	}

	UAbilitySystemComponent* SpecBuilderASC = SourceASC ? SourceASC : TargetASC;
	FGameplayEffectContextHandle Context = SpecBuilderASC->MakeEffectContext();
	if (Params.InstigatorActor)
	{
		Context.AddInstigator(Params.InstigatorActor, Params.InstigatorActor);
	}
	if (Params.SourceDataObject)
	{
		Context.AddSourceObject(Params.SourceDataObject);
	}

	FGameplayEffectSpecHandle SpecHandle = SpecBuilderASC->MakeOutgoingSpec(UGE_ProtoDamage::StaticClass(), 1.0f, Context);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		return false;
	}

	FGameplayEffectSpec& Spec = *SpecHandle.Data.Get();
	Spec.SetSetByCallerMagnitude(ProtoGameplayTags::Damage_Physical, Params.PhysicalDamage);
	Spec.SetSetByCallerMagnitude(ProtoGameplayTags::Damage_Lightning, Params.LightningDamage);
	Spec.SetSetByCallerMagnitude(ProtoGameplayTags::Damage_Cold, Params.ColdDamage);
	Spec.SetSetByCallerMagnitude(ProtoGameplayTags::Damage_Fire, Params.FireDamage);
	Spec.SetSetByCallerMagnitude(ProtoGameplayTags::Damage_Chaos, Params.ChaosDamage);

	Spec.SetSetByCallerMagnitude(ProtoDamageCallerKeys::DamageCategory, static_cast<float>(Params.DamageCategory));
	Spec.SetSetByCallerMagnitude(ProtoDamageCallerKeys::IsMelee, Params.bIsMeleeHit ? 1.0f : 0.0f);
	Spec.SetSetByCallerMagnitude(ProtoDamageCallerKeys::Evadeable, Params.bEvadeableByDodgeRoll ? 1.0f : 0.0f);
	Spec.SetSetByCallerMagnitude(ProtoDamageCallerKeys::CritChance, Params.CritChance);
	Spec.SetSetByCallerMagnitude(ProtoDamageCallerKeys::CritMult, Params.CritMultiplier);
	Spec.SetSetByCallerMagnitude(ProtoDamageCallerKeys::PoiseDamage, Params.PoiseDamage);

	if (SourceASC)
	{
		SourceASC->ApplyGameplayEffectSpecToTarget(Spec, TargetASC);
	}
	else
	{
		TargetASC->ApplyGameplayEffectSpecToSelf(Spec);
	}
	return true;
}

FProtoDamageEvalResult UProtoDamageExecution::EvaluateEightStageDamage(const FProtoDamageEvalInput& Input)
{
	FProtoDamageEvalResult Result;

	// Stage 5 (early check): State.Combat.Evading nullifies Strike & Projectile immediately
	const bool bEvadeable = (Input.DamageCategory == EProtoDamageCategory::Strike || Input.DamageCategory == EProtoDamageCategory::Projectile);
	if (Input.bTargetEvading && bEvadeable)
	{
		Result.bWasEvaded = true;
		return Result;
	}

	// Stage 1: Base + Flat * Effectiveness
	const float Eff = FMath::Max(0.0f, Input.DamageEffectiveness);
	float Phys = (Input.WeaponBaseDamage + Input.FlatPhysical) * Eff;
	float Light = Input.FlatLightning * Eff;
	float Cold = Input.FlatCold * Eff;
	float Fire = Input.FlatFire * Eff;
	float Chaos = Input.FlatChaos * Eff;

	// Stage 2: One-way Conversion (Phys -> Light -> Cold -> Fire -> Chaos; >100% normalized)
	float Unused = 0.0f;
	ApplyOneWayConversion(Phys, Phys, Input.ConvPhysToLight, Input.ConvPhysToCold, Input.ConvPhysToFire, Input.ConvPhysToChaos, Light, Cold, Fire, Chaos);
	ApplyOneWayConversion(Light, Light, Input.ConvLightToCold, Input.ConvLightToFire, Input.ConvLightToChaos, 0.0f, Cold, Fire, Chaos, Unused);
	ApplyOneWayConversion(Cold, Cold, Input.ConvColdToFire, Input.ConvColdToChaos, 0.0f, 0.0f, Fire, Chaos, Unused, Unused);
	ApplyOneWayConversion(Fire, Fire, Input.ConvFireToChaos, 0.0f, 0.0f, 0.0f, Chaos, Unused, Unused, Unused);

	// Stage 3: Increased (additive)
	const float IncMult = FMath::Max(0.0f, 1.0f + Input.SumIncreased);
	Phys *= IncMult;
	Light *= IncMult;
	Cold *= IncMult;
	Fire *= IncMult;
	Chaos *= IncMult;

	// Stage 4: More (multiplicative)
	float MoreMult = 1.0f;
	for (const float M : Input.MoreMultipliers)
	{
		MoreMult *= FMath::Max(0.0f, 1.0f + M);
	}
	Phys *= MoreMult;
	Light *= MoreMult;
	Cold *= MoreMult;
	Fire *= MoreMult;
	Chaos *= MoreMult;

	// Stage 6: Critical Strike (P_crit in [0.05, 1.0], default 2.0x)
	const float ClampedCritChance = FMath::Clamp(Input.CritChance, 0.05f, 1.0f);
	const float ClampedCritMult = FMath::Max(1.0f, Input.CritMultiplier);
	if (Input.CritRoll < ClampedCritChance)
	{
		Result.bWasCrit = true;
		Phys *= ClampedCritMult;
		Light *= ClampedCritMult;
		Cold *= ClampedCritMult;
		Fire *= ClampedCritMult;
		Chaos *= ClampedCritMult;
	}

	// Stage 7: Armour DR = Clamp(A / (A + 10D), 0, 0.90) & Resistances (default cap 75%, hard max 90%)
	float PhysDR = 0.0f;
	if (Phys > KINDA_SMALL_NUMBER && Input.TargetArmour > 0.0f)
	{
		PhysDR = FMath::Clamp(Input.TargetArmour / (Input.TargetArmour + 10.0f * Phys), 0.0f, 0.90f);
	}
	const float ResCap = FMath::Clamp(Input.TargetMaxResistCap, 0.0f, 0.90f);
	const float LightRes = FMath::Clamp(Input.TargetLightResist, -1.0f, ResCap);
	const float ColdRes = FMath::Clamp(Input.TargetColdResist, -1.0f, ResCap);
	const float FireRes = FMath::Clamp(Input.TargetFireResist, -1.0f, ResCap);
	const float ChaosRes = FMath::Clamp(Input.TargetChaosResist, -1.0f, ResCap);

	Result.PostMitPhysical = Phys * (1.0f - PhysDR);
	Result.PostMitLightning = Light * (1.0f - LightRes);
	Result.PostMitCold = Cold * (1.0f - ColdRes);
	Result.PostMitFire = Fire * (1.0f - FireRes);
	Result.PostMitChaos = Chaos * (1.0f - ChaosRes);

	Result.TotalFinalDamage =
		Result.PostMitPhysical + Result.PostMitLightning + Result.PostMitCold + Result.PostMitFire + Result.PostMitChaos;

	// Stage 8: Energy Shield -> HP deduction & Poise buildup (Phys 1.5x * Melee 1.5x = 2.25x)
	const float AvailableES = FMath::Max(0.0f, Input.TargetCurrentES);
	Result.DamageToES = FMath::Min(AvailableES, Result.TotalFinalDamage);
	Result.DamageToHP = FMath::Max(0.0f, Result.TotalFinalDamage - Result.DamageToES);
	Result.bFatalHit = (Result.DamageToHP >= FMath::Max(0.0f, Input.TargetCurrentHP)) && (Result.DamageToHP > 0.0f);

	const float PhysRatio = (Result.TotalFinalDamage > KINDA_SMALL_NUMBER)
		? (Result.PostMitPhysical / Result.TotalFinalDamage)
		: 0.0f;
	const float PhysBonus = FMath::Lerp(1.0f, 1.5f, PhysRatio);
	const float MeleeBonus = Input.bIsMeleeHit ? 1.5f : 1.0f;
	const float BasePoise = (Input.BasePoiseDamage > 0.0f) ? Input.BasePoiseDamage : Result.TotalFinalDamage;
	Result.ComputedPoiseBuildup = BasePoise * PhysBonus * MeleeBonus;

	return Result;
}

void UProtoDamageExecution::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	if (TargetASC)
	{
		if (const UWorld* TargetWorld = TargetASC->GetWorld())
		{
			if (const AProtoGameStateBase* GS = TargetWorld->GetGameState<AProtoGameStateBase>())
			{
				// Cutscene invulnerability gate: no damage or poise buildup during Boss Encounter Cutscene
				if (GS->IsBossIntroCutsceneActive())
				{
					return;
				}
			}
		}
	}
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();

	FAggregatorEvaluateParameters EvalParams;
	EvalParams.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvalParams.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	FProtoDamageEvalInput Input;
	Input.FlatPhysical = Spec.GetSetByCallerMagnitude(ProtoGameplayTags::Damage_Physical, false, 0.0f);
	Input.FlatLightning = Spec.GetSetByCallerMagnitude(ProtoGameplayTags::Damage_Lightning, false, 0.0f);
	Input.FlatCold = Spec.GetSetByCallerMagnitude(ProtoGameplayTags::Damage_Cold, false, 0.0f);
	Input.FlatFire = Spec.GetSetByCallerMagnitude(ProtoGameplayTags::Damage_Fire, false, 0.0f);
	Input.FlatChaos = Spec.GetSetByCallerMagnitude(ProtoGameplayTags::Damage_Chaos, false, 0.0f);

	const int32 RawCat = FMath::RoundToInt(Spec.GetSetByCallerMagnitude(ProtoDamageCallerKeys::DamageCategory, false, static_cast<float>(EProtoDamageCategory::Strike)));
	Input.DamageCategory = static_cast<EProtoDamageCategory>(FMath::Clamp(RawCat, 0, static_cast<int32>(EProtoDamageCategory::DoT)));
	Input.bIsMeleeHit = Spec.GetSetByCallerMagnitude(ProtoDamageCallerKeys::IsMelee, false, 1.0f) > 0.5f;
	const bool bEvadeableBySpec = Spec.GetSetByCallerMagnitude(ProtoDamageCallerKeys::Evadeable, false, 1.0f) > 0.5f;
	Input.CritChance = Spec.GetSetByCallerMagnitude(ProtoDamageCallerKeys::CritChance, false, 0.05f);
	Input.CritMultiplier = Spec.GetSetByCallerMagnitude(ProtoDamageCallerKeys::CritMult, false, 2.0f);
	Input.BasePoiseDamage = Spec.GetSetByCallerMagnitude(ProtoDamageCallerKeys::PoiseDamage, false, 0.0f);
	Input.CritRoll = FMath::FRand();

	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().ArmourDef, EvalParams, Input.TargetArmour);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().EnergyShieldDef, EvalParams, Input.TargetCurrentES);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().HealthDef, EvalParams, Input.TargetCurrentHP);

	if (TargetASC)
	{
		Input.bTargetEvading = bEvadeableBySpec && TargetASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Evading);
		if (const UProtoAttributeSet* TargetAttrs = TargetASC->GetSet<UProtoAttributeSet>())
		{
			Input.TargetLightResist = TargetAttrs->GetLightningResist();
			Input.TargetColdResist = TargetAttrs->GetColdResist();
			Input.TargetFireResist = TargetAttrs->GetFireResist();
			Input.TargetChaosResist = TargetAttrs->GetChaosResist();
		}
	}

	const FProtoDamageEvalResult Result = EvaluateEightStageDamage(Input);

	AActor* TargetAvatar = TargetASC ? TargetASC->GetAvatarActor() : nullptr;
	if (AProtoPlayerCharacter* PlayerTarget = Cast<AProtoPlayerCharacter>(TargetAvatar))
	{
		const FGameplayEffectContextHandle& Ctx = Spec.GetContext();
		FProtoDamageLogEntry LogEntry;
		LogEntry.TimestampSec = PlayerTarget->GetWorld() ? PlayerTarget->GetWorld()->GetTimeSeconds() : 0.0;
		LogEntry.SourceName = Ctx.GetInstigator() ? Ctx.GetInstigator()->GetName() : TEXT("Unknown");
		if (const UDA_BossAttackSpec* BossSpec = Cast<UDA_BossAttackSpec>(Ctx.GetSourceObject()))
		{
			LogEntry.AttackId = BossSpec->AttackId;
		}
		else if (const UProtoSkillDataAsset* SkillSpec = Cast<UProtoSkillDataAsset>(Ctx.GetSourceObject()))
		{
			LogEntry.AttackId = SkillSpec->SkillId;
		}
		LogEntry.DamageToES = Result.DamageToES;
		LogEntry.DamageToHP = Result.DamageToHP;
		LogEntry.bWasCrit = Result.bWasCrit;
		LogEntry.bWasEvaded = Result.bWasEvaded;
		PlayerTarget->RecordDamageLog(LogEntry);
	}

	if (Result.bWasEvaded)
	{
		return;
	}

	if (Result.DamageToES > 0.0f)
	{
		OutExecutionOutput.AddOutputModifier(
			FGameplayModifierEvaluatedData(UProtoAttributeSet::GetEnergyShieldAttribute(), EGameplayModOp::Additive, -Result.DamageToES));
	}
	if (Result.DamageToHP > 0.0f)
	{
		OutExecutionOutput.AddOutputModifier(
			FGameplayModifierEvaluatedData(UProtoAttributeSet::GetHealthAttribute(), EGameplayModOp::Additive, -Result.DamageToHP));
	}

	if (TargetAvatar)
	{
		if (UProtoPoiseComponent* PoiseComp = TargetAvatar->FindComponentByClass<UProtoPoiseComponent>())
		{
			PoiseComp->AddHeavyStunBuildup(Result.ComputedPoiseBuildup);
		}
		if (AProtoPlayerCharacter* PlayerTarget = Cast<AProtoPlayerCharacter>(TargetAvatar))
		{
			PlayerTarget->NotifyServerDamageTaken(Input.DamageCategory);
		}
	}
}

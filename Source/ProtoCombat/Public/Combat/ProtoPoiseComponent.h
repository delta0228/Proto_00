// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ProtoCoreTypes.h"
#include "ProtoPoiseComponent.generated.h"

UENUM(BlueprintType)
enum class EProtoPoiseEntityTier : uint8
{
	Normal UMETA(DisplayName = "Normal (Primed 40%, HeavyStun 2.0s)"),
	Elite  UMETA(DisplayName = "Elite (Primed 60%, HeavyStun 2.0s)"),
	Boss   UMETA(DisplayName = "Boss (Primed 70%, HeavyStun 6.0s)"),
	Player UMETA(DisplayName = "Player (HeavyStun 3.0s)")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProtoHeavyStunTriggered, float, DurationSec);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProtoPrimedStateChanged, bool, bIsPrimed);

/**
 * Server-Authoritative Poise & Crowd Control Component (MASTER_SPEC.md Section 3).
 * Tracks LightStun, HeavyStun (+500%/16.5s surge, 8s/15%/s decay, Primed 40/60/70%),
 * Pin (13s), Freeze (14s, boss max 3), Electrocute (15s, boss max 3), Flammability (4s).
 */
UCLASS(ClassGroup = (Proto), meta = (BlueprintSpawnableComponent))
class PROTOCOMBAT_API UProtoPoiseComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UProtoPoiseComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Deterministic simulation step (also callable directly by unit tests). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	void SimulateStep(float DeltaTime);

	/** Evaluates Light Stun (< 15% ignored; 0.53s duration; player +50% threshold per recent 4s stagger). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool TryApplyLightStun(float StunChance01, float RandomRoll01);

	/** Adds Heavy Stun poise buildup. Returns true if Heavy Stun triggers immediately. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool AddHeavyStunBuildup(float BuildupAmount);

	/** Forces immediate Heavy Stun (e.g., Sprint hit 3.0s penalty). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	void TriggerHeavyStun(float OverrideDurationSec = -1.0f);

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool TryTriggerPin();

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool TryTriggerFreeze();

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool TryTriggerElectrocute();

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	float AddFlammability(float Amount01);

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	float GetEffectiveHeavyStunThreshold() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	float GetHeavyStunRatio() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool IsPrimed() const { return bIsPrimed; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool IsHeavyStunned() const { return HeavyStunRemainingSec > 0.0f; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool IsLightStunned() const { return LightStunRemainingSec > 0.0f; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool IsFrozen() const { return FreezeRemainingSec > 0.0f; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool IsElectrocuted() const { return ElectrocuteRemainingSec > 0.0f; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	bool IsPinned() const { return PinRemainingSec > 0.0f; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	int32 GetBossFreezeConsumes() const { return BossFreezeConsumes; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Poise")
	int32 GetBossElectrocuteConsumes() const { return BossElectrocuteConsumes; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Poise")
	EProtoPoiseEntityTier EntityTier = EProtoPoiseEntityTier::Normal;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Poise")
	float BaseHeavyStunThreshold = 100.0f;

	UPROPERTY(BlueprintAssignable, Category = "Proto|Poise")
	FOnProtoHeavyStunTriggered OnHeavyStunTriggered;

	UPROPERTY(BlueprintAssignable, Category = "Proto|Poise")
	FOnProtoPrimedStateChanged OnPrimedStateChanged;

private:
	float GetPrimedThresholdFraction() const;
	float GetDefaultHeavyStunDuration() const;
	void SyncTagsToASC();

	float CurrentHeavyStunBuildup = 0.0f;
	float TimeSinceLastPoiseHitSec = 0.0f;
	float HeavyStunRemainingSec = 0.0f;
	float HeavyStunSurgeRemainingSec = 0.0f; // +500% -> 0% linearly over 16.5s

	float LightStunRemainingSec = 0.0f;
	TArray<float> RecentPlayerLightStunAges;

	float PinRemainingSec = 0.0f;
	float PinResistanceRecoverySec = 0.0f;

	float FreezeRemainingSec = 0.0f;
	float FreezeResistanceRecoverySec = 0.0f;
	int32 BossFreezeConsumes = 0;

	float ElectrocuteRemainingSec = 0.0f;
	float ElectrocuteResistanceRecoverySec = 0.0f;
	int32 BossElectrocuteConsumes = 0;

	float FlammabilityValue01 = 0.0f;
	float FlammabilityRemainingSec = 0.0f;

	bool bIsPrimed = false;
};

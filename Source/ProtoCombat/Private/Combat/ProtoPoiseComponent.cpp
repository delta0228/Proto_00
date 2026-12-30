// Copyright Proto_00. All Rights Reserved.

#include "Combat/ProtoPoiseComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "ProtoGameplayTags.h"

namespace ProtoPoiseADR
{
	constexpr float LightStunIgnoreThreshold = 0.15f;
	constexpr float LightStunDurationSec = 0.53f;
	constexpr float PlayerRecentStaggerWindowSec = 4.0f;
	constexpr float PlayerRecentStaggerBonusPerHit = 0.50f;

	constexpr float HeavyStunSurgeMultiplier = 5.0f; // +500%
	constexpr float HeavyStunSurgeDurationSec = 16.5f;
	constexpr float HeavyStunIdleDecayDelaySec = 8.0f;
	constexpr float HeavyStunIdleDecayRatePerSec = 0.15f; // 15%/s

	constexpr float PinDurationNormalSec = 3.0f;
	constexpr float PinDurationBossSec = 2.0f;
	constexpr float PinRecoverySec = 13.0f;

	constexpr float FreezeDurationSec = 4.0f;
	constexpr float FreezeRecoverySec = 14.0f;

	constexpr float ElectrocuteDurationSec = 4.0f;
	constexpr float ElectrocuteRecoverySec = 15.0f;

	constexpr int32 BossMaxHardCCConsumes = 3;
	constexpr float FlammabilityWindowSec = 4.0f;
}

UProtoPoiseComponent::UProtoPoiseComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UProtoPoiseComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (const AActor* Owner = GetOwner())
	{
		if (!Owner->HasAuthority())
		{
			return;
		}
	}

	SimulateStep(DeltaTime);
}

void UProtoPoiseComponent::SimulateStep(float DeltaTime)
{
	if (DeltaTime <= 0.0f)
	{
		return;
	}

	// 1. Heavy Stun active countdown -> upon expiration, activate +500% surge for 16.5s
	if (HeavyStunRemainingSec > 0.0f)
	{
		HeavyStunRemainingSec = FMath::Max(0.0f, HeavyStunRemainingSec - DeltaTime);
		if (HeavyStunRemainingSec <= 0.0f)
		{
			HeavyStunSurgeRemainingSec = ProtoPoiseADR::HeavyStunSurgeDurationSec;
			CurrentHeavyStunBuildup = 0.0f;
			bIsPrimed = false;
			OnPrimedStateChanged.Broadcast(false);
		}
	}
	else
	{
		if (HeavyStunSurgeRemainingSec > 0.0f)
		{
			HeavyStunSurgeRemainingSec = FMath::Max(0.0f, HeavyStunSurgeRemainingSec - DeltaTime);
		}

		// 8s without poise hit -> decay buildup at 15%/s of effective threshold
		TimeSinceLastPoiseHitSec += DeltaTime;
		if (TimeSinceLastPoiseHitSec >= ProtoPoiseADR::HeavyStunIdleDecayDelaySec && CurrentHeavyStunBuildup > 0.0f)
		{
			const float DecayAmt = GetEffectiveHeavyStunThreshold() * ProtoPoiseADR::HeavyStunIdleDecayRatePerSec * DeltaTime;
			CurrentHeavyStunBuildup = FMath::Max(0.0f, CurrentHeavyStunBuildup - DecayAmt);
			const bool bNowPrimed = GetHeavyStunRatio() >= GetPrimedThresholdFraction();
			if (bNowPrimed != bIsPrimed)
			{
				bIsPrimed = bNowPrimed;
				OnPrimedStateChanged.Broadcast(bIsPrimed);
			}
		}
	}

	// 2. Light Stun & recent 4s player stagger window
	if (LightStunRemainingSec > 0.0f)
	{
		LightStunRemainingSec = FMath::Max(0.0f, LightStunRemainingSec - DeltaTime);
	}
	for (int32 i = RecentPlayerLightStunAges.Num() - 1; i >= 0; --i)
	{
		RecentPlayerLightStunAges[i] += DeltaTime;
		if (RecentPlayerLightStunAges[i] >= ProtoPoiseADR::PlayerRecentStaggerWindowSec)
		{
			RecentPlayerLightStunAges.RemoveAtSwap(i);
		}
	}

	// 3. Pin / Freeze / Electrocute active timers & recovery windows
	if (PinRemainingSec > 0.0f)
	{
		PinRemainingSec = FMath::Max(0.0f, PinRemainingSec - DeltaTime);
		if (PinRemainingSec <= 0.0f)
		{
			PinResistanceRecoverySec = ProtoPoiseADR::PinRecoverySec;
		}
	}
	else if (PinResistanceRecoverySec > 0.0f)
	{
		PinResistanceRecoverySec = FMath::Max(0.0f, PinResistanceRecoverySec - DeltaTime);
	}

	if (FreezeRemainingSec > 0.0f)
	{
		FreezeRemainingSec = FMath::Max(0.0f, FreezeRemainingSec - DeltaTime);
		if (FreezeRemainingSec <= 0.0f)
		{
			FreezeResistanceRecoverySec = ProtoPoiseADR::FreezeRecoverySec;
		}
	}
	else if (FreezeResistanceRecoverySec > 0.0f)
	{
		FreezeResistanceRecoverySec = FMath::Max(0.0f, FreezeResistanceRecoverySec - DeltaTime);
	}

	if (ElectrocuteRemainingSec > 0.0f)
	{
		ElectrocuteRemainingSec = FMath::Max(0.0f, ElectrocuteRemainingSec - DeltaTime);
		if (ElectrocuteRemainingSec <= 0.0f)
		{
			ElectrocuteResistanceRecoverySec = ProtoPoiseADR::ElectrocuteRecoverySec;
		}
	}
	else if (ElectrocuteResistanceRecoverySec > 0.0f)
	{
		ElectrocuteResistanceRecoverySec = FMath::Max(0.0f, ElectrocuteResistanceRecoverySec - DeltaTime);
	}

	// 4. Flammability 4.0s rolling window
	if (FlammabilityRemainingSec > 0.0f)
	{
		FlammabilityRemainingSec = FMath::Max(0.0f, FlammabilityRemainingSec - DeltaTime);
		if (FlammabilityRemainingSec <= 0.0f)
		{
			FlammabilityValue01 = 0.0f;
		}
	}

	SyncTagsToASC();
}

bool UProtoPoiseComponent::TryApplyLightStun(float StunChance01, float RandomRoll01)
{
	if (StunChance01 < ProtoPoiseADR::LightStunIgnoreThreshold || IsHeavyStunned())
	{
		return false;
	}

	float EffectiveChance = FMath::Clamp(StunChance01, 0.0f, 1.0f);
	if (EntityTier == EProtoPoiseEntityTier::Player && RecentPlayerLightStunAges.Num() > 0)
	{
		const float ThresholdMult = 1.0f + ProtoPoiseADR::PlayerRecentStaggerBonusPerHit * RecentPlayerLightStunAges.Num();
		EffectiveChance /= ThresholdMult;
	}

	if (RandomRoll01 < EffectiveChance)
	{
		LightStunRemainingSec = ProtoPoiseADR::LightStunDurationSec;
		if (EntityTier == EProtoPoiseEntityTier::Player)
		{
			RecentPlayerLightStunAges.Add(0.0f);
		}
		SyncTagsToASC();
		return true;
	}
	return false;
}

bool UProtoPoiseComponent::AddHeavyStunBuildup(float BuildupAmount)
{
	if (BuildupAmount <= 0.0f || IsHeavyStunned())
	{
		return false;
	}

	TimeSinceLastPoiseHitSec = 0.0f;
	const float Threshold = GetEffectiveHeavyStunThreshold();
	CurrentHeavyStunBuildup += BuildupAmount;

	if (CurrentHeavyStunBuildup >= Threshold)
	{
		TriggerHeavyStun();
		return true;
	}

	const bool bNowPrimed = (CurrentHeavyStunBuildup / FMath::Max(Threshold, 1.0f)) >= GetPrimedThresholdFraction();
	if (bNowPrimed != bIsPrimed)
	{
		bIsPrimed = bNowPrimed;
		OnPrimedStateChanged.Broadcast(bIsPrimed);
	}
	SyncTagsToASC();
	return false;
}

void UProtoPoiseComponent::TriggerHeavyStun(float OverrideDurationSec)
{
	const float Duration = (OverrideDurationSec > 0.0f) ? OverrideDurationSec : GetDefaultHeavyStunDuration();
	HeavyStunRemainingSec = Duration;
	CurrentHeavyStunBuildup = GetEffectiveHeavyStunThreshold();
	bIsPrimed = false;
	OnPrimedStateChanged.Broadcast(false);
	OnHeavyStunTriggered.Broadcast(Duration);
	SyncTagsToASC();
}

bool UProtoPoiseComponent::TryTriggerPin()
{
	if (PinRemainingSec > 0.0f || PinResistanceRecoverySec > 0.0f)
	{
		return false;
	}
	PinRemainingSec = (EntityTier == EProtoPoiseEntityTier::Boss)
		? ProtoPoiseADR::PinDurationBossSec
		: ProtoPoiseADR::PinDurationNormalSec;
	SyncTagsToASC();
	return true;
}

bool UProtoPoiseComponent::TryTriggerFreeze()
{
	if (FreezeRemainingSec > 0.0f || FreezeResistanceRecoverySec > 0.0f)
	{
		return false;
	}
	if (EntityTier == EProtoPoiseEntityTier::Boss && BossFreezeConsumes >= ProtoPoiseADR::BossMaxHardCCConsumes)
	{
		return false;
	}
	FreezeRemainingSec = ProtoPoiseADR::FreezeDurationSec;
	if (EntityTier == EProtoPoiseEntityTier::Boss)
	{
		++BossFreezeConsumes;
	}
	SyncTagsToASC();
	return true;
}

bool UProtoPoiseComponent::TryTriggerElectrocute()
{
	if (ElectrocuteRemainingSec > 0.0f || ElectrocuteResistanceRecoverySec > 0.0f)
	{
		return false;
	}
	if (EntityTier == EProtoPoiseEntityTier::Boss && BossElectrocuteConsumes >= ProtoPoiseADR::BossMaxHardCCConsumes)
	{
		return false;
	}
	ElectrocuteRemainingSec = ProtoPoiseADR::ElectrocuteDurationSec;
	if (EntityTier == EProtoPoiseEntityTier::Boss)
	{
		++BossElectrocuteConsumes;
	}
	SyncTagsToASC();
	return true;
}

float UProtoPoiseComponent::AddFlammability(float Amount01)
{
	if (Amount01 > 0.0f)
	{
		FlammabilityValue01 = FMath::Clamp(FlammabilityValue01 + Amount01, 0.0f, 1.0f);
		FlammabilityRemainingSec = ProtoPoiseADR::FlammabilityWindowSec;
	}
	return FlammabilityValue01;
}

float UProtoPoiseComponent::GetEffectiveHeavyStunThreshold() const
{
	const float SurgeFraction = FMath::Clamp(HeavyStunSurgeRemainingSec / ProtoPoiseADR::HeavyStunSurgeDurationSec, 0.0f, 1.0f);
	const float Multiplier = 1.0f + ProtoPoiseADR::HeavyStunSurgeMultiplier * SurgeFraction;
	return FMath::Max(1.0f, BaseHeavyStunThreshold) * Multiplier;
}

float UProtoPoiseComponent::GetHeavyStunRatio() const
{
	return FMath::Clamp(CurrentHeavyStunBuildup / GetEffectiveHeavyStunThreshold(), 0.0f, 1.0f);
}

float UProtoPoiseComponent::GetPrimedThresholdFraction() const
{
	switch (EntityTier)
	{
	case EProtoPoiseEntityTier::Elite:  return 0.60f;
	case EProtoPoiseEntityTier::Boss:   return 0.70f;
	case EProtoPoiseEntityTier::Player: return 1.00f;
	default:                            return 0.40f;
	}
}

float UProtoPoiseComponent::GetDefaultHeavyStunDuration() const
{
	switch (EntityTier)
	{
	case EProtoPoiseEntityTier::Boss:   return 6.0f;
	case EProtoPoiseEntityTier::Player: return 3.0f;
	default:                            return 2.0f;
	}
}

void UProtoPoiseComponent::SyncTagsToASC()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Owner);
	UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
	if (!ASC)
	{
		return;
	}

	auto SyncTag = [ASC](const FGameplayTag& Tag, bool bShouldHave)
	{
		if (UProtoAbilitySystemComponent* ProtoASC = Cast<UProtoAbilitySystemComponent>(ASC))
		{
			ProtoASC->SetReplicatedStateTag(Tag, bShouldHave);
			return;
		}
		ASC->SetLooseGameplayTagCount(
			Tag,
			bShouldHave ? 1 : 0,
			ASC->IsOwnerActorAuthoritative() ? EGameplayTagReplicationState::TagAndCountToAll : EGameplayTagReplicationState::None);
	};

	SyncTag(ProtoGameplayTags::State_Combat_HeavyStun, IsHeavyStunned());
	SyncTag(ProtoGameplayTags::State_Combat_LightStun, IsLightStunned());
	SyncTag(ProtoGameplayTags::State_Combat_Primed, bIsPrimed);
	SyncTag(ProtoGameplayTags::State_Combat_Pinned, IsPinned());
	SyncTag(ProtoGameplayTags::State_Combat_Frozen, IsFrozen());
	SyncTag(ProtoGameplayTags::State_Combat_Electrocuted, IsElectrocuted());
}

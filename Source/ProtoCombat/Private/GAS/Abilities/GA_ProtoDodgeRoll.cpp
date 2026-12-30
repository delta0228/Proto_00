// Copyright Proto_00. All Rights Reserved.

#include "GAS/Abilities/GA_ProtoDodgeRoll.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "GAS/ProtoAttributeSet.h"
#include "Movement/ProtoCharacterMovementComponent.h"
#include "ProtoCoreTypes.h"
#include "ProtoGameplayTags.h"
#include "TimerManager.h"

UGA_ProtoDodgeRoll::UGA_ProtoDodgeRoll()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(ProtoGameplayTags::Ability_Movement_DodgeRoll);
	SetAssetTags(AssetTags);

	ActivationOwnedTags.AddTag(ProtoGameplayTags::State_Combat_DodgeRolling);
	ActivationBlockedTags.AddTag(ProtoGameplayTags::State_Combat_DodgeRolling);
	ActivationBlockedTags.AddTag(ProtoGameplayTags::State_Combat_HeavyStun);

	// Dodge Roll cancels Sprint and lower priority actions
	CancelAbilitiesWithTag.AddTag(ProtoGameplayTags::Ability_Movement_Sprint);
	CancelAbilitiesWithTag.AddTag(ProtoGameplayTags::Ability_Combat_Primary);
}

void UGA_ProtoDodgeRoll::ComputeScaledDodgeMetrics(
	float MoveSpeedMultiplierM,
	float DodgeSpeedMultiplierR,
	float ActionSpeedMultiplierS,
	float AdditionalDistMetersA,
	float& OutDistanceCm,
	float& OutDurationSec)
{
	const float M = FMath::Max(MoveSpeedMultiplierM, 0.25f);
	const float R = FMath::Max(DodgeSpeedMultiplierR, 0.25f);
	const float S = FMath::Max(ActionSpeedMultiplierS, 0.25f);
	const float A = FMath::Max(AdditionalDistMetersA, 0.0f);

	const float DistMeters = FMath::FloorToFloat(((4.6f + A) * FMath::Sqrt(M)) * 10.0f) / 10.0f;
	OutDistanceCm = DistMeters * 100.0f;
	OutDurationSec = FMath::Max(1.15f / (FMath::Sqrt(M * R) * S), 0.20f);
}

void UGA_ProtoDodgeRoll::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ACharacter* AvatarChar = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UProtoCharacterMovementComponent* MoveComp = AvatarChar
		? Cast<UProtoCharacterMovementComponent>(AvatarChar->GetCharacterMovement())
		: nullptr;

	if (!AvatarChar || !MoveComp)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FVector DodgeDir = MoveComp->GetCurrentAcceleration().GetSafeNormal2D();
	if (DodgeDir.IsNearlyZero())
	{
		DodgeDir = AvatarChar->GetActorForwardVector().GetSafeNormal2D();
	}

	float MoveMultM = 1.0f;
	float RollMultR = 1.0f;
	float ActionMultS = 1.0f;
	float AddDistM = 0.0f;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		if (const UProtoAttributeSet* Attrs = ASC->GetSet<UProtoAttributeSet>())
		{
			MoveMultM = FMath::Max(Attrs->GetMoveSpeed() / ProtoADR::BaseMoveSpeedCmPerSec, 0.25f);
			RollMultR = FMath::Max(1.0f + Attrs->GetDodgeSpeedBonus(), 0.25f);
			ActionMultS = FMath::Max(Attrs->GetAttackSpeed(), 0.25f);
			AddDistM = FMath::Max(Attrs->GetDodgeAddDistM(), 0.0f);
		}
	}

	float DistanceCm = ProtoADR::DodgeDistanceCm;
	float DurationSec = ProtoADR::DodgeDurationSec;
	ComputeScaledDodgeMetrics(MoveMultM, RollMultR, ActionMultS, AddDistM, DistanceCm, DurationSec);
	MoveComp->StartDodgeRoll(DodgeDir, DistanceCm, DurationSec);

	// Grant replicated State.Combat.Evading strictly for [0.000, 0.529]
	if (UProtoAbilitySystemComponent* ProtoASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ProtoASC->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_Evading, true);
		bEvadingTagApplied = true;
	}

	if (UWorld* World = GetWorld())
	{
		const float EvadeDurationSec = DurationSec * ProtoADR::DodgeEvadeWindowEndU; // ~0.60835s
		World->GetTimerManager().SetTimer(
			EvadeWindowTimerHandle,
			this,
			&UGA_ProtoDodgeRoll::OnEvadeWindowExpired,
			EvadeDurationSec,
			false);

		World->GetTimerManager().SetTimer(
			DodgeEndTimerHandle,
			this,
			&UGA_ProtoDodgeRoll::OnDodgeDurationFinished,
			DurationSec,
			false);
	}
}

void UGA_ProtoDodgeRoll::OnEvadeWindowExpired()
{
	if (bEvadingTagApplied)
	{
		if (UProtoAbilitySystemComponent* ProtoASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			ProtoASC->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_Evading, false);
		}
		bEvadingTagApplied = false;
	}
}

void UGA_ProtoDodgeRoll::OnDodgeDurationFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_ProtoDodgeRoll::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EvadeWindowTimerHandle);
		World->GetTimerManager().ClearTimer(DodgeEndTimerHandle);
	}

	OnEvadeWindowExpired();

	if (ACharacter* AvatarChar = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
	{
		if (UProtoCharacterMovementComponent* MoveComp = Cast<UProtoCharacterMovementComponent>(AvatarChar->GetCharacterMovement()))
		{
			MoveComp->EndDodgeRoll();
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);

	if (UProtoAbilitySystemComponent* ProtoASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ProtoASC->TryConsumeBufferedInput();
	}
}

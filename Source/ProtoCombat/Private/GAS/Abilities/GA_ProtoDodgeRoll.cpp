// Copyright Proto_00. All Rights Reserved.

#include "GAS/Abilities/GA_ProtoDodgeRoll.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GAS/ProtoAbilitySystemComponent.h"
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

	const float DurationSec = ProtoADR::DodgeDurationSec; // 1.15s
	MoveComp->StartDodgeRoll(DodgeDir, ProtoADR::DodgeDistanceCm, DurationSec);

	// Grant State.Combat.Evading strictly for [0.000, 0.529]
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->AddLooseGameplayTag(ProtoGameplayTags::State_Combat_Evading);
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
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(ProtoGameplayTags::State_Combat_Evading);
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

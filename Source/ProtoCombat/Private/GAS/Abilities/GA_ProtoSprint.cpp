// Copyright Proto_00. All Rights Reserved.

#include "GAS/Abilities/GA_ProtoSprint.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "Movement/ProtoCharacterMovementComponent.h"
#include "ProtoCoreTypes.h"
#include "ProtoGameplayTags.h"
#include "TimerManager.h"

UGA_ProtoSprint::UGA_ProtoSprint()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(ProtoGameplayTags::Ability_Movement_Sprint);
	SetAssetTags(AssetTags);

	ActivationOwnedTags.AddTag(ProtoGameplayTags::State_Combat_Sprinting);
	ActivationBlockedTags.AddTag(ProtoGameplayTags::State_Combat_DodgeRolling);
	ActivationBlockedTags.AddTag(ProtoGameplayTags::State_Combat_HeavyStun);
}

void UGA_ProtoSprint::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ACharacter* AvatarChar = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UProtoCharacterMovementComponent* MoveComp = AvatarChar
		? Cast<UProtoCharacterMovementComponent>(AvatarChar->GetCharacterMovement())
		: nullptr;

	if (!MoveComp)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	MoveComp->SetSprinting(true);
}

void UGA_ProtoSprint::InputReleased(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UGA_ProtoSprint::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (ACharacter* AvatarChar = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
	{
		if (UProtoCharacterMovementComponent* MoveComp = Cast<UProtoCharacterMovementComponent>(AvatarChar->GetCharacterMovement()))
		{
			MoveComp->SetSprinting(false);
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGA_ProtoSprint::NotifyHitWhileSprinting()
{
	if (!IsActive())
	{
		return;
	}

	UProtoAbilitySystemComponent* ProtoASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (ProtoASC && HasAuthority(&CurrentActivationInfo))
	{
		// P1-07 ADR: Hit while sprinting immediately inflicts replicated 3.0s HeavyStun
		ProtoASC->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_HeavyStun, true);
		if (UWorld* World = GetWorld())
		{
			TWeakObjectPtr<UProtoAbilitySystemComponent> WeakASC = ProtoASC;
			FTimerHandle StunTimer;
			World->GetTimerManager().SetTimer(
				StunTimer,
				[WeakASC]()
				{
					if (WeakASC.IsValid())
					{
						WeakASC->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_HeavyStun, false);
					}
				},
				ProtoADR::SprintHitHeavyStunSec,
				false);
		}
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

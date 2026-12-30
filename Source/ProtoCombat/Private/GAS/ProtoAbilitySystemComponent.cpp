// Copyright Proto_00. All Rights Reserved.

#include "GAS/ProtoAbilitySystemComponent.h"
#include "Engine/World.h"
#include "ProtoGameplayTags.h"

UProtoAbilitySystemComponent::UProtoAbilitySystemComponent()
{
	SetIsReplicatedByDefault(true);
}

bool UProtoAbilitySystemComponent::TryActivateOrBufferAbilityByTag(const FGameplayTag& AbilityTag, EProtoCancelPriority Priority)
{
	if (!AbilityTag.IsValid())
	{
		return false;
	}

	// HeavyStun blocks voluntary ability inputs
	if (HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_HeavyStun) && Priority < EProtoCancelPriority::HeavyStun)
	{
		return false;
	}

	FGameplayTagContainer TagContainer;
	TagContainer.AddTag(AbilityTag);

	if (TryActivateAbilitiesByTag(TagContainer))
	{
		ClearBufferedInput();
		return true;
	}

	if (const UWorld* World = GetWorld())
	{
		BufferedInput.AbilityTag = AbilityTag;
		BufferedInput.TimestampSec = World->GetTimeSeconds();
		BufferedInput.Priority = Priority;
		bHasBufferedInput = true;
	}

	return false;
}

bool UProtoAbilitySystemComponent::TryConsumeBufferedInput()
{
	if (!bHasBufferedInput)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		ClearBufferedInput();
		return false;
	}

	const double Elapsed = World->GetTimeSeconds() - BufferedInput.TimestampSec;
	if (Elapsed > ProtoADR::InputBufferWindowSec)
	{
		ClearBufferedInput();
		return false;
	}

	FGameplayTagContainer TagContainer;
	TagContainer.AddTag(BufferedInput.AbilityTag);
	if (TryActivateAbilitiesByTag(TagContainer))
	{
		ClearBufferedInput();
		return true;
	}

	return false;
}

void UProtoAbilitySystemComponent::ClearBufferedInput()
{
	bHasBufferedInput = false;
	BufferedInput = FProtoBufferedAbilityInput();
}

bool UProtoAbilitySystemComponent::CanEvadeDamageCategory(EProtoDamageCategory Category) const
{
	if (!HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Evading))
	{
		return false;
	}

	// ADR Lock: [0.000, 0.529] Dodge Roll evades Strike & Projectile only; GroundAoE/Slam/DoT must be exited physically.
	return Category == EProtoDamageCategory::Strike || Category == EProtoDamageCategory::Projectile;
}

void UProtoAbilitySystemComponent::SetReplicatedStateTag(const FGameplayTag& Tag, bool bEnabled)
{
	if (!Tag.IsValid())
	{
		return;
	}

	if (IsOwnerActorAuthoritative())
	{
		// UE 5.9 native replicated loose tag API: replicates tag & count to all clients
		SetLooseGameplayTagCount(Tag, bEnabled ? 1 : 0, EGameplayTagReplicationState::TagAndCountToAll);
	}
	else
	{
		// Local prediction only on AutonomousProxy; server authoritative replicated tag reconciles state.
		SetLooseGameplayTagCount(Tag, bEnabled ? 1 : 0, EGameplayTagReplicationState::None);
	}
}

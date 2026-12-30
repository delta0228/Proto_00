// Copyright Proto_00. All Rights Reserved.

#include "Character/ProtoPlayerState.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "GAS/ProtoAttributeSet.h"
#include "ProtoCoreTypes.h"

AProtoPlayerState::AProtoPlayerState()
{
	SetNetUpdateFrequency(100.0f);

	AbilitySystemComponent = CreateDefaultSubobject<UProtoAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// ADR Lock (ARCHITECTURE.md Section 2): PlayerState ASC MUST use Mixed replication mode
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet = CreateDefaultSubobject<UProtoAttributeSet>(TEXT("AttributeSet"));
}

UAbilitySystemComponent* AProtoPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AProtoPlayerState::RefreshSpiritFromEquipment()
{
	if (!HasAuthority() || !AttributeSet)
	{
		return;
	}

	const float BonusSpirit = IProtoEquipmentProvider::Execute_GetEquippedSpiritBonus(this);
	const float TotalSpirit = ProtoADR::BaseSpiritPool + FMath::Max(BonusSpirit, 0.0f);
	AttributeSet->SetMaxSpirit(TotalSpirit);
	AttributeSet->SetSpirit(TotalSpirit);
}

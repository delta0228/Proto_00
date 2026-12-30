// Copyright Proto_00. All Rights Reserved.

#include "GAS/ProtoAttributeSet.h"
#include "Boss/ProtoBossCharacter.h"
#include "Character/ProtoEnemyCharacter.h"
#include "Character/ProtoPlayerCharacter.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"
#include "ProtoCoreTypes.h"

UProtoAttributeSet::UProtoAttributeSet()
{
	InitMaxHealth(100.0f);
	InitHealth(100.0f);
	InitMaxEnergyShield(0.0f);
	InitEnergyShield(0.0f);
	InitMaxMana(100.0f);
	InitMana(100.0f);
	InitMaxSpirit(ProtoADR::BaseSpiritPool);
	InitSpirit(ProtoADR::BaseSpiritPool);
	InitMoveSpeed(ProtoADR::BaseMoveSpeedCmPerSec);
	InitAttackSpeed(1.0f);
	InitMaxPoise(100.0f);
	InitPoise(0.0f);
	InitArmour(0.0f);
	InitLightningResist(0.0f);
	InitColdResist(0.0f);
	InitFireResist(0.0f);
	InitChaosResist(0.0f);
	InitCritChance(0.05f);
	InitCritMultiplier(2.0f);
	InitDodgeSpeedBonus(0.0f);
	InitDodgeAddDistM(0.0f);
}

void UProtoAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Public attributes needed by all clients for 40-slot healthbar pool & movement replication
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, MaxHealth, COND_None, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, EnergyShield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, MaxEnergyShield, COND_None, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, Poise, COND_None, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, MaxPoise, COND_None, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, MoveSpeed, COND_None, REPNOTIFY_OnChanged);

	// Owner-only attributes (client HUD, local prediction, stat sheet) — never broadcast to remote observers
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, Mana, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, MaxMana, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, Spirit, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, MaxSpirit, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, AttackSpeed, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, Armour, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, LightningResist, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, ColdResist, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, FireResist, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, ChaosResist, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, CritChance, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, CritMultiplier, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, DodgeSpeedBonus, COND_OwnerOnly, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UProtoAttributeSet, DodgeAddDistM, COND_OwnerOnly, REPNOTIFY_OnChanged);
}

void UProtoAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetEnergyShieldAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxEnergyShield());
	}
	else if (Attribute == GetManaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxMana());
	}
	else if (Attribute == GetSpiritAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxSpirit());
	}
	else if (Attribute == GetMoveSpeedAttribute())
	{
		NewValue = FMath::Max(NewValue, 50.0f);
	}
	else if (Attribute == GetAttackSpeedAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.1f);
	}
	else if (Attribute == GetLightningResistAttribute() || Attribute == GetColdResistAttribute()
		|| Attribute == GetFireResistAttribute() || Attribute == GetChaosResistAttribute())
	{
		NewValue = FMath::Clamp(NewValue, -1.0f, 0.90f);
	}
	else if (Attribute == GetCritChanceAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.05f, 1.0f);
	}
}

void UProtoAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetEnergyShieldAttribute())
	{
		SetEnergyShield(FMath::Clamp(GetEnergyShield(), 0.0f, GetMaxEnergyShield()));
	}
	else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));

		AActor* Avatar = Data.Target.GetAvatarActor();
		if (Avatar && Avatar->HasAuthority())
		{
			if (AProtoBossCharacter* Boss = Cast<AProtoBossCharacter>(Avatar))
			{
				Boss->CheckPhaseTransition();
			}
			if (GetHealth() <= 0.0f)
			{
				if (AProtoPlayerCharacter* Player = Cast<AProtoPlayerCharacter>(Avatar))
				{
					Player->HandleServerDeath();
				}
				else if (AProtoEnemyCharacter* Enemy = Cast<AProtoEnemyCharacter>(Avatar))
				{
					Enemy->HandleServerDeath();
				}
			}
		}
	}
	else if (Data.EvaluatedData.Attribute == GetManaAttribute())
	{
		SetMana(FMath::Clamp(GetMana(), 0.0f, GetMaxMana()));
	}
	else if (Data.EvaluatedData.Attribute == GetSpiritAttribute())
	{
		SetSpirit(FMath::Clamp(GetSpirit(), 0.0f, GetMaxSpirit()));
	}
}

void UProtoAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, Health, OldValue); }
void UProtoAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, MaxHealth, OldValue); }
void UProtoAttributeSet::OnRep_EnergyShield(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, EnergyShield, OldValue); }
void UProtoAttributeSet::OnRep_MaxEnergyShield(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, MaxEnergyShield, OldValue); }
void UProtoAttributeSet::OnRep_Mana(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, Mana, OldValue); }
void UProtoAttributeSet::OnRep_MaxMana(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, MaxMana, OldValue); }
void UProtoAttributeSet::OnRep_Spirit(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, Spirit, OldValue); }
void UProtoAttributeSet::OnRep_MaxSpirit(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, MaxSpirit, OldValue); }
void UProtoAttributeSet::OnRep_MoveSpeed(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, MoveSpeed, OldValue); }
void UProtoAttributeSet::OnRep_AttackSpeed(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, AttackSpeed, OldValue); }
void UProtoAttributeSet::OnRep_Poise(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, Poise, OldValue); }
void UProtoAttributeSet::OnRep_MaxPoise(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, MaxPoise, OldValue); }
void UProtoAttributeSet::OnRep_Armour(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, Armour, OldValue); }
void UProtoAttributeSet::OnRep_LightningResist(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, LightningResist, OldValue); }
void UProtoAttributeSet::OnRep_ColdResist(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, ColdResist, OldValue); }
void UProtoAttributeSet::OnRep_FireResist(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, FireResist, OldValue); }
void UProtoAttributeSet::OnRep_ChaosResist(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, ChaosResist, OldValue); }
void UProtoAttributeSet::OnRep_CritChance(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, CritChance, OldValue); }
void UProtoAttributeSet::OnRep_CritMultiplier(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, CritMultiplier, OldValue); }
void UProtoAttributeSet::OnRep_DodgeSpeedBonus(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, DodgeSpeedBonus, OldValue); }
void UProtoAttributeSet::OnRep_DodgeAddDistM(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UProtoAttributeSet, DodgeAddDistM, OldValue); }

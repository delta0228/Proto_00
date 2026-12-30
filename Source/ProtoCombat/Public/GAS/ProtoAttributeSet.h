// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "ProtoAttributeSet.generated.h"

#define PROTO_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * Replicated GAS AttributeSet for Players (AProtoPlayerState) and Enemies (AProtoEnemyCharacter).
 * Includes Phase 1 core pools (HP, ES, Mana, Spirit=100+gear, MoveSpeed=400, AttackSpeed, Poise).
 */
UCLASS()
class PROTOCOMBAT_API UProtoAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UProtoAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals", ReplicatedUsing = OnRep_Health)
	FGameplayAttributeData Health;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals", ReplicatedUsing = OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals", ReplicatedUsing = OnRep_EnergyShield)
	FGameplayAttributeData EnergyShield;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, EnergyShield)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals", ReplicatedUsing = OnRep_MaxEnergyShield)
	FGameplayAttributeData MaxEnergyShield;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, MaxEnergyShield)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Resources", ReplicatedUsing = OnRep_Mana)
	FGameplayAttributeData Mana;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, Mana)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Resources", ReplicatedUsing = OnRep_MaxMana)
	FGameplayAttributeData MaxMana;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, MaxMana)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Resources", ReplicatedUsing = OnRep_Spirit)
	FGameplayAttributeData Spirit;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, Spirit)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Resources", ReplicatedUsing = OnRep_MaxSpirit)
	FGameplayAttributeData MaxSpirit;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, MaxSpirit)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Movement", ReplicatedUsing = OnRep_MoveSpeed)
	FGameplayAttributeData MoveSpeed;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, MoveSpeed)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Combat", ReplicatedUsing = OnRep_AttackSpeed)
	FGameplayAttributeData AttackSpeed;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, AttackSpeed)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Combat", ReplicatedUsing = OnRep_Poise)
	FGameplayAttributeData Poise;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, Poise)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Combat", ReplicatedUsing = OnRep_MaxPoise)
	FGameplayAttributeData MaxPoise;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, MaxPoise)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Defense", ReplicatedUsing = OnRep_Armour)
	FGameplayAttributeData Armour;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, Armour)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Defense", ReplicatedUsing = OnRep_LightningResist)
	FGameplayAttributeData LightningResist;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, LightningResist)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Defense", ReplicatedUsing = OnRep_ColdResist)
	FGameplayAttributeData ColdResist;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, ColdResist)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Defense", ReplicatedUsing = OnRep_FireResist)
	FGameplayAttributeData FireResist;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, FireResist)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Defense", ReplicatedUsing = OnRep_ChaosResist)
	FGameplayAttributeData ChaosResist;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, ChaosResist)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Combat", ReplicatedUsing = OnRep_CritChance)
	FGameplayAttributeData CritChance;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, CritChance)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Combat", ReplicatedUsing = OnRep_CritMultiplier)
	FGameplayAttributeData CritMultiplier;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, CritMultiplier)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Movement", ReplicatedUsing = OnRep_DodgeSpeedBonus)
	FGameplayAttributeData DodgeSpeedBonus;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, DodgeSpeedBonus)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Movement", ReplicatedUsing = OnRep_DodgeAddDistM)
	FGameplayAttributeData DodgeAddDistM;
	PROTO_ATTRIBUTE_ACCESSORS(UProtoAttributeSet, DodgeAddDistM)

protected:
	UFUNCTION() void OnRep_Health(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_EnergyShield(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxEnergyShield(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Mana(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxMana(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Spirit(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxSpirit(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MoveSpeed(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_AttackSpeed(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Poise(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxPoise(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Armour(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_LightningResist(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_ColdResist(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FireResist(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_ChaosResist(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_CritChance(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_CritMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_DodgeSpeedBonus(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_DodgeAddDistM(const FGameplayAttributeData& OldValue);
};

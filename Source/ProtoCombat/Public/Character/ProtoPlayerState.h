// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "Interfaces/ProtoEquipmentProvider.h"
#include "ProtoPlayerState.generated.h"

class UProtoAbilitySystemComponent;
class UProtoAttributeSet;

/**
 * P1-02 Replicated PlayerState (Server Auth) owning GAS ASC in Mixed replication mode,
 * AttributeSet, and Spirit (100 + gear) via IProtoEquipmentProvider stub.
 */
UCLASS()
class PROTOCOMBAT_API AProtoPlayerState : public APlayerState, public IAbilitySystemInterface, public IProtoEquipmentProvider
{
	GENERATED_BODY()

public:
	AProtoPlayerState();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintCallable, Category = "Proto|GAS")
	UProtoAbilitySystemComponent* GetProtoASC() const { return AbilitySystemComponent; }

	UFUNCTION(BlueprintCallable, Category = "Proto|GAS")
	UProtoAttributeSet* GetAttributeSet() const { return AttributeSet; }

	/** Recalculates MaxSpirit = 100 + EquippedSpiritBonus on server. */
	UFUNCTION(BlueprintCallable, Category = "Proto|GAS")
	void RefreshSpiritFromEquipment();

	// IProtoEquipmentProvider Stub defaults
	virtual float GetEquippedSpiritBonus_Implementation() const override { return StubEquippedSpiritBonus; }
	virtual void GetEquippedStatModifiers_Implementation(TArray<FProtoStatModifier>& OutModifiers) const override { OutModifiers.Reset(); }
	virtual float GetEquippedWeaponBaseAttackTime_Implementation() const override { return 1.0f; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|GAS")
	TObjectPtr<UProtoAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|GAS")
	TObjectPtr<UProtoAttributeSet> AttributeSet;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Equipment")
	float StubEquippedSpiritBonus = 0.0f;
};

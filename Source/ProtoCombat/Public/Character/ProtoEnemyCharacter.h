// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "ProtoEnemyCharacter.generated.h"

class UProtoAbilitySystemComponent;
class UProtoAttributeSet;
class UProtoPoiseComponent;

/**
 * Server-Authoritative Enemy Character (ARCHITECTURE.md Section 2).
 * - Owns GAS ASC in Minimal replication mode
 * - NetCullDistance = 3500 cm (NetCullDistanceSquared = 12,250,000)
 * - Configured as ECC_SmallEnemy (for Phase 1 Dodge Roll Overlap + 250 cm/s push)
 *   and Blocks ECC_EnemyTarget (for Stage 1 aiming lock-on).
 */
UCLASS()
class PROTOCOMBAT_API AProtoEnemyCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AProtoEnemyCharacter();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Enemy")
	bool IsSmallEnemy() const { return bIsSmallEnemy; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	UProtoPoiseComponent* GetPoiseComponent() const { return PoiseComponent; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|GAS")
	TObjectPtr<UProtoAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|GAS")
	TObjectPtr<UProtoAttributeSet> AttributeSet;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Combat")
	TObjectPtr<UProtoPoiseComponent> PoiseComponent;

	/** True for Phase 1 small enemy dummy (ObjectType = ECC_SmallEnemy). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Enemy")
	bool bIsSmallEnemy = true;
};

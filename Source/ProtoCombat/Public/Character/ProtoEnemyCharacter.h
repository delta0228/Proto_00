// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "ProtoCoreTypes.h"
#include "ProtoEnemyCharacter.generated.h"

class UProtoAbilitySystemComponent;
class UProtoAttributeSet;
class UProtoPoiseComponent;
class AProtoProjectile;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProtoEnemyDied, AProtoEnemyCharacter*, DeadEnemy);

/**
 * Server-Authoritative Enemy Character (ARCHITECTURE.md Section 2).
 * - Owns GAS ASC in Minimal replication mode
 * - NetCullDistance = 3500 cm (NetCullDistanceSquared = 12,250,000)
 * - Executes server-authoritative attacks through UGE_ProtoDamage (UProtoDamageExecution)
 * - Handles full server death lifecycle (replicated bIsDead, State.Combat.Dead, collision/movement disable, despawn).
 */
UCLASS()
class PROTOCOMBAT_API AProtoEnemyCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AProtoEnemyCharacter();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Enemy")
	bool IsSmallEnemy() const { return bIsSmallEnemy; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Enemy")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Enemy")
	bool IsActionBlockedByCC() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	UProtoPoiseComponent* GetPoiseComponent() const { return PoiseComponent; }

	/** Server-authoritative melee/ranged attack invoked by AProtoEnemyAIController when holding an attack token. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	virtual bool ExecuteServerBasicAttack(AActor* TargetActor, bool bRangedAttack = false);

	/** Server-authoritative enemy death handler (invoked by UProtoAttributeSet::PostGameplayEffectExecute at HP <= 0). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	virtual void HandleServerDeath();

	UPROPERTY(BlueprintAssignable, Category = "Proto|Combat")
	FOnProtoEnemyDied OnEnemyDied;

protected:
	UFUNCTION()
	void OnRep_IsDead();

	void ApplyDeadVisualAndCollisionState();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|GAS")
	TObjectPtr<UProtoAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|GAS")
	TObjectPtr<UProtoAttributeSet> AttributeSet;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Combat")
	TObjectPtr<UProtoPoiseComponent> PoiseComponent;

	/** True for Phase 1 small enemy dummy (ObjectType = ECC_SmallEnemy). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Enemy")
	bool bIsSmallEnemy = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Combat")
	float BasicAttackDamage = 18.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Combat")
	float BasicAttackPoiseDamage = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Combat")
	float BasicAttackRangeCm = 240.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Combat")
	float DeathDespawnDelaySec = 2.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Combat")
	TSubclassOf<AProtoProjectile> RangedProjectileClass;

	UPROPERTY(ReplicatedUsing = OnRep_IsDead, BlueprintReadOnly, Category = "Proto|Combat")
	bool bIsDead = false;
};

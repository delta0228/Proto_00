// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/ProtoEnemyCharacter.h"
#include "Cinematics/ProtoCutsceneSubsystem.h"
#include "Data/ProtoBossAttackSpec.h"
#include "GameFramework/Actor.h"
#include "ProtoBossCharacter.generated.h"

class UDecalComponent;
class ULevelSequence;
class UStaticMeshComponent;

/**
 * Single Source of Truth Boss Telegraph Actor (EXECUTION_PLAN.md 2.3).
 * Derives its scale, angle, and fill duration strictly 1:1 from UDA_BossAttackSpec / FProtoHitboxSpec,
 * rendering both an outer perimeter ring and a real-time expanding inner fill disc directly inside UE 5.9.
 */
UCLASS()
class PROTOCOMBAT_API AProtoTelegraphActor : public AActor
{
	GENERATED_BODY()

public:
	AProtoTelegraphActor();

	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss|Telegraph")
	void InitializeFromSpec(const UDA_BossAttackSpec* InSpec);

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss|Telegraph")
	float GetNormalizedProgress() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss|Telegraph")
	const FProtoHitboxSpec& GetHitboxSpec() const { return CachedSpec; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss|Telegraph")
	bool IsUnblockable() const { return bUnblockable; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Boss|Telegraph")
	TObjectPtr<UDecalComponent> TelegraphDecal;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Boss|Telegraph")
	TObjectPtr<UStaticMeshComponent> OuterPerimeterMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Boss|Telegraph")
	TObjectPtr<UStaticMeshComponent> InnerFillMesh;

private:
	FProtoHitboxSpec CachedSpec;
	float TotalWindupSec = 1.0f;
	float ElapsedSec = 0.0f;
	bool bUnblockable = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProtoBossPhaseChanged, int32, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProtoBossUnblockableFlash, float, SidechainDuckingDb);

/**
 * Phase 2 Single-Source Boss Character (450 cm scale, 16x16 m Super Tile arena).
 * - Server-authoritative autonomous attack scheduler (Phase 1 & Phase 2 attack pools)
 * - Routes all damage through GAS UGE_ProtoDamage -> UProtoDamageExecution
 * - Poise EntityTier = Boss (Primed 70%, HeavyStun 6.0s, max 3 Freeze/Electrocute consumes)
 * - HP <= 50% triggers Phase 2 transition + live destructible shoulder armor detach.
 */
UCLASS()
class PROTOCOMBAT_API AProtoBossCharacter : public AProtoEnemyCharacter
{
	GENERATED_BODY()

public:
	AProtoBossCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void HandleServerDeath() override;

	/** Selects the next phase-appropriate attack and starts it against TargetActor if off cooldown. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Boss")
	bool TrySelectAndStartBossAttack(AActor* TargetActor);

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss")
	void StartBossAttack(const UDA_BossAttackSpec* AttackSpec);

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss")
	void CheckPhaseTransition();

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss")
	int32 GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss")
	bool IsAttackInProgress() const { return ActiveAttackSpec != nullptr; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss")
	bool IsActiveAttackUnblockable() const { return ActiveAttackSpec != nullptr && ActiveAttackSpec->bIsUnblockable; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Boss")
	bool AreDestructiblePartsDetached() const { return bDestructiblePartsDetached; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Boss")
	TArray<TObjectPtr<UDA_BossAttackSpec>> Phase1Attacks;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Boss")
	TArray<TObjectPtr<UDA_BossAttackSpec>> Phase2Attacks;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Boss")
	TSubclassOf<AProtoTelegraphActor> TelegraphActorClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Boss")
	float BossAggroRangeCm = 2200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Boss")
	float InterAttackCooldownSec = 1.6f;

	/** LevelSequence played once when a player enters Boss encounter range (LS_BossWarden_Encounter). */
	/** Triggers the integrated Morgue Route Boss Confrontation cutscene & unlocks live combat after deduction succeeds. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Boss|Cinematics")
	bool TriggerMorgueBossConfrontation();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Boss|Cinematics")
	TSoftObjectPtr<ULevelSequence> EncounterCutsceneSequence;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Boss|Cinematics")
	bool bEnableEncounterCutscene = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Boss|Cinematics")
	float EncounterTriggerRangeCm = 1350.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Boss|Cinematics")
	FProtoCutscenePlaybackConfig EncounterCutsceneConfig;

	UPROPERTY(BlueprintAssignable, Category = "Proto|Boss")
	FOnProtoBossPhaseChanged OnBossPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Proto|Boss")
	FOnProtoBossUnblockableFlash OnBossUnblockableFlash;

private:
	void OnBossWindupFinished();
	AActor* FindNearestLivePlayer() const;
	const UDA_BossAttackSpec* PickNextAttackSpec();
	void DetachDestructibleShoulderVisuals();

	UPROPERTY(Transient)
	TObjectPtr<const UDA_BossAttackSpec> ActiveAttackSpec;

	UPROPERTY(Transient)
	TObjectPtr<UDA_BossAttackSpec> FallbackAttackSpec;

	UPROPERTY(Transient)
	TObjectPtr<AProtoTelegraphActor> ActiveTelegraph;

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequence> PreloadedEncounterSequence;

	double BeginPlayTimeSec = 0.0;
	bool bEncounterCutsceneTriggered = false;

	FVector LockedAttackOrigin = FVector::ZeroVector;
	FVector LockedAttackForward = FVector::ForwardVector;
	FTimerHandle AttackWindupTimerHandle;

	double NextAllowedAttackTimeSec = 0.0;
	int32 NextAttackCursor = 0;
	int32 CurrentPhase = 1;
	bool bDestructiblePartsDetached = false;
};

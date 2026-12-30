// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "CombatTokenSubsystem.h"
#include "ProtoEnemyAIController.generated.h"

UENUM(BlueprintType)
enum class EProtoEnemyAIState : uint8
{
	Idle,
	Chase,
	OrbitWait,
	Attack,
	Staggered,
	Dead
};

/**
 * Phase 2/3 Swarm AI Controller (ARCHITECTURE.md Section 2 & EXECUTION_PLAN.md 2.3).
 * - Targets nearest live player across Listen Server clients
 * - Requests attack tokens from Server-Only UCombatTokenSubsystem (max 4 melee / 3 ranged)
 * - Executes real GAS-backed basic/boss attacks when holding a token in range, then releases token
 * - Throttles MoveToLocation commands (cooldown + goal hysteresis) to avoid per-tick pathfinding spam
 * - Throttles tick interval to 0.35s when > 2500 cm from nearest player.
 */
UCLASS()
class PROTOAI_API AProtoEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	AProtoEnemyAIController();

	virtual void Tick(float DeltaTime) override;
	virtual void OnUnPossess() override;

	UFUNCTION(BlueprintCallable, Category = "Proto|AI")
	FVector ComputeOrbitMoveTarget(const FVector& TargetLocation, float OrbitSign = 1.0f) const;

	UFUNCTION(BlueprintCallable, Category = "Proto|AI")
	EProtoEnemyAIState GetCurrentAIState() const { return CurrentState; }

	UFUNCTION(BlueprintCallable, Category = "Proto|AI")
	int32 GetIssuedMoveCommandCount() const { return IssuedMoveCommandCount; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	EProtoCombatTokenType PreferredTokenType = EProtoCombatTokenType::Melee;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	bool bIsEliteUnit = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	bool bIsBossUnit = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	float AttackRangeCm = 220.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	float AttackCooldownSec = 1.60f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	float MoveReissueIntervalSec = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	float MoveGoalHysteresisCm = 80.0f;

private:
	void UpdateSignificanceTickRate(float DistToPlayerCm);
	void ReleaseHeldToken(UWorld* World);
	void IssueThrottledMoveTo(const FVector& GoalLocation, float AcceptanceRadius, double NowSec);
	AActor* FindNearestLivePlayer(UWorld* World, const FVector& MyLocation) const;

	EProtoEnemyAIState CurrentState = EProtoEnemyAIState::Idle;
	float OrbitDirectionSign = 1.0f;
	bool bHoldingToken = false;

	double LastAttackTimeSec = -10.0;
	double LastMoveCommandTimeSec = -10.0;
	FVector LastMoveGoal = FVector::ZeroVector;
	int32 IssuedMoveCommandCount = 0;
};

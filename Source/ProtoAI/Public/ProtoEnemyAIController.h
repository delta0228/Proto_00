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
 * - Requests attack tokens from Server-Only UCombatTokenSubsystem (max 4 melee / 3 ranged)
 * - Orbits player at 260..420 cm with RVO separation when waiting for token
 * - Throttles tick interval to 0.25..0.50s when > 2500 cm from player (Significance Manager budget).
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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	EProtoCombatTokenType PreferredTokenType = EProtoCombatTokenType::Melee;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	bool bIsEliteUnit = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	bool bIsBossUnit = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|AI")
	float AttackRangeCm = 220.0f;

private:
	void UpdateSignificanceTickRate(float DistToPlayerCm);

	EProtoEnemyAIState CurrentState = EProtoEnemyAIState::Idle;
	float OrbitDirectionSign = 1.0f;
	bool bHoldingToken = false;
};

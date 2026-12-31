// Copyright Proto_00. All Rights Reserved.

#include "ProtoEnemyAIController.h"
#include "Boss/ProtoBossCharacter.h"
#include "Character/ProtoEnemyCharacter.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/ProtoGameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Navigation/PathFollowingComponent.h"

AProtoEnemyAIController::AProtoEnemyAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	OrbitDirectionSign = FMath::RandBool() ? 1.0f : -1.0f;
}

void AProtoEnemyAIController::ReleaseHeldToken(UWorld* World)
{
	if (!bHoldingToken)
	{
		return;
	}
	if (World)
	{
		if (UCombatTokenSubsystem* TokenSys = World->GetSubsystem<UCombatTokenSubsystem>())
		{
			TokenSys->ReleaseAttackToken(GetPawn());
		}
	}
	bHoldingToken = false;
}

void AProtoEnemyAIController::OnUnPossess()
{
	ReleaseHeldToken(GetWorld());
	Super::OnUnPossess();
}

AActor* AProtoEnemyAIController::FindNearestLivePlayer(UWorld* World, const FVector& MyLocation) const
{
	AActor* Nearest = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<AProtoPlayerCharacter> It(World); It; ++It)
	{
		AProtoPlayerCharacter* Player = *It;
		if (!IsValid(Player) || Player->IsDead())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(MyLocation, Player->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Nearest = Player;
		}
	}
	return Nearest;
}

void AProtoEnemyAIController::IssueThrottledMoveTo(const FVector& GoalLocation, float AcceptanceRadius, double NowSec)
{
	const UPathFollowingComponent* PFC = GetPathFollowingComponent();
	const bool bAlreadyMoving = PFC && (PFC->GetStatus() == EPathFollowingStatus::Moving);
	const bool bGoalShifted = FVector::DistSquared2D(GoalLocation, LastMoveGoal) >= FMath::Square(MoveGoalHysteresisCm);
	const bool bCooldownReady = (NowSec - LastMoveCommandTimeSec) >= static_cast<double>(MoveReissueIntervalSec);

	// Prevent per-tick MoveToLocation pathfinding spam when orbiting or chasing
	if (!bAlreadyMoving || (bCooldownReady && bGoalShifted))
	{
		LastMoveGoal = GoalLocation;
		LastMoveCommandTimeSec = NowSec;
		++IssuedMoveCommandCount;
		MoveToLocation(GoalLocation, AcceptanceRadius);
	}
}

void AProtoEnemyAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	APawn* ControlledPawn = GetPawn();
	UWorld* World = GetWorld();
	if (!ControlledPawn || !World || !HasAuthority())
	{
		return;
	}

	// Freeze all enemy AI movement & token requests during Boss Encounter Cutscene OR Morgue Investigation Hold
	if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
	{
		if (GS->IsBossIntroCutsceneActive() || GS->IsMorgueInvestigationHoldActive())
		{
			CurrentState = EProtoEnemyAIState::Idle;
			StopMovement();
			ReleaseHeldToken(World);
			return;
		}
	}

	AProtoEnemyCharacter* EnemyChar = Cast<AProtoEnemyCharacter>(ControlledPawn);
	if (EnemyChar && EnemyChar->IsDead())
	{
		CurrentState = EProtoEnemyAIState::Dead;
		StopMovement();
		ReleaseHeldToken(World);
		return;
	}

	if (EnemyChar && EnemyChar->IsActionBlockedByCC())
	{
		CurrentState = EProtoEnemyAIState::Staggered;
		StopMovement();
		ReleaseHeldToken(World);
		return;
	}

	AActor* TargetPlayer = FindNearestLivePlayer(World, ControlledPawn->GetActorLocation());
	if (!TargetPlayer)
	{
		CurrentState = EProtoEnemyAIState::Idle;
		ReleaseHeldToken(World);
		return;
	}

	const double NowSec = World->GetTimeSeconds();
	const FVector TargetLoc = TargetPlayer->GetActorLocation();
	const float DistToPlayer = FVector::Dist2D(ControlledPawn->GetActorLocation(), TargetLoc);
	UpdateSignificanceTickRate(DistToPlayer);

	// Keep distant corridor bays idle until the player approaches within tactical aggro radius (1350 cm)
	const float AggroRadiusCm = bIsBossUnit ? 2200.0f : 1350.0f;
	if (DistToPlayer > AggroRadiusCm)
	{
		CurrentState = EProtoEnemyAIState::Idle;
		ReleaseHeldToken(World);
		return;
	}

	// Bosses are token-exempt and delegate attack selection to AProtoBossCharacter
	if (AProtoBossCharacter* BossChar = Cast<AProtoBossCharacter>(EnemyChar))
	{
		bIsBossUnit = true;
		if (BossChar->IsAttackInProgress())
		{
			CurrentState = EProtoEnemyAIState::Attack;
			StopMovement();
			return;
		}
		if (DistToPlayer > AttackRangeCm * 1.8f)
		{
			CurrentState = EProtoEnemyAIState::Chase;
			IssueThrottledMoveTo(TargetLoc, AttackRangeCm * 1.4f, NowSec);
		}
		else
		{
			CurrentState = EProtoEnemyAIState::Attack;
			StopMovement();
			BossChar->TrySelectAndStartBossAttack(TargetPlayer);
		}
		return;
	}

	if (DistToPlayer > UCombatTokenSubsystem::OrbitMaxRadiusCm)
	{
		CurrentState = EProtoEnemyAIState::Chase;
		ReleaseHeldToken(World);
		IssueThrottledMoveTo(TargetLoc, UCombatTokenSubsystem::OrbitMinRadiusCm * 0.9f, NowSec);
		return;
	}

	UCombatTokenSubsystem* TokenSys = World->GetSubsystem<UCombatTokenSubsystem>();
	const bool bCanAttackNow = (NowSec - LastAttackTimeSec) >= static_cast<double>(AttackCooldownSec);

	if (bCanAttackNow && TokenSys && TokenSys->RequestAttackToken(ControlledPawn, PreferredTokenType, bIsEliteUnit, bIsBossUnit))
	{
		bHoldingToken = true;
		CurrentState = EProtoEnemyAIState::Attack;

		const float EffectiveRange = (PreferredTokenType == EProtoCombatTokenType::Ranged)
			? FMath::Max(AttackRangeCm, 380.0f)
			: AttackRangeCm;

		if (DistToPlayer > EffectiveRange)
		{
			IssueThrottledMoveTo(TargetLoc, EffectiveRange * 0.85f, NowSec);
		}
		else
		{
			StopMovement();
			if (EnemyChar && EnemyChar->ExecuteServerBasicAttack(TargetPlayer, PreferredTokenType == EProtoCombatTokenType::Ranged))
			{
				LastAttackTimeSec = NowSec;
				// Release attack token immediately after delivering the attack so orbiting allies can rotate in
				ReleaseHeldToken(World);
			}
		}
	}
	else
	{
		ReleaseHeldToken(World);
		CurrentState = EProtoEnemyAIState::OrbitWait;
		const FVector OrbitDest = ComputeOrbitMoveTarget(TargetLoc, OrbitDirectionSign);
		IssueThrottledMoveTo(OrbitDest, 45.0f, NowSec);
	}
}

FVector AProtoEnemyAIController::ComputeOrbitMoveTarget(const FVector& TargetLocation, float OrbitSign) const
{
	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return TargetLocation;
	}

	FVector ToSelf = ControlledPawn->GetActorLocation() - TargetLocation;
	ToSelf.Z = 0.0;
	if (!ToSelf.Normalize())
	{
		ToSelf = FVector::ForwardVector;
	}

	const FVector Tangent(-ToSelf.Y * OrbitSign, ToSelf.X * OrbitSign, 0.0);
	const float DesiredRadius = 0.5f * (UCombatTokenSubsystem::OrbitMinRadiusCm + UCombatTokenSubsystem::OrbitMaxRadiusCm); // 340 cm
	const FVector RadialTarget = TargetLocation + ToSelf * DesiredRadius;
	return RadialTarget + Tangent * 140.0f;
}

void AProtoEnemyAIController::UpdateSignificanceTickRate(float DistToPlayerCm)
{
	// ADR Lock: > 2500 cm slows AI tick to 0.25..0.50s
	if (DistToPlayerCm > UCombatTokenSubsystem::SignificanceSlowdownDistCm)
	{
		SetActorTickInterval(0.35f);
	}
	else
	{
		SetActorTickInterval(0.05f);
	}
}

// Copyright Proto_00. All Rights Reserved.

#include "ProtoEnemyAIController.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

AProtoEnemyAIController::AProtoEnemyAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	OrbitDirectionSign = FMath::RandBool() ? 1.0f : -1.0f;
}

void AProtoEnemyAIController::OnUnPossess()
{
	if (bHoldingToken)
	{
		if (UWorld* World = GetWorld())
		{
			if (UCombatTokenSubsystem* TokenSys = World->GetSubsystem<UCombatTokenSubsystem>())
			{
				TokenSys->ReleaseAttackToken(GetPawn());
			}
		}
		bHoldingToken = false;
	}
	Super::OnUnPossess();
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

	const APlayerController* FirstPC = World->GetFirstPlayerController();
	const APawn* PlayerPawn = FirstPC ? FirstPC->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		CurrentState = EProtoEnemyAIState::Idle;
		return;
	}

	const float DistToPlayer = FVector::Dist2D(ControlledPawn->GetActorLocation(), PlayerPawn->GetActorLocation());
	UpdateSignificanceTickRate(DistToPlayer);

	if (DistToPlayer > UCombatTokenSubsystem::SignificanceSlowdownDistCm * 1.4f)
	{
		CurrentState = EProtoEnemyAIState::Idle;
		return;
	}

	UCombatTokenSubsystem* TokenSys = World->GetSubsystem<UCombatTokenSubsystem>();
	if (DistToPlayer > UCombatTokenSubsystem::OrbitMaxRadiusCm)
	{
		CurrentState = EProtoEnemyAIState::Chase;
		MoveToLocation(PlayerPawn->GetActorLocation(), UCombatTokenSubsystem::OrbitMinRadiusCm * 0.9f);
		return;
	}

	if (TokenSys && TokenSys->RequestAttackToken(ControlledPawn, PreferredTokenType, bIsEliteUnit, bIsBossUnit))
	{
		bHoldingToken = true;
		CurrentState = EProtoEnemyAIState::Attack;
		if (DistToPlayer > AttackRangeCm)
		{
			MoveToLocation(PlayerPawn->GetActorLocation(), AttackRangeCm * 0.85f);
		}
	}
	else
	{
		bHoldingToken = false;
		CurrentState = EProtoEnemyAIState::OrbitWait;
		const FVector OrbitDest = ComputeOrbitMoveTarget(PlayerPawn->GetActorLocation(), OrbitDirectionSign);
		MoveToLocation(OrbitDest, 40.0f);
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
	// ADR Lock: Significance Manager > 2500 cm slows AI tick to 0.25..0.50s
	if (DistToPlayerCm > UCombatTokenSubsystem::SignificanceSlowdownDistCm)
	{
		SetActorTickInterval(0.35f);
	}
	else
	{
		SetActorTickInterval(0.05f);
	}
}

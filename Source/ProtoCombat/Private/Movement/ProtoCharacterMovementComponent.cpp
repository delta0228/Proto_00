// Copyright Proto_00. All Rights Reserved.

#include "Movement/ProtoCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

FRootMotionSource_ProtoDodgeRoll::FRootMotionSource_ProtoDodgeRoll()
{
	Priority = 100;
	AccumulateMode = ERootMotionAccumulateMode::Override;
	Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
}

float FRootMotionSource_ProtoDodgeRoll::EvaluateSpeedMultiplier(float NormalizedU)
{
	const float U = FMath::Clamp(NormalizedU, 0.0f, 1.0f);
	if (U <= ProtoADR::DodgeFastEndU)
	{
		return ProtoADR::DodgeFastSpeedMultiplier; // 1.65x -> 660 cm/s
	}
	if (U >= ProtoADR::DodgeSlowStartU)
	{
		return ProtoADR::DodgeSlowSpeedMultiplier; // 0.35x -> 140 cm/s
	}

	const float Alpha = (U - ProtoADR::DodgeFastEndU) / (ProtoADR::DodgeSlowStartU - ProtoADR::DodgeFastEndU);
	return FMath::Lerp(ProtoADR::DodgeFastSpeedMultiplier, ProtoADR::DodgeSlowSpeedMultiplier, Alpha);
}

FRootMotionSource* FRootMotionSource_ProtoDodgeRoll::Clone() const
{
	return new FRootMotionSource_ProtoDodgeRoll(*this);
}

bool FRootMotionSource_ProtoDodgeRoll::Matches(const FRootMotionSource* Other) const
{
	if (!FRootMotionSource::Matches(Other))
	{
		return false;
	}

	const FRootMotionSource_ProtoDodgeRoll* OtherDodge = static_cast<const FRootMotionSource_ProtoDodgeRoll*>(Other);
	return Direction.Equals(OtherDodge->Direction, 0.01f)
		&& FMath::IsNearlyEqual(AverageSpeedCmPerSec, OtherDodge->AverageSpeedCmPerSec, 1.0f);
}

bool FRootMotionSource_ProtoDodgeRoll::MatchesAndHasSameState(const FRootMotionSource* Other) const
{
	return FRootMotionSource::MatchesAndHasSameState(Other) && Matches(Other);
}

bool FRootMotionSource_ProtoDodgeRoll::UpdateStateFrom(const FRootMotionSource* SourceToTakeStateFrom, bool bMarkForSimulatedCatchup)
{
	if (!FRootMotionSource::UpdateStateFrom(SourceToTakeStateFrom, bMarkForSimulatedCatchup))
	{
		return false;
	}

	const FRootMotionSource_ProtoDodgeRoll* OtherDodge = static_cast<const FRootMotionSource_ProtoDodgeRoll*>(SourceToTakeStateFrom);
	Direction = OtherDodge->Direction;
	AverageSpeedCmPerSec = OtherDodge->AverageSpeedCmPerSec;
	return true;
}

void FRootMotionSource_ProtoDodgeRoll::PrepareRootMotion(
	float SimulationTime,
	float MovementTickTime,
	const ACharacter& Character,
	const UCharacterMovementComponent& MoveComponent)
{
	RootMotionParams.Clear();

	const float SafeDuration = FMath::Max(Duration, KINDA_SMALL_NUMBER);
	const float MidTime = FMath::Clamp(GetTime() + 0.5f * SimulationTime, 0.0f, SafeDuration);
	const float NormalizedU = MidTime / SafeDuration;

	const float Multiplier = EvaluateSpeedMultiplier(NormalizedU);
	const FVector HorizontalDir = FVector(Direction.X, Direction.Y, 0.0).GetSafeNormal();
	const FVector TargetVelocity = HorizontalDir * (AverageSpeedCmPerSec * Multiplier);

	FTransform NewTransform(TargetVelocity);
	RootMotionParams.Set(NewTransform);

	SetTime(GetTime() + SimulationTime);
}

bool FRootMotionSource_ProtoDodgeRoll::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	if (!FRootMotionSource::NetSerialize(Ar, Map, bOutSuccess))
	{
		return false;
	}

	Ar << Direction;
	Ar << AverageSpeedCmPerSec;
	bOutSuccess = true;
	return true;
}

UScriptStruct* FRootMotionSource_ProtoDodgeRoll::GetScriptStruct() const
{
	return FRootMotionSource_ProtoDodgeRoll::StaticStruct();
}

FString FRootMotionSource_ProtoDodgeRoll::ToSimpleString() const
{
	return FString::Printf(TEXT("[ID:%u] FRootMotionSource_ProtoDodgeRoll (%s)"), LocalID, *InstanceName.ToString());
}

// ============================================================================
// UProtoCharacterMovementComponent
// ============================================================================

UProtoCharacterMovementComponent::UProtoCharacterMovementComponent()
{
	bWantsToSprint = false;
	bIsDodgeRolling = false;

	MaxWalkSpeed = ProtoADR::BaseMoveSpeedCmPerSec; // 400 cm/s
	bOrientRotationToMovement = false;
	bUseControllerDesiredRotation = false;
	bRequestedMoveUseAcceleration = true;
	MaxAcceleration = 4096.0f;
	BrakingDecelerationWalking = 4096.0f;
	GroundFriction = 12.0f;
	MaxStepHeight = 45.0f;
	SetWalkableFloorAngle(46.0f);
}

float UProtoCharacterMovementComponent::GetMaxSpeed() const
{
	const float BaseSpeed = Super::GetMaxSpeed();
	if (bWantsToSprint && !bIsDodgeRolling && MovementMode == MOVE_Walking)
	{
		return BaseSpeed * ProtoADR::SprintSpeedMultiplier; // 600 cm/s (+50%)
	}
	return BaseSpeed;
}

void UProtoCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

FNetworkPredictionData_Client* UProtoCharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UProtoCharacterMovementComponent* MutableThis = const_cast<UProtoCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_Proto(*this);
	}
	return ClientPredictionData;
}

void UProtoCharacterMovementComponent::PhysWalking(float deltaTime, int32 Iterations)
{
	Super::PhysWalking(deltaTime, Iterations);

	if (bIsDodgeRolling)
	{
		PushOverlappingSmallEnemies(deltaTime);
	}
}

uint16 UProtoCharacterMovementComponent::StartDodgeRoll(const FVector& WorldDirection, float DistanceCm, float DurationSec)
{
	if (!CharacterOwner)
	{
		return static_cast<uint16>(ERootMotionSourceID::Invalid);
	}

	bIsDodgeRolling = true;
	bWantsToSprint = false;

	ActiveDodgeDirection = FVector(WorldDirection.X, WorldDirection.Y, 0.0).GetSafeNormal();
	if (ActiveDodgeDirection.IsNearlyZero())
	{
		ActiveDodgeDirection = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
	}

	// P1-06 ADR: Maintain WorldStatic 38 cm Block; switch ECC_SmallEnemy to Overlap only
	if (UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		Capsule->SetCollisionResponseToChannel(PROTO_ECC_SmallEnemy, ECR_Overlap);
	}

	TSharedPtr<FRootMotionSource_ProtoDodgeRoll> DodgeSource = MakeShared<FRootMotionSource_ProtoDodgeRoll>();
	DodgeSource->InstanceName = FName(TEXT("ProtoDodgeRoll"));
	DodgeSource->Duration = FMath::Max(DurationSec, 0.05f);
	DodgeSource->Direction = ActiveDodgeDirection;
	DodgeSource->AverageSpeedCmPerSec = DistanceCm / DodgeSource->Duration; // 460 / 1.15 = 400 cm/s

	ActiveDodgeRootMotionId = ApplyRootMotionSource(DodgeSource);
	return ActiveDodgeRootMotionId;
}

void UProtoCharacterMovementComponent::EndDodgeRoll()
{
	if (!bIsDodgeRolling)
	{
		return;
	}

	if (ActiveDodgeRootMotionId != static_cast<uint16>(ERootMotionSourceID::Invalid))
	{
		RemoveRootMotionSourceByID(ActiveDodgeRootMotionId);
		ActiveDodgeRootMotionId = static_cast<uint16>(ERootMotionSourceID::Invalid);
	}

	// Execute 40 cm depenetration check BEFORE restoring ECC_SmallEnemy Block
	ResolveSmallEnemyDepenetration();

	if (CharacterOwner)
	{
		if (UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent())
		{
			Capsule->SetCollisionResponseToChannel(PROTO_ECC_SmallEnemy, ECR_Block);
		}
	}

	bIsDodgeRolling = false;
}

void UProtoCharacterMovementComponent::SetSprinting(bool bInSprinting)
{
	bWantsToSprint = bInSprinting && !bIsDodgeRolling;
}

void UProtoCharacterMovementComponent::PushOverlappingSmallEnemies(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || !CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return;
	}

	const FVector OwnerLoc = CharacterOwner->GetActorLocation();
	const FCollisionShape QueryCapsule = FCollisionShape::MakeCapsule(
		ProtoADR::PlayerCapsuleRadiusCm + 12.0f,
		ProtoADR::PlayerCapsuleHalfHeightCm);

	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(PROTO_ECC_SmallEnemy);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ProtoDodgeSmallEnemyPush), false, CharacterOwner);
	if (!World->OverlapMultiByObjectType(Overlaps, OwnerLoc, FQuat::Identity, ObjParams, QueryCapsule, QueryParams))
	{
		return;
	}

	const FVector RightPerp = FVector(-ActiveDodgeDirection.Y, ActiveDodgeDirection.X, 0.0).GetSafeNormal();
	const float PushDistance = ProtoADR::DodgeSmallEnemyPushSpeedCmPerSec * DeltaTime; // 250 cm/s

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* EnemyActor = Overlap.GetActor();
		if (!IsValid(EnemyActor) || EnemyActor == CharacterOwner)
		{
			continue;
		}

		const FVector ToEnemy = (EnemyActor->GetActorLocation() - OwnerLoc);
		const float SideSign = (FVector::DotProduct(ToEnemy, RightPerp) >= 0.0) ? 1.0f : -1.0f;
		const FVector PushDelta = RightPerp * (SideSign * PushDistance);
		EnemyActor->AddActorWorldOffset(PushDelta, true);
	}
}

void UProtoCharacterMovementComponent::ResolveSmallEnemyDepenetration()
{
	UWorld* World = GetWorld();
	if (!World || !CharacterOwner)
	{
		return;
	}

	const FVector CurrentLoc = CharacterOwner->GetActorLocation();
	const FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(
		ProtoADR::PlayerCapsuleRadiusCm,
		ProtoADR::PlayerCapsuleHalfHeightCm);

	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(PROTO_ECC_SmallEnemy);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ProtoDodgeDepenetration), false, CharacterOwner);

	TArray<FOverlapResult> Overlaps;
	if (!World->OverlapMultiByObjectType(Overlaps, CurrentLoc, FQuat::Identity, ObjParams, CapsuleShape, QueryParams))
	{
		return;
	}

	FVector EscapeAccum = FVector::ZeroVector;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (const AActor* Enemy = Overlap.GetActor())
		{
			FVector Away = (CurrentLoc - Enemy->GetActorLocation());
			Away.Z = 0.0;
			EscapeAccum += Away.GetSafeNormal();
		}
	}

	if (EscapeAccum.IsNearlyZero())
	{
		EscapeAccum = ActiveDodgeDirection;
	}

	const FVector EscapeOffset = EscapeAccum.GetSafeNormal() * ProtoADR::DodgeDepenetrationDistanceCm; // 40 cm
	FHitResult SweepHit;
	SafeMoveUpdatedComponent(EscapeOffset, UpdatedComponent->GetComponentQuat(), true, SweepHit);
}

// ============================================================================
// Network Prediction SavedMove Boilerplate
// ============================================================================

void UProtoCharacterMovementComponent::FSavedMove_Proto::Clear()
{
	Super::Clear();
	bSavedWantsToSprint = false;
}

uint8 UProtoCharacterMovementComponent::FSavedMove_Proto::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();
	if (bSavedWantsToSprint)
	{
		Result |= FLAG_Custom_0;
	}
	return Result;
}

bool UProtoCharacterMovementComponent::FSavedMove_Proto::CanCombineWith(
	const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_Proto* NewProtoMove = static_cast<const FSavedMove_Proto*>(NewMove.Get());
	if (bSavedWantsToSprint != NewProtoMove->bSavedWantsToSprint)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void UProtoCharacterMovementComponent::FSavedMove_Proto::SetMoveFor(
	ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UProtoCharacterMovementComponent* MoveComp = Cast<UProtoCharacterMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedWantsToSprint = MoveComp->bWantsToSprint;
	}
}

void UProtoCharacterMovementComponent::FSavedMove_Proto::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UProtoCharacterMovementComponent* MoveComp = Cast<UProtoCharacterMovementComponent>(C->GetCharacterMovement()))
	{
		MoveComp->bWantsToSprint = bSavedWantsToSprint;
	}
}

UProtoCharacterMovementComponent::FNetworkPredictionData_Client_Proto::FNetworkPredictionData_Client_Proto(
	const UCharacterMovementComponent& ClientMovement)
	: Super(ClientMovement)
{
}

FSavedMovePtr UProtoCharacterMovementComponent::FNetworkPredictionData_Client_Proto::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_Proto());
}

// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "ProtoCoreTypes.h"
#include "ProtoCharacterMovementComponent.generated.h"

/**
 * Deterministic networked Root Motion Source for Phase 1 Asymmetric Dodge Roll (P1-06).
 *
 * Velocity profile over normalized time u in [0, 1] (for D=4.6m, T=1.15s, Avg=400 cm/s):
 * - u in [0.00, 0.35]: 1.65x (660 cm/s)
 * - u in (0.35, 0.65): linear deceleration from 1.65x to 0.35x
 * - u in [0.65, 1.00]: 0.35x (140 cm/s)
 * Integral = 460.0 cm exactly while preserving WorldStatic 38 cm wall sliding.
 */
USTRUCT()
struct PROTOCOMBAT_API FRootMotionSource_ProtoDodgeRoll : public FRootMotionSource
{
	GENERATED_BODY()

	FRootMotionSource_ProtoDodgeRoll();
	virtual ~FRootMotionSource_ProtoDodgeRoll() override {}

	UPROPERTY()
	FVector Direction = FVector::ForwardVector;

	UPROPERTY()
	float AverageSpeedCmPerSec = ProtoADR::BaseMoveSpeedCmPerSec;

	/** Pure analytical speed multiplier matching SSOT ADR curve. */
	static float EvaluateSpeedMultiplier(float NormalizedU);

	virtual FRootMotionSource* Clone() const override;
	virtual bool Matches(const FRootMotionSource* Other) const override;
	virtual bool MatchesAndHasSameState(const FRootMotionSource* Other) const override;
	virtual bool UpdateStateFrom(const FRootMotionSource* SourceToTakeStateFrom, bool bMarkForSimulatedCatchup = false) override;
	virtual void PrepareRootMotion(
		float SimulationTime,
		float MovementTickTime,
		const ACharacter& Character,
		const UCharacterMovementComponent& MoveComponent) override;
	virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;
	virtual UScriptStruct* GetScriptStruct() const override;
	virtual FString ToSimpleString() const override;
};

template<>
struct TStructOpsTypeTraits<FRootMotionSource_ProtoDodgeRoll> : public TStructOpsTypeTraitsBase2<FRootMotionSource_ProtoDodgeRoll>
{
	enum
	{
		WithNetSerializer = true,
		WithCopy = true
	};
};

/**
 * Custom networked CharacterMovementComponent for Proto_00 (P1-06 & P1-07).
 * Handles client-predicted Sprint (600 cm/s), Asymmetric Dodge Roll, ECC_SmallEnemy
 * Overlap + 250 cm/s perpendicular push, and pre-end 40 cm capsule Depenetration.
 */
UCLASS()
class PROTOCOMBAT_API UProtoCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UProtoCharacterMovementComponent();

	virtual float GetMaxSpeed() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void PhysWalking(float deltaTime, int32 Iterations) override;

	/** Starts asymmetric Dodge Roll with deterministic networked root motion. */
	uint16 StartDodgeRoll(const FVector& WorldDirection, float DistanceCm = ProtoADR::DodgeDistanceCm, float DurationSec = ProtoADR::DodgeDurationSec);

	/** Finishes Dodge Roll: executes 40 cm depenetration sweep, then restores ECC_SmallEnemy Block. */
	void EndDodgeRoll();

	void SetSprinting(bool bInSprinting);
	bool IsSprinting() const { return bWantsToSprint; }
	bool IsDodgeRolling() const { return bIsDodgeRolling; }

protected:
	void PushOverlappingSmallEnemies(float DeltaTime);
	void ResolveSmallEnemyDepenetration();

	uint8 bWantsToSprint : 1;
	uint8 bIsDodgeRolling : 1;

	FVector ActiveDodgeDirection = FVector::ForwardVector;
	uint16 ActiveDodgeRootMotionId = static_cast<uint16>(ERootMotionSourceID::Invalid);

	class FSavedMove_Proto : public FSavedMove_Character
	{
	public:
		typedef FSavedMove_Character Super;

		uint8 bSavedWantsToSprint : 1;

		virtual void Clear() override;
		virtual uint8 GetCompressedFlags() const override;
		virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
		virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, class FNetworkPredictionData_Client_Character& ClientData) override;
		virtual void PrepMoveFor(ACharacter* C) override;
	};

	class FNetworkPredictionData_Client_Proto : public FNetworkPredictionData_Client_Character
	{
	public:
		typedef FNetworkPredictionData_Client_Character Super;
		explicit FNetworkPredictionData_Client_Proto(const UCharacterMovementComponent& ClientMovement);
		virtual FSavedMovePtr AllocateNewMove() override;
	};
};

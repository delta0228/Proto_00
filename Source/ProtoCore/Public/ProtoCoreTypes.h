// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "ProtoCoreTypes.generated.h"

// P1-05 Custom Collision Channels (matches Config/DefaultEngine.ini 1:1)
#define PROTO_ECC_AimGround       ECC_GameTraceChannel1
#define PROTO_ECC_EnemyTarget     ECC_GameTraceChannel2
#define PROTO_ECC_CameraOcclusion ECC_GameTraceChannel3
#define PROTO_ECC_SmallEnemy      ECC_GameTraceChannel4
#define PROTO_ECC_BossHitbox      ECC_GameTraceChannel5

/**
 * Single-Source ADR Constants (docs/RULES.md & docs/MASTER_SPEC.md).
 * Do not modify without explicit PD ADR approval.
 */
namespace ProtoADR
{
	// World Metric & Player Scale
	inline constexpr float PlayerHeightCm = 180.0f;
	inline constexpr float PlayerCapsuleRadiusCm = 38.0f;
	inline constexpr float PlayerCapsuleHalfHeightCm = 90.0f;
	inline constexpr float BaseMoveSpeedCmPerSec = 400.0f;
	inline constexpr float TileSizeCm = 400.0f;
	inline constexpr float ExteriorWallThicknessCm = 50.0f;
	inline constexpr float FloorSkirtCm = 25.0f;
	inline constexpr float SouthWallRailHeightCm = 150.0f;

	// Fixed Isometric Camera Rig (8-9 head anime scale ~10.6% height, telephoto FOV 45 deg)
	inline constexpr float CameraPitchDeg = -52.0f;
	inline constexpr float CameraYawDeg = 45.0f;
	inline constexpr float CameraFovHorizontalDeg = 45.0f;
	inline constexpr float CameraArmLengthCm = 2250.0f;
	inline constexpr float CameraLagSpeed = 12.0f;
	inline constexpr float CameraLagMaxDistCm = 120.0f;
	inline const FVector CameraTargetOffsetCm = FVector(-71.0, -71.0, 0.0);
	inline constexpr float MaxAllowedAspectRatio = 21.0f / 9.0f;

	// Occlusion
	inline constexpr float OcclusionTraceIntervalSec = 0.05f;
	inline constexpr float OcclusionTraceRadiusCm = 70.0f;
	inline constexpr float OcclusionSphereMaskRadiusCm = 140.0f;

	// 3-Stage Elevation Aiming
	inline constexpr float AimChestOffsetCm = 115.0f;
	inline constexpr float AimGroundClampDeltaCm = 250.0f;

	// Asymmetric Dodge Roll & Sprint
	inline constexpr float DodgeDistanceCm = 460.0f;
	inline constexpr float DodgeDurationSec = 1.15f;
	inline constexpr float DodgeFastSpeedMultiplier = 1.65f;  // 660 cm/s on u in [0.00, 0.35]
	inline constexpr float DodgeSlowSpeedMultiplier = 0.35f;  // 140 cm/s on u in [0.65, 1.00]
	inline constexpr float DodgeFastEndU = 0.35f;
	inline constexpr float DodgeSlowStartU = 0.65f;
	inline constexpr float DodgeEvadeWindowEndU = 0.529f;     // [0.000, 0.529] Strike/Projectile evade
	inline constexpr float DodgeSmallEnemyPushSpeedCmPerSec = 250.0f;
	inline constexpr float DodgeDepenetrationDistanceCm = 40.0f;

	inline constexpr float SprintHoldThresholdSec = 0.30f;
	inline constexpr float SprintSpeedMultiplier = 1.50f;     // 600 cm/s
	inline constexpr float SprintHitHeavyStunSec = 3.0f;

	// Combat Timing, Network, Audio, UI
	inline constexpr float InputBufferWindowSec = 0.20f;
	inline constexpr float BaseSpiritPool = 100.0f;
	inline constexpr float EnemyNetCullDistanceCm = 3500.0f;
	inline constexpr float EnemyNetCullDistanceSquared = EnemyNetCullDistanceCm * EnemyNetCullDistanceCm;
	inline constexpr int32 MaxHealthBarPoolSlots = 40;
	inline constexpr int32 SoundConcurrencyCap = 3;
	inline constexpr float BossUnblockableDuckingDb = -8.0f;
}

/** 1:1 with data/schemas/hitbox_spec.schema.json -> EProtoHitboxShape */
UENUM(BlueprintType)
enum class EProtoHitboxShape : uint8
{
	Circle    UMETA(DisplayName = "Circle"),
	Cone      UMETA(DisplayName = "Cone"),
	LineBox   UMETA(DisplayName = "LineBox"),
	DonutRing UMETA(DisplayName = "DonutRing")
};

/** 1:1 with data/schemas/hitbox_spec.schema.json -> EProtoDamageCategory */
UENUM(BlueprintType)
enum class EProtoDamageCategory : uint8
{
	Strike     UMETA(DisplayName = "Strike"),
	Projectile UMETA(DisplayName = "Projectile"),
	GroundAoE  UMETA(DisplayName = "GroundAoE"),
	Slam       UMETA(DisplayName = "Slam"),
	DoT        UMETA(DisplayName = "DoT")
};

/** 1:1 with data/schemas/hitbox_spec.schema.json -> EProtoTargetingPlane */
UENUM(BlueprintType)
enum class EProtoTargetingPlane : uint8
{
	CursorPlane UMETA(DisplayName = "CursorPlane"),
	GroundPlane UMETA(DisplayName = "GroundPlane")
};

/** 1:1 with data/schemas/skill_data_asset.schema.json -> DamageType */
UENUM(BlueprintType)
enum class EProtoDamageType : uint8
{
	Physical  UMETA(DisplayName = "Physical"),
	Lightning UMETA(DisplayName = "Lightning"),
	Cold      UMETA(DisplayName = "Cold"),
	Fire      UMETA(DisplayName = "Fire"),
	Chaos     UMETA(DisplayName = "Chaos")
};

/** 1:1 with data/schemas/skill_data_asset.schema.json -> FProtoStatModifier.Operation */
UENUM(BlueprintType)
enum class EProtoStatModOp : uint8
{
	Base       UMETA(DisplayName = "Base"),
	Flat       UMETA(DisplayName = "Flat"),
	Conversion UMETA(DisplayName = "Conversion"),
	Increased  UMETA(DisplayName = "Increased"),
	More       UMETA(DisplayName = "More")
};

/** Higher numeric value cancels lower priority actions: HeavyStun > DodgeRoll > Guard/Parry > Combo > Move */
UENUM(BlueprintType)
enum class EProtoCancelPriority : uint8
{
	Move       = 0,
	Combo      = 1,
	GuardParry = 2,
	DodgeRoll  = 3,
	HeavyStun  = 4
};

/**
 * 1:1 contract matching data/schemas/hitbox_spec.schema.json -> FProtoHitboxSpec.
 * Single Source of Truth shared between server hitbox evaluation and telegraph VFX/decals.
 */
USTRUCT(BlueprintType)
struct PROTOCORE_API FProtoHitboxSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox")
	EProtoHitboxShape Shape = EProtoHitboxShape::Circle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox")
	EProtoDamageCategory DamageCategory = EProtoDamageCategory::Strike;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox")
	EProtoTargetingPlane TargetingPlane = EProtoTargetingPlane::CursorPlane;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox", meta = (ClampMin = "0.0"))
	float RadiusCm = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox", meta = (ClampMin = "0.0"))
	float InnerRadiusCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox", meta = (ClampMin = "0.0"))
	float LengthCm = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox", meta = (ClampMin = "0.0"))
	float WidthCm = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float HalfAngleDeg = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox")
	FVector OffsetCm = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hitbox")
	FName CollisionChannel = FName(TEXT("ECC_BossHitbox"));

	ECollisionChannel ResolveCollisionChannel() const
	{
		if (CollisionChannel == FName(TEXT("ECC_EnemyTarget")))
		{
			return PROTO_ECC_EnemyTarget;
		}
		if (CollisionChannel == FName(TEXT("ECC_SmallEnemy")))
		{
			return PROTO_ECC_SmallEnemy;
		}
		return PROTO_ECC_BossHitbox;
	}
};

/**
 * 1:1 contract matching data/schemas/skill_data_asset.schema.json -> FProtoStatModifier.
 */
USTRUCT(BlueprintType)
struct PROTOCORE_API FProtoStatModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	FGameplayTag StatTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	EProtoStatModOp Operation = EProtoStatModOp::Flat;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	float Value = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	FGameplayTag ConversionTargetTag;
};

/**
 * P1-09 F1 Telemetry Overlay snapshot (6 mandatory metrics).
 */
USTRUCT(BlueprintType)
struct PROTOCORE_API FProtoTelemetrySnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float CpuMs = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float GpuMs = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float VramMb = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	int32 ActiveEnemies = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	int32 ActiveParticles = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float PingMs = 0.0f;
};

/**
 * Phase 2/3 Death Recap entry (5-second rolling damage log before death).
 */
USTRUCT(BlueprintType)
struct PROTOCORE_API FProtoDamageLogEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Recap")
	double TimestampSec = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Recap")
	FString SourceName;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Recap")
	FName AttackId = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Recap")
	EProtoDamageType PrimaryType = EProtoDamageType::Physical;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Recap")
	float DamageToES = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Recap")
	float DamageToHP = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Recap")
	bool bWasCrit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Recap")
	bool bWasEvaded = false;
};

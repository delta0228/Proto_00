// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ProtoCoreTypes.h"
#include "ProtoAimTargetingComponent.generated.h"

UENUM(BlueprintType)
enum class EProtoAimStage : uint8
{
	Stage1_EnemyTarget  UMETA(DisplayName = "Stage 1: ECC_EnemyTarget (+115 cm)"),
	Stage2_AimGround    UMETA(DisplayName = "Stage 2: ECC_AimGround"),
	Stage3_HorizontalFallback UMETA(DisplayName = "Stage 3: Horizontal Plane (Z_char + 115 cm)")
};

USTRUCT(BlueprintType)
struct PROTOCOMBAT_API FProtoAimResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Proto|Aim")
	FVector AimWorldPoint = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Proto|Aim")
	FVector AimDirection = FVector::ForwardVector;

	UPROPERTY(BlueprintReadOnly, Category = "Proto|Aim")
	EProtoAimStage ResolvedStage = EProtoAimStage::Stage3_HorizontalFallback;

	UPROPERTY(BlueprintReadOnly, Category = "Proto|Aim")
	TWeakObjectPtr<AActor> HitEnemyActor;

	UPROPERTY(BlueprintReadOnly, Category = "Proto|Aim")
	bool bValid = false;
};

/**
 * P1-04 3-Stage Elevation-Aware Aiming Component.
 * 1. ECC_EnemyTarget -> enemy chest (Feet + 115 cm)
 * 2. ECC_AimGround -> GroundPlane raw hit; CursorPlane +115 cm clamped within +-250 cm of character chest
 * 3. Horizontal plane fallback at Z_char + 115 cm (O + tD)
 */
UCLASS(ClassGroup = (Proto), meta = (BlueprintSpawnableComponent))
class PROTOCOMBAT_API UProtoAimTargetingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UProtoAimTargetingComponent();

	UFUNCTION(BlueprintCallable, Category = "Proto|Aim")
	FProtoAimResult ResolveCursorAim(const APlayerController* PC, EProtoTargetingPlane TargetingPlane) const;

	/** Pure mathematical Stage 3 horizontal plane intersection (Z_aim = CharFeetZ + 115 cm). */
	static bool IntersectHorizontalAimPlane(
		const FVector& RayOrigin,
		const FVector& RayDir,
		float AimPlaneZ,
		FVector& OutIntersection);
};

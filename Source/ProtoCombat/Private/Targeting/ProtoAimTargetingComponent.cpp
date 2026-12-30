// Copyright Proto_00. All Rights Reserved.

#include "Targeting/ProtoAimTargetingComponent.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarProtoDebugAim(
	TEXT("proto.DebugAim"),
	0,
	TEXT("Draw 3-stage elevation aiming debug lines (0=Off, 1=On)."),
	ECVF_Default);

UProtoAimTargetingComponent::UProtoAimTargetingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UProtoAimTargetingComponent::IntersectHorizontalAimPlane(
	const FVector& RayOrigin,
	const FVector& RayDir,
	float AimPlaneZ,
	FVector& OutIntersection)
{
	if (FMath::IsNearlyZero(RayDir.Z, 1e-5))
	{
		return false;
	}

	const double T = (static_cast<double>(AimPlaneZ) - RayOrigin.Z) / RayDir.Z;
	if (T < 0.0)
	{
		return false;
	}

	OutIntersection = RayOrigin + RayDir * T;
	return true;
}

FProtoAimResult UProtoAimTargetingComponent::ResolveCursorAim(const APlayerController* PC, EProtoTargetingPlane TargetingPlane) const
{
	FProtoAimResult Result;
	const AActor* OwnerActor = GetOwner();
	UWorld* World = GetWorld();

	if (!PC || !OwnerActor || !World)
	{
		return Result;
	}

	FVector RayOrigin = FVector::ZeroVector;
	FVector RayDir = FVector::ForwardVector;
	if (!PC->DeprojectMousePositionToWorld(RayOrigin, RayDir))
	{
		return Result;
	}

	RayDir.Normalize();
	const FVector TraceEnd = RayOrigin + RayDir * 10000.0;

	const float CharFeetZ = static_cast<float>(OwnerActor->GetActorLocation().Z) - ProtoADR::PlayerCapsuleHalfHeightCm;
	const float CharChestZ = CharFeetZ + ProtoADR::AimChestOffsetCm; // Z_char + 115 cm
	const FVector MuzzleOrigin = FVector(OwnerActor->GetActorLocation().X, OwnerActor->GetActorLocation().Y, CharChestZ);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(Proto3StageAim), false, OwnerActor);
	FHitResult Hit;

	// Stage 1: ECC_EnemyTarget -> Enemy chest (+115 cm above enemy feet)
	if (World->LineTraceSingleByChannel(Hit, RayOrigin, TraceEnd, PROTO_ECC_EnemyTarget, QueryParams))
	{
		if (AActor* EnemyActor = Hit.GetActor())
		{
			float EnemyFeetZ = static_cast<float>(EnemyActor->GetActorLocation().Z);
			if (const ACharacter* EnemyChar = Cast<ACharacter>(EnemyActor))
			{
				if (const UCapsuleComponent* Cap = EnemyChar->GetCapsuleComponent())
				{
					EnemyFeetZ -= Cap->GetScaledCapsuleHalfHeight();
				}
			}

			Result.AimWorldPoint = FVector(
				EnemyActor->GetActorLocation().X,
				EnemyActor->GetActorLocation().Y,
				EnemyFeetZ + ProtoADR::AimChestOffsetCm);
			Result.HitEnemyActor = EnemyActor;
			Result.ResolvedStage = EProtoAimStage::Stage1_EnemyTarget;
			Result.bValid = true;
		}
	}

	// Stage 2: ECC_AimGround -> GroundPlane raw, CursorPlane +115 cm clamped +-250 cm
	if (!Result.bValid && World->LineTraceSingleByChannel(Hit, RayOrigin, TraceEnd, PROTO_ECC_AimGround, QueryParams))
	{
		FVector TargetPoint = Hit.ImpactPoint;
		if (TargetingPlane == EProtoTargetingPlane::CursorPlane)
		{
			const float RawCursorZ = static_cast<float>(TargetPoint.Z) + ProtoADR::AimChestOffsetCm;
			TargetPoint.Z = FMath::Clamp(
				RawCursorZ,
				CharChestZ - ProtoADR::AimGroundClampDeltaCm,
				CharChestZ + ProtoADR::AimGroundClampDeltaCm);
		}

		Result.AimWorldPoint = TargetPoint;
		Result.ResolvedStage = EProtoAimStage::Stage2_AimGround;
		Result.bValid = true;
	}

	// Stage 3: Horizontal plane fallback at Z_char + 115 cm
	if (!Result.bValid)
	{
		FVector PlanePoint = FVector::ZeroVector;
		if (IntersectHorizontalAimPlane(RayOrigin, RayDir, CharChestZ, PlanePoint))
		{
			Result.AimWorldPoint = PlanePoint;
			Result.ResolvedStage = EProtoAimStage::Stage3_HorizontalFallback;
			Result.bValid = true;
		}
	}

	if (Result.bValid)
	{
		Result.AimDirection = (Result.AimWorldPoint - MuzzleOrigin).GetSafeNormal();

		if (CVarProtoDebugAim.GetValueOnGameThread() > 0)
		{
			FColor DebugColor = FColor::Yellow;
			if (Result.ResolvedStage == EProtoAimStage::Stage1_EnemyTarget)
			{
				DebugColor = FColor::Red;
			}
			else if (Result.ResolvedStage == EProtoAimStage::Stage2_AimGround)
			{
				DebugColor = FColor::Green;
			}

			DrawDebugLine(World, MuzzleOrigin, Result.AimWorldPoint, DebugColor, false, 0.05f, 0, 2.0f);
			DrawDebugSphere(World, Result.AimWorldPoint, 14.0f, 8, DebugColor, false, 0.05f, 0, 1.5f);
		}
	}

	return Result;
}

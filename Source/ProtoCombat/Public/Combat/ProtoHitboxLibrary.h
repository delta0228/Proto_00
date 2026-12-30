// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ProtoCoreTypes.h"
#include "ProtoHitboxLibrary.generated.h"

/**
 * Single Source of Truth Hitbox Evaluator (MASTER_SPEC.md Section 3 & EXECUTION_PLAN.md 2.3).
 * Supports both exact point checks and capsule-radius-aware actor checks so large bosses (450 cm / 95 cm radius)
 * never suffer false misses at capsule perimeter.
 */
UCLASS()
class PROTOCOMBAT_API UProtoHitboxLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Pure geometric point containment check in 2D horizontal plane + vertical tolerance. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat|Hitbox")
	static bool EvaluatePointInHitbox(
		const FVector& Origin,
		const FVector& ForwardDir,
		const FProtoHitboxSpec& Spec,
		const FVector& TestPoint,
		float VerticalHalfHeightCm = 220.0f);

	/** Capsule-aware containment check (accounts for TargetCapsuleRadiusCm & TargetCapsuleHalfHeightCm). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat|Hitbox")
	static bool EvaluateCapsuleInHitbox(
		const FVector& Origin,
		const FVector& ForwardDir,
		const FProtoHitboxSpec& Spec,
		const FVector& TargetCenter,
		float TargetCapsuleRadiusCm,
		float TargetCapsuleHalfHeightCm = 90.0f,
		float VerticalHalfHeightCm = 220.0f);

	/** Evaluates all valid overlapping actors in world space using Spec's exact geometry, channel & target capsules. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat|Hitbox", meta = (WorldContext = "WorldContextObject"))
	static void EvaluateActorsInHitbox(
		const UObject* WorldContextObject,
		const FVector& Origin,
		const FVector& ForwardDir,
		const FProtoHitboxSpec& Spec,
		const TArray<AActor*>& IgnoredActors,
		TArray<AActor*>& OutHitActors);

	/** Debug draw helper controlled by CVar proto.DebugHitbox 1. */
	static void DrawDebugHitbox(
		const UWorld* World,
		const FVector& Origin,
		const FVector& ForwardDir,
		const FProtoHitboxSpec& Spec,
		const FColor& Color,
		float DurationSec = 0.5f);
};

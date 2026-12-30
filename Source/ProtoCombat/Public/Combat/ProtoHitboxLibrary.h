// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ProtoCoreTypes.h"
#include "ProtoHitboxLibrary.generated.h"

/**
 * Single Source of Truth Hitbox Evaluator (MASTER_SPEC.md Section 3 & EXECUTION_PLAN.md 2.3).
 * Guarantees 0 cm discrepancy between server hit evaluation and telegraph decals/VFX
 * for all 4 SSOT shapes: Circle, Cone, LineBox, DonutRing.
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

	/** Evaluates all valid overlapping actors in world space using Spec's exact geometry & channel. */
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

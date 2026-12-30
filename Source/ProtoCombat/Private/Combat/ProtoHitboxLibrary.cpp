// Copyright Proto_00. All Rights Reserved.

#include "Combat/ProtoHitboxLibrary.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarProtoDebugHitbox(
	TEXT("proto.DebugHitbox"),
	0,
	TEXT("Draws single-source FProtoHitboxSpec shapes on evaluation (0=Off, 1=On)."),
	ECVF_Default);

static FVector ComputeWorldCenter(const FVector& Origin, const FVector& Forward2D, const FProtoHitboxSpec& Spec)
{
	const FVector Right2D(-Forward2D.Y, Forward2D.X, 0.0);
	return Origin
		+ Forward2D * Spec.OffsetCm.X
		+ Right2D * Spec.OffsetCm.Y
		+ FVector(0.0, 0.0, Spec.OffsetCm.Z);
}

static float PointToSegmentDistSq2D(const FVector2D& P, const FVector2D& A, const FVector2D& B)
{
	const FVector2D AB = B - A;
	const float LenSq = AB.SizeSquared();
	if (LenSq <= KINDA_SMALL_NUMBER)
	{
		return FVector2D::DistSquared(P, A);
	}
	const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / LenSq, 0.0f, 1.0f);
	const FVector2D Closest = A + AB * T;
	return FVector2D::DistSquared(P, Closest);
}

bool UProtoHitboxLibrary::EvaluatePointInHitbox(
	const FVector& Origin,
	const FVector& ForwardDir,
	const FProtoHitboxSpec& Spec,
	const FVector& TestPoint,
	float VerticalHalfHeightCm)
{
	return EvaluateCapsuleInHitbox(Origin, ForwardDir, Spec, TestPoint, 0.0f, 0.0f, VerticalHalfHeightCm);
}

bool UProtoHitboxLibrary::EvaluateCapsuleInHitbox(
	const FVector& Origin,
	const FVector& ForwardDir,
	const FProtoHitboxSpec& Spec,
	const FVector& TargetCenter,
	float TargetCapsuleRadiusCm,
	float TargetCapsuleHalfHeightCm,
	float VerticalHalfHeightCm)
{
	FVector Fwd2D(ForwardDir.X, ForwardDir.Y, 0.0);
	if (!Fwd2D.Normalize())
	{
		Fwd2D = FVector::ForwardVector;
	}
	const FVector Right2D(-Fwd2D.Y, Fwd2D.X, 0.0);
	const FVector Center = ComputeWorldCenter(Origin, Fwd2D, Spec);

	const float RTarget = FMath::Max(0.0f, TargetCapsuleRadiusCm);
	const float HTarget = FMath::Max(0.0f, TargetCapsuleHalfHeightCm);

	const FVector Delta = TargetCenter - Center;
	if (FMath::Abs(Delta.Z) > (VerticalHalfHeightCm + HTarget))
	{
		return false;
	}

	const FVector Delta2D(Delta.X, Delta.Y, 0.0);
	const float Dist = Delta2D.Size();

	switch (Spec.Shape)
	{
	case EProtoHitboxShape::Circle:
		return Dist <= (Spec.RadiusCm + RTarget);

	case EProtoHitboxShape::DonutRing:
	{
		const float InnerR = FMath::Max(0.0f, Spec.InnerRadiusCm);
		const float OuterR = FMath::Max(InnerR, Spec.RadiusCm);
		return (Dist + RTarget) >= InnerR && (Dist - RTarget) <= OuterR;
	}

	case EProtoHitboxShape::Cone:
	{
		if (Dist > (Spec.RadiusCm + RTarget))
		{
			return false;
		}
		if (Dist <= RTarget + KINDA_SMALL_NUMBER)
		{
			return true;
		}

		// Local 2D coordinates: X = along Forward, Y = along Right
		const float LocalX = FVector::DotProduct(Delta2D, Fwd2D);
		const float LocalY = FVector::DotProduct(Delta2D, Right2D);
		const float HalfAngleRad = FMath::DegreesToRadians(FMath::Clamp(Spec.HalfAngleDeg, 0.0f, 180.0f));
		const float CosHalf = FMath::Cos(HalfAngleRad);

		// Center lies directly inside the cone sector
		if (LocalX >= 0.0f && (LocalX / Dist) >= CosHalf && Dist <= Spec.RadiusCm)
		{
			return true;
		}

		// Check if target capsule disk intersects either cone boundary ray segment [0, RadiusCm]
		const FVector2D TargetLocal(LocalX, LocalY);
		const FVector2D OriginLocal(0.0f, 0.0f);
		const FVector2D LeftTip(CosHalf * Spec.RadiusCm, -FMath::Sin(HalfAngleRad) * Spec.RadiusCm);
		const FVector2D RightTip(CosHalf * Spec.RadiusCm, FMath::Sin(HalfAngleRad) * Spec.RadiusCm);

		const float RSq = FMath::Square(RTarget);
		if (PointToSegmentDistSq2D(TargetLocal, OriginLocal, LeftTip) <= RSq
			|| PointToSegmentDistSq2D(TargetLocal, OriginLocal, RightTip) <= RSq)
		{
			return true;
		}

		// Check outer arc intersection when angle is inside cone but center is between RadiusCm and RadiusCm + RTarget
		return (LocalX / Dist) >= CosHalf && Dist <= (Spec.RadiusCm + RTarget);
	}

	case EProtoHitboxShape::LineBox:
	{
		const float LocalFwd = FVector::DotProduct(Delta2D, Fwd2D);
		const float LocalRight = FVector::DotProduct(Delta2D, Right2D);
		const float HalfWidth = Spec.WidthCm * 0.5f;

		const float ClampedX = FMath::Clamp(LocalFwd, 0.0f, Spec.LengthCm);
		const float ClampedY = FMath::Clamp(LocalRight, -HalfWidth, HalfWidth);
		const float DX = LocalFwd - ClampedX;
		const float DY = LocalRight - ClampedY;
		return (DX * DX + DY * DY) <= FMath::Square(RTarget);
	}

	default:
		return false;
	}
}

void UProtoHitboxLibrary::EvaluateActorsInHitbox(
	const UObject* WorldContextObject,
	const FVector& Origin,
	const FVector& ForwardDir,
	const FProtoHitboxSpec& Spec,
	const TArray<AActor*>& IgnoredActors,
	TArray<AActor*>& OutHitActors)
{
	OutHitActors.Reset();
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	FVector Fwd2D(ForwardDir.X, ForwardDir.Y, 0.0);
	if (!Fwd2D.Normalize())
	{
		Fwd2D = FVector::ForwardVector;
	}
	const FVector Center = ComputeWorldCenter(Origin, Fwd2D, Spec);

	float BroadRadius = Spec.RadiusCm;
	if (Spec.Shape == EProtoHitboxShape::LineBox)
	{
		BroadRadius = FMath::Sqrt(FMath::Square(Spec.LengthCm) + FMath::Square(Spec.WidthCm * 0.5f));
	}
	// Pad broadphase radius by +160 cm so large bosses (95+ cm capsule radius) are never culled early
	BroadRadius = FMath::Max(BroadRadius, 50.0f) + 160.0f;

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ProtoHitboxEval), false);
	QueryParams.AddIgnoredActors(IgnoredActors);

	const ECollisionChannel Channel = Spec.ResolveCollisionChannel();
	World->OverlapMultiByChannel(
		Overlaps,
		Center,
		FQuat::Identity,
		Channel,
		FCollisionShape::MakeSphere(BroadRadius),
		QueryParams);

	TSet<AActor*> UniqueHits;
	for (const FOverlapResult& Ov : Overlaps)
	{
		AActor* Candidate = Ov.GetActor();
		if (!IsValid(Candidate) || UniqueHits.Contains(Candidate))
		{
			continue;
		}

		float TargetRadius = 0.0f;
		float TargetHalfHeight = 0.0f;
		if (const UCapsuleComponent* Capsule = Candidate->FindComponentByClass<UCapsuleComponent>())
		{
			TargetRadius = Capsule->GetScaledCapsuleRadius();
			TargetHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		}
		else
		{
			Candidate->GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);
		}

		if (EvaluateCapsuleInHitbox(Origin, Fwd2D, Spec, Candidate->GetActorLocation(), TargetRadius, TargetHalfHeight))
		{
			UniqueHits.Add(Candidate);
			OutHitActors.Add(Candidate);
		}
	}

	if (CVarProtoDebugHitbox.GetValueOnGameThread() != 0)
	{
		DrawDebugHitbox(World, Origin, Fwd2D, Spec, OutHitActors.Num() > 0 ? FColor::Red : FColor::Orange, 0.6f);
	}
}

void UProtoHitboxLibrary::DrawDebugHitbox(
	const UWorld* World,
	const FVector& Origin,
	const FVector& ForwardDir,
	const FProtoHitboxSpec& Spec,
	const FColor& Color,
	float DurationSec)
{
	if (!World)
	{
		return;
	}
	FVector Fwd2D(ForwardDir.X, ForwardDir.Y, 0.0);
	if (!Fwd2D.Normalize())
	{
		Fwd2D = FVector::ForwardVector;
	}
	const FVector Right2D(-Fwd2D.Y, Fwd2D.X, 0.0);
	const FVector Center = ComputeWorldCenter(Origin, Fwd2D, Spec) + FVector(0.0, 0.0, 10.0);

	if (Spec.Shape == EProtoHitboxShape::Circle || Spec.Shape == EProtoHitboxShape::DonutRing)
	{
		DrawDebugCircle(World, Center, Spec.RadiusCm, 32, Color, false, DurationSec, 0, 3.0f, Right2D, Fwd2D, false);
		if (Spec.Shape == EProtoHitboxShape::DonutRing && Spec.InnerRadiusCm > 0.0f)
		{
			DrawDebugCircle(World, Center, Spec.InnerRadiusCm, 24, FColor::Yellow, false, DurationSec, 0, 2.0f, Right2D, Fwd2D, false);
		}
	}
	else if (Spec.Shape == EProtoHitboxShape::Cone)
	{
		const float HalfRad = FMath::DegreesToRadians(Spec.HalfAngleDeg);
		const FVector LeftEdge = Fwd2D.RotateAngleAxis(-Spec.HalfAngleDeg, FVector::UpVector) * Spec.RadiusCm;
		const FVector RightEdge = Fwd2D.RotateAngleAxis(Spec.HalfAngleDeg, FVector::UpVector) * Spec.RadiusCm;
		DrawDebugLine(World, Center, Center + LeftEdge, Color, false, DurationSec, 0, 3.0f);
		DrawDebugLine(World, Center, Center + RightEdge, Color, false, DurationSec, 0, 3.0f);
		DrawDebugCone(World, Center, Fwd2D, Spec.RadiusCm, HalfRad, 0.05f, 16, Color, false, DurationSec);
	}
	else if (Spec.Shape == EProtoHitboxShape::LineBox)
	{
		const FVector BoxCenter = Center + Fwd2D * (Spec.LengthCm * 0.5f);
		const FVector Extent(Spec.LengthCm * 0.5f, Spec.WidthCm * 0.5f, 20.0f);
		DrawDebugBox(World, BoxCenter, Extent, Fwd2D.Rotation().Quaternion(), Color, false, DurationSec, 0, 3.0f);
	}
}

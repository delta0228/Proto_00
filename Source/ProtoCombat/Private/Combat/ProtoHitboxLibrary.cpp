// Copyright Proto_00. All Rights Reserved.

#include "Combat/ProtoHitboxLibrary.h"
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

bool UProtoHitboxLibrary::EvaluatePointInHitbox(
	const FVector& Origin,
	const FVector& ForwardDir,
	const FProtoHitboxSpec& Spec,
	const FVector& TestPoint,
	float VerticalHalfHeightCm)
{
	FVector Fwd2D(ForwardDir.X, ForwardDir.Y, 0.0);
	if (!Fwd2D.Normalize())
	{
		Fwd2D = FVector::ForwardVector;
	}
	const FVector Right2D(-Fwd2D.Y, Fwd2D.X, 0.0);
	const FVector Center = ComputeWorldCenter(Origin, Fwd2D, Spec);

	const FVector Delta = TestPoint - Center;
	if (FMath::Abs(Delta.Z) > VerticalHalfHeightCm)
	{
		return false;
	}

	const FVector Delta2D(Delta.X, Delta.Y, 0.0);
	const float DistSq = Delta2D.SizeSquared();

	switch (Spec.Shape)
	{
	case EProtoHitboxShape::Circle:
		return DistSq <= FMath::Square(Spec.RadiusCm);

	case EProtoHitboxShape::DonutRing:
	{
		const float InnerSq = FMath::Square(FMath::Max(0.0f, Spec.InnerRadiusCm));
		const float OuterSq = FMath::Square(FMath::Max(Spec.InnerRadiusCm, Spec.RadiusCm));
		return DistSq >= InnerSq && DistSq <= OuterSq;
	}

	case EProtoHitboxShape::Cone:
	{
		if (DistSq > FMath::Square(Spec.RadiusCm))
		{
			return false;
		}
		if (DistSq <= KINDA_SMALL_NUMBER)
		{
			return true;
		}
		const FVector DirToTarget = Delta2D / FMath::Sqrt(DistSq);
		const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(Spec.HalfAngleDeg, 0.0f, 180.0f)));
		return FVector::DotProduct(Fwd2D, DirToTarget) >= CosHalfAngle;
	}

	case EProtoHitboxShape::LineBox:
	{
		const float LocalFwd = FVector::DotProduct(Delta2D, Fwd2D);
		const float LocalRight = FVector::DotProduct(Delta2D, Right2D);
		return LocalFwd >= 0.0f
			&& LocalFwd <= Spec.LengthCm
			&& FMath::Abs(LocalRight) <= (Spec.WidthCm * 0.5f);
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
	BroadRadius = FMath::Max(BroadRadius, 50.0f) + 60.0f;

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
		if (EvaluatePointInHitbox(Origin, Fwd2D, Spec, Candidate->GetActorLocation()))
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

// Copyright Proto_00. All Rights Reserved.

#include "Camera/ProtoCameraRigComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Interfaces/ProtoEquipmentProvider.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "TimerManager.h"

UProtoCameraRigComponent::UProtoCameraRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	OcclusionMPC = TSoftObjectPtr<UMaterialParameterCollection>(
		FSoftObjectPath(TEXT("/Game/Materials/Occlusion/MPC_Occlusion.MPC_Occlusion")));
}

void UProtoCameraRigComponent::InitializeRig(USpringArmComponent* InSpringArm, UCameraComponent* InCamera)
{
	SpringArm = InSpringArm;
	Camera = InCamera;

	if (SpringArm)
	{
		// Fixed isometric camera: never rotate with controller or pop on wall collisions
		SpringArm->bUsePawnControlRotation = false;
		SpringArm->bInheritPitch = false;
		SpringArm->bInheritYaw = false;
		SpringArm->bInheritRoll = false;
		SpringArm->bDoCollisionTest = false;

		SpringArm->SetUsingAbsoluteRotation(true);
		SpringArm->SetWorldRotation(FRotator(ProtoADR::CameraPitchDeg, ProtoADR::CameraYawDeg, 0.0f));
		SpringArm->TargetArmLength = ProtoADR::CameraArmLengthCm;
		SpringArm->TargetOffset = ProtoADR::CameraTargetOffsetCm;

		SpringArm->bEnableCameraLag = true;
		SpringArm->CameraLagSpeed = ProtoADR::CameraLagSpeed;
		SpringArm->CameraLagMaxDistance = ProtoADR::CameraLagMaxDistCm;
	}

	if (Camera)
	{
		Camera->ProjectionMode = ECameraProjectionMode::Perspective;
		Camera->FieldOfView = ProtoADR::CameraFovHorizontalDeg;
		Camera->bUsePawnControlRotation = false;
		Camera->AspectRatio = ProtoADR::MaxAllowedAspectRatio;
		Camera->bConstrainAspectRatio = false;
		Camera->bOverrideAspectRatioAxisConstraint = true;
		Camera->AspectRatioAxisConstraint = EAspectRatioAxisConstraint::AspectRatio_MaintainYFOV;
	}
}

void UProtoCameraRigComponent::BeginPlay()
{
	Super::BeginPlay();

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn || !OwnerPawn->IsLocallyControlled())
	{
		SetComponentTickEnabled(false);
		return;
	}

	if (!OcclusionMPC.IsNull())
	{
		LoadedOcclusionMPC = OcclusionMPC.LoadSynchronous();
	}

	UpdateAspectRatioConstraint();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			OcclusionTimerHandle,
			this,
			&UProtoCameraRigComponent::RunOcclusionTrace,
			ProtoADR::OcclusionTraceIntervalSec,
			true);
	}
}

void UProtoCameraRigComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(OcclusionTimerHandle);
	}
	ClearAllOccludedWalls();
	Super::EndPlay(EndPlayReason);
}

void UProtoCameraRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateAspectRatioConstraint();

	if (const AActor* OwnerActor = GetOwner())
	{
		// Keep MPC_Occlusion updated every frame for smooth DitherTemporalAA tracking
		const FVector PlayerFeetPos = OwnerActor->GetActorLocation() - FVector(0.0, 0.0, ProtoADR::PlayerCapsuleHalfHeightCm);
		const FVector PlayerChestPos = PlayerFeetPos + FVector(0.0, 0.0, ProtoADR::AimChestOffsetCm);
		UpdateOcclusionMPC(PlayerChestPos, GetCameraWorldLocation());
	}
}

FVector UProtoCameraRigComponent::GetCameraWorldLocation() const
{
	if (Camera)
	{
		return Camera->GetComponentLocation();
	}
	return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
}

void UProtoCameraRigComponent::UpdateAspectRatioConstraint()
{
	if (!Camera || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	FVector2D ViewportSize = FVector2D::ZeroVector;
	GEngine->GameViewport->GetViewportSize(ViewportSize);
	if (ViewportSize.Y <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float CurrentAspect = static_cast<float>(ViewportSize.X / ViewportSize.Y);
	const bool bShouldLetterbox = CurrentAspect > (ProtoADR::MaxAllowedAspectRatio + 0.01f);

	bLetterboxActive = bShouldLetterbox;
	Camera->bConstrainAspectRatio = bShouldLetterbox;
	Camera->AspectRatio = ProtoADR::MaxAllowedAspectRatio;
}

void UProtoCameraRigComponent::RunOcclusionTrace()
{
	UWorld* World = GetWorld();
	const AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor || !Camera)
	{
		return;
	}

	const FVector TraceStart = Camera->GetComponentLocation();
	const FVector PlayerFeetPos = OwnerActor->GetActorLocation() - FVector(0.0, 0.0, ProtoADR::PlayerCapsuleHalfHeightCm);
	const FVector TraceEnd = PlayerFeetPos + FVector(0.0, 0.0, ProtoADR::AimChestOffsetCm);

	TArray<FHitResult> HitResults;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ProtoCameraOcclusion), false, OwnerActor);
	const FCollisionShape SphereShape = FCollisionShape::MakeSphere(ProtoADR::OcclusionTraceRadiusCm);

	World->SweepMultiByChannel(
		HitResults,
		TraceStart,
		TraceEnd,
		FQuat::Identity,
		PROTO_ECC_CameraOcclusion,
		SphereShape,
		QueryParams);

	TSet<TWeakObjectPtr<AActor>> NewOccludedWalls;
	for (const FHitResult& Hit : HitResults)
	{
		AActor* HitActor = Hit.GetActor();
		if (IsValid(HitActor) && HitActor->Implements<UProtoOcclusionWallInterface>())
		{
			NewOccludedWalls.Add(HitActor);
			if (!CurrentlyOccludedWalls.Contains(HitActor))
			{
				IProtoOcclusionWallInterface::Execute_SetUpperWallOccluded(HitActor, true);
			}
		}
	}

	for (const TWeakObjectPtr<AActor>& PrevWall : CurrentlyOccludedWalls)
	{
		if (PrevWall.IsValid() && !NewOccludedWalls.Contains(PrevWall))
		{
			IProtoOcclusionWallInterface::Execute_SetUpperWallOccluded(PrevWall.Get(), false);
		}
	}

	CurrentlyOccludedWalls = MoveTemp(NewOccludedWalls);
}

void UProtoCameraRigComponent::UpdateOcclusionMPC(const FVector& PlayerPos, const FVector& CameraPos)
{
	UWorld* World = GetWorld();
	if (!World || !LoadedOcclusionMPC)
	{
		return;
	}

	UKismetMaterialLibrary::SetVectorParameterValue(
		World,
		LoadedOcclusionMPC,
		PlayerWorldPosParamName,
		FLinearColor(PlayerPos.X, PlayerPos.Y, PlayerPos.Z, ProtoADR::OcclusionSphereMaskRadiusCm));

	UKismetMaterialLibrary::SetVectorParameterValue(
		World,
		LoadedOcclusionMPC,
		CameraWorldPosParamName,
		FLinearColor(CameraPos.X, CameraPos.Y, CameraPos.Z, 1.0f));
}

void UProtoCameraRigComponent::ClearAllOccludedWalls()
{
	for (const TWeakObjectPtr<AActor>& Wall : CurrentlyOccludedWalls)
	{
		if (Wall.IsValid())
		{
			IProtoOcclusionWallInterface::Execute_SetUpperWallOccluded(Wall.Get(), false);
		}
	}
	CurrentlyOccludedWalls.Empty();
}

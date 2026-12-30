// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ProtoCoreTypes.h"
#include "ProtoCameraRigComponent.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UMaterialParameterCollection;

/**
 * P1-03 & P1-08 Fixed Isometric Camera Rig + Occlusion Driver.
 *
 * ADR Locked Parameters:
 * - Perspective, Pitch = -52.0 deg, Yaw = 45.0 deg, FOV_h = 50.0 deg
 * - TargetArmLength = 1600 cm, CameraLagSpeed = 12.0, CameraLagMaxDistance = 120 cm
 * - TargetOffset = (-57, -57, 0) cm relative to capsule center (Z = 90 cm)
 * - Aspect Ratio: Maintain Y-Axis FOV (21:9 horizontal expansion; 32:9+ forced 21:9 letterbox)
 * - Occlusion: 0.05s SphereTrace (radius 70 cm, ECC_CameraOcclusion), MPC_Occlusion update
 */
UCLASS(ClassGroup = (Proto), meta = (BlueprintSpawnableComponent))
class PROTOCORE_API UProtoCameraRigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UProtoCameraRigComponent();

	/** Configures and binds the owner's SpringArm + Camera strictly to ADR locks. */
	void InitializeRig(USpringArmComponent* InSpringArm, UCameraComponent* InCamera);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Camera")
	FVector GetCameraWorldLocation() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Camera")
	bool IsUltrawideLetterboxActive() const { return bLetterboxActive; }

	/** Material Parameter Collection asset (/Game/Materials/Occlusion/MPC_Occlusion). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Occlusion")
	TSoftObjectPtr<UMaterialParameterCollection> OcclusionMPC;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Occlusion")
	FName PlayerWorldPosParamName = FName(TEXT("PlayerWorldPos"));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Occlusion")
	FName CameraWorldPosParamName = FName(TEXT("CameraWorldPos"));

private:
	void UpdateAspectRatioConstraint();
	void RunOcclusionTrace();
	void UpdateOcclusionMPC(const FVector& PlayerPos, const FVector& CameraPos);
	void ClearAllOccludedWalls();

	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> LoadedOcclusionMPC;

	FTimerHandle OcclusionTimerHandle;

	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<AActor>> CurrentlyOccludedWalls;

	bool bLetterboxActive = false;
};

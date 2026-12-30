// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ProtoCoreTypes.h"
#include "Targeting/ProtoAimTargetingComponent.h"
#include "ProtoPlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

DECLARE_MULTICAST_DELEGATE(FOnProtoToggleTelemetry);

/**
 * Local-Only PlayerController (ARCHITECTURE.md Section 2).
 * Handles WASD movement (aligned to Yaw 45 deg isometric axes), 0.30s Dodge/Sprint hold
 * discrimination, 0.20s input buffer, 3-stage elevation aim queries, and F1 telemetry toggle.
 */
UCLASS()
class PROTOCOMBAT_API AProtoPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AProtoPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Aim")
	FProtoAimResult QueryCurrentAim(EProtoTargetingPlane TargetingPlane = EProtoTargetingPlane::CursorPlane) const;

	FOnProtoToggleTelemetry OnToggleTelemetryDelegate;

	/** Console helpers for quick Phase 1 2-player Listen Server testing (P1-01). */
	UFUNCTION(Exec)
	void ProtoHostListenServer(const FString& MapPath = TEXT("/Game/Maps/L_Phase1_Greybox"));

	UFUNCTION(Exec)
	void ProtoJoinServer(const FString& ServerAddress = TEXT("127.0.0.1"));

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Input")
	TObjectPtr<UInputAction> DodgeSprintAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Input")
	TObjectPtr<UInputAction> ToggleTelemetryAction;

private:
	void HandleMoveInput(const FInputActionValue& Value);
	void HandleDodgeSprintStarted();
	void HandleDodgeSprintReleased();
	void HandleToggleTelemetry();
	void UpdateCharacterAimRotation(float DeltaTime);

	bool bDodgeSprintHeld = false;
	bool bSprintActivatedDuringHold = false;
	double DodgeSprintPressTimeSec = 0.0;
};

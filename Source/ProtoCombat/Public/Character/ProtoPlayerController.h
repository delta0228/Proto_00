// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Cinematics/ProtoCutsceneSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "ProtoCoreTypes.h"
#include "Targeting/ProtoAimTargetingComponent.h"
#include "ProtoPlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class ULevelSequence;
struct FInputActionValue;

DECLARE_MULTICAST_DELEGATE(FOnProtoToggleTelemetry);

/**
 * PlayerController (ARCHITECTURE.md Section 2).
 * Handles WASD movement (aligned to Yaw 45 deg isometric axes), 0.30s Dodge/Sprint hold
 * discrimination, 0.20s input buffer, 3-stage elevation aim queries + Server Aim RPCs,
 * Primary Attack trigger, and F1 telemetry toggle.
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

	/** Returns server-authoritative aim forward direction (updated via ServerUpdateAimYaw / ServerSetCombatAimDirection). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Aim")
	FVector GetAuthoritativeAimForward() const;

	/** Throttled (<= 20 Hz, >= 1.5 deg delta) client->server aim rotation sync. */
	UFUNCTION(Server, Unreliable)
	void ServerUpdateAimYaw(float AimYawDeg);

	/** Reliable client->server combat aim direction sync sent when firing an ability. */
	UFUNCTION(Server, Reliable)
	void ServerSetCombatAimDirection(FVector_NetQuantizeNormal AimDir);

	/** Reliable client->server secondary 3D ballistic beam bolt trigger (RMB). */
	UFUNCTION(Server, Reliable)
	void ServerFireSecondaryProjectile(FVector_NetQuantizeNormal AimDir);

	/** Reliable server->client Boss Encounter cutscene playback start. */
	UFUNCTION(Client, Reliable)
	void ClientStartBossEncounterCutscene(ULevelSequence* SequenceAsset, const FProtoCutscenePlaybackConfig& Config);

	/** Reliable server->client Boss Encounter cutscene stop/skip sync. */
	UFUNCTION(Client, Reliable)
	void ClientStopBossEncounterCutscene(bool bWasSkipped);

	/** Reliable client->server cutscene skip request (Host/any player skips for all). */
	UFUNCTION(Server, Reliable)
	void ServerRequestSkipBossCutscene();

	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	bool IsCutsceneInputLocked() const;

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
	TObjectPtr<UInputAction> PrimaryAttackAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Input")
	TObjectPtr<UInputAction> ToggleTelemetryAction;

private:
	void HandleMoveInput(const FInputActionValue& Value);
	void HandleDodgeSprintStarted();
	void HandleDodgeSprintReleased();
	void HandlePrimaryAttackStarted();
	void HandleSecondaryAttackStarted();
	void HandleSkipCutscenePressed();
	void HandleToggleTelemetry();
	void UpdateCharacterAimRotation(float DeltaTime);

	bool bDodgeSprintHeld = false;
	bool bSprintActivatedDuringHold = false;
	double DodgeSprintPressTimeSec = 0.0;

	// Server-side authoritative aim state + client RPC throttle
	FVector ServerAuthoritativeAimDir = FVector::ForwardVector;
	float LastSentAimYawDeg = 0.0f;
	double LastAimRpcSentTimeSec = -1.0;
};

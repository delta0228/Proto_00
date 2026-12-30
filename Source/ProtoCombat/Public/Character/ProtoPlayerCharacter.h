// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "ProtoCoreTypes.h"
#include "ProtoPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UProtoCameraRigComponent;
class UProtoAimTargetingComponent;
class UProtoCharacterMovementComponent;
class UProtoPoiseComponent;
class UGameplayAbility;

/**
 * Player character (Server Auth + Client Predict).
 * ADR Locks: Capsule 38 cm radius x 180 cm height, 400 cm/s base speed,
 * fixed isometric camera rig (-52 deg / 45 deg / FOV 45 / Arm 2250 / TargetOffset(-71,-71,0)).
 */
UCLASS()
class PROTOCOMBAT_API AProtoPlayerCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	explicit AProtoPlayerCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Movement")
	UProtoCharacterMovementComponent* GetProtoMovementComponent() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Camera")
	UProtoCameraRigComponent* GetCameraRigComponent() const { return CameraRigComponent; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Aim")
	UProtoAimTargetingComponent* GetAimTargetingComponent() const { return AimTargetingComponent; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	UProtoPoiseComponent* GetPoiseComponent() const { return PoiseComponent; }

	/** Handles damage notification (triggers 3.0s HeavyStun if hit during Sprint). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	void NotifyServerDamageTaken(EProtoDamageCategory DamageCategory);

	/** Phase 2/3 5-second rolling Death Recap log (replicated to owning remote client via Client RPC). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat|Recap")
	void RecordDamageLog(const FProtoDamageLogEntry& Entry);

	UFUNCTION(Client, Reliable)
	void ClientRecordDamageLog(const FProtoDamageLogEntry& Entry);

	UFUNCTION(BlueprintCallable, Category = "Proto|Combat|Recap")
	void GetRecentDeathRecap(TArray<FProtoDamageLogEntry>& OutEntries, float WindowSec = 5.0f) const;

	/** Server-authoritative death & checkpoint respawn loop (EXECUTION_PLAN.md 2.2). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	void HandleServerDeath();

	UFUNCTION(BlueprintCallable, Category = "Proto|Combat")
	bool IsDead() const { return bIsDead; }

protected:
	void InitializeAbilityActorInfo();
	void GrantDefaultPhase1Abilities();
	void AppendDamageLogLocal(const FProtoDamageLogEntry& Entry);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Camera")
	TObjectPtr<UProtoCameraRigComponent> CameraRigComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Aim")
	TObjectPtr<UProtoAimTargetingComponent> AimTargetingComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Combat")
	TObjectPtr<UProtoPoiseComponent> PoiseComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|GAS")
	TArray<TSubclassOf<UGameplayAbility>> DefaultPhase1Abilities;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Combat")
	float RespawnDelaySec = 3.0f;

private:
	void OnRespawnTimerExpired();

	TArray<FProtoDamageLogEntry> DamageRecapLog;
	FTimerHandle RespawnTimerHandle;
	FVector InitialSpawnLocation = FVector::ZeroVector;

	UPROPERTY(Replicated)
	bool bIsDead = false;

	bool bDefaultAbilitiesGranted = false;
};

// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProtoClueInteractable.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 * 3D Grounded Forensic Evidence Station for Belfort Dock Clamp-07.
 * Wave 1-2 Upgrade:
 * - Replaces bare floating yellow cubes with a grounded Imperial Investigation Bureau
 *   forensic evidence tripod/terminal, local Shadow-OFF white-cyan worklight (draws the
 *   player's eye naturally in the dim dawn dock without floating text clutter!), and an
 *   expanding 3D holographic scan pulse ring on inspection.
 * Strictly obeys Proto_00 ADR: ZERO WidgetComponent, local PointLight has CastShadows = false.
 */
UCLASS()
class PROTOCOMBAT_API AProtoClueInteractable : public AActor
{
	GENERATED_BODY()

public:
	AProtoClueInteractable();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	bool Interact(AActor* Interactor);

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	bool IsCollected() const { return bCollected; }

	/** Triggers the expanding 3D forensic scan pulse ring visual feedback. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	void TriggerScanPulseVisual();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Morgue")
	TObjectPtr<UStaticMeshComponent> PedestalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Morgue")
	TObjectPtr<UStaticMeshComponent> StemPylonMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Morgue")
	TObjectPtr<UStaticMeshComponent> BeaconCrystalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Morgue")
	TObjectPtr<UStaticMeshComponent> ScanPulseRingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Morgue")
	TObjectPtr<UPointLightComponent> ForensicWorkLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	int32 ClueIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	FString ClueCode = TEXT("EV-01");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	FString ClueTitle = TEXT("클램프-07 질량 센서 로그 (-84 kg)");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	FString ClueSummary = TEXT("02:26 나이트 스왈로우 도킹 하중이 연료·냉각수 배출 없이 -84 kg 급감.");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	FString VaubanNote = TEXT("사람은 거짓말을 해도 질량 센서는 거짓말을 못 해.");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	float InteractionRadiusCm = 270.0f;

protected:
	UFUNCTION()
	void OnRep_Collected();

	void RefreshVisualState();

	UPROPERTY(ReplicatedUsing = OnRep_Collected, BlueprintReadOnly, Category = "Proto|Morgue")
	bool bCollected = false;

private:
	float HoverPhase = 0.0f;
	float ScanPulseElapsedSec = -1.0f;
};

// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProtoClueInteractable.generated.h"

class UStaticMeshComponent;

/**
 * 3D Interactable Investigation Clue Beacon for the integrated Morgue Route mission (Belfort Dock Clamp-07).
 * Strictly obeys Proto_00 ADR: ZERO WidgetComponent — all [E] prompts and inspection cards are projected
 * cleanly in screen space by AProtoHUD.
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

	/** Server-authoritative clue inspection triggered by AProtoPlayerController::ServerInteractNearestClue. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	bool Interact(AActor* Interactor);

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	bool IsCollected() const { return bCollected; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Morgue")
	TObjectPtr<UStaticMeshComponent> PedestalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Morgue")
	TObjectPtr<UStaticMeshComponent> BeaconCrystalMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	int32 ClueIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	FString ClueCode = TEXT("EV-01");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	FString ClueTitle = TEXT("Clamp-07 Mass Log (-84 kg)");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	FString ClueSummary = TEXT("Docking load dropped 18,420 kg -> 18,336 kg (-84 kg) with zero fuel/water vent log.");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	FString VaubanNote = TEXT("People lie, but mass records stay honest. That is one adult male plus an exoskeleton.");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Morgue")
	float InteractionRadiusCm = 280.0f;

protected:
	UFUNCTION()
	void OnRep_Collected();

	void RefreshVisualState();

	UPROPERTY(ReplicatedUsing = OnRep_Collected, BlueprintReadOnly, Category = "Proto|Morgue")
	bool bCollected = false;

private:
	float HoverPhase = 0.0f;
};

// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProtoStoryTriggerZone.generated.h"

class UBoxComponent;
class UPrimitiveComponent;

/**
 * Spatial RPG Story Trigger Volume placed inside the UE 5.9 world.
 * When a player walks through this zone, fires non-blocking Radio Comms narration
 * and an optional RPG Chapter Banner without interrupting movement.
 */
UCLASS()
class PROTOCOMBAT_API AProtoStoryTriggerZone : public AActor
{
	GENERATED_BODY()

public:
	AProtoStoryTriggerZone();

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Story")
	TObjectPtr<UBoxComponent> TriggerBox;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName ZoneId = FName(TEXT("Zone_Clamp07_Entry"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString CommsSpeaker = TEXT("EMILE VAUBAN [COMMS]");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString CommsLine = TEXT("Entering Belfort Dock Clamp-07. Talk to witnesses [E] and sweep all 5 evidence beacons.");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString OptionalBannerTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString OptionalBannerSubtitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName GrantStoryFlag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	bool bTriggerOnce = true;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	bool HasTriggered() const { return bHasTriggered; }

protected:
	UFUNCTION()
	void HandleZoneOverlap(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

private:
	bool bHasTriggered = false;
};

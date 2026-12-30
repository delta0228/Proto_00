// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ProtoCoreTypes.h"
#include "ProtoHUD.generated.h"

class SProtoTelemetryOverlay;
class SWidget;

USTRUCT()
struct FProtoProjectedHealthSlot
{
	GENERATED_BODY()

	TWeakObjectPtr<AActor> TargetActor;
	FVector2D ScreenPos = FVector2D::ZeroVector;
	float HealthRatio = 1.0f;
	bool bInUse = false;
};

/**
 * Screen-projected Slate/UMG HUD for Proto_00 (ADR: max 40 pooled healthbar slots).
 * Hosts the F1 Telemetry Overlay and bottom 15% HUD safe-zone guide toggle.
 */
UCLASS()
class PROTOUI_API AProtoHUD : public AHUD
{
	GENERATED_BODY()

public:
	AProtoHUD();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;

	UFUNCTION(BlueprintCallable, Category = "Proto|UI")
	void ToggleTelemetryOverlay();

	UFUNCTION(BlueprintCallable, Category = "Proto|UI")
	bool IsTelemetryVisible() const { return bTelemetryVisible; }

private:
	TSharedPtr<SProtoTelemetryOverlay> TelemetryWidget;
	TSharedPtr<SWidget> TelemetryViewportWrapper;
	TArray<FProtoProjectedHealthSlot> HealthBarPool;
	bool bTelemetryVisible = false;
};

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
	float PoiseRatio = 0.0f;
	bool bIsBoss = false;
	bool bIsPrimed = false;
	bool bInUse = false;
};

/**
 * Screen-projected Slate/Canvas HUD for Proto_00 (ADR: max 40 pooled healthbar slots, ZERO WidgetComponent).
 * Hosts F1 Telemetry Overlay, bottom 15% HUD safe-zone guide, 40-slot enemy healthbar pool,
 * and 5-second Death Recap overlay.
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

	UFUNCTION(BlueprintCallable, Category = "Proto|UI")
	int32 GetHealthBarPoolCapacity() const { return HealthBarPool.Num(); }

	UFUNCTION(BlueprintCallable, Category = "Proto|UI")
	int32 GetActiveHealthBarCount() const { return ActiveHealthBarCount; }

private:
	void RefreshHealthBarPool();
	void DrawPooledHealthBars();
	void DrawDeathRecapOverlay();

	TSharedPtr<SProtoTelemetryOverlay> TelemetryWidget;
	TSharedPtr<SWidget> TelemetryViewportWrapper;
	TArray<FProtoProjectedHealthSlot> HealthBarPool;
	int32 ActiveHealthBarCount = 0;
	bool bTelemetryVisible = false;
};

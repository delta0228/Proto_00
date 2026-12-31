// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ProtoCoreTypes.h"
#include "ProtoHUD.generated.h"

class SProtoTelemetryOverlay;
class SWidget;
class UFont;
class UTexture2D;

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
 * Renders all in-engine UI natively inside UE 5.9: 40-slot enemy healthbar pool, top Boss Warden HP/Poise banner,
 * bottom 15% Player Combat HUD, 5-second Death Recap, F1 Telemetry Overlay, and optional read-only bot state export.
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
	void DrawBossBannerHUD();
	void DrawPlayerStatusHUD();
	void DrawDeathRecapOverlay();
	void DrawCutsceneOverlay(float ElapsedSec, const FString& Title, const FString& Subtitle, bool bCanSkip);
	void DrawMorgueInvestigationHUD();
	void DrawStoryNpcMarkersAndBarks();
	void DrawRPGDialogueOverlay();
	void DrawForensicClueInspectionOverlay();
	void DrawStoryChapterBanner();
	void DrawRadioCommsStrip();
	void DrawTacticalPortraitEmblem(float X, float Y, float W, float H, const FString& PortraitCode, const FLinearColor& Accent, bool bIsSpeaking);
	void DrawLigneBox(float X, float Y, float W, float H, const FLinearColor& FillCol, const FLinearColor& AccentCol, float LeftBarW = 5.0f, bool bDrawCornerTicks = true);
	void DrawLigneText(const FString& Text, const FLinearColor& Color, float X, float Y, int32 FontSize = 11, bool bBold = false, bool bOutline = true);
	void DrawWrappedCanvasText(const FString& Text, const FLinearColor& Color, float StartX, float StartY, float MaxWidthPx, float LineHeightPx, int32 FontSize = 11, bool bBold = false);
	void InitializeKoreanRuntimeFont();
	void InitializeDialoguePortraitTextures();
	void DrawMorgueCaseNotebookOverlay();
	void ExportReadOnlyBotStateIfEnabled();

	UPROPERTY(Transient)
	TObjectPtr<UFont> KoreanRuntimeFont;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UTexture2D>> DialoguePortraitTextures;

	TSharedPtr<SProtoTelemetryOverlay> TelemetryWidget;
	TSharedPtr<SWidget> TelemetryViewportWrapper;
	TArray<FProtoProjectedHealthSlot> HealthBarPool;
	int32 ActiveHealthBarCount = 0;
	bool bTelemetryVisible = false;
	bool bBotTelemetryEnabled = false;
	double LastBotExportTimeSec = -1.0;
};

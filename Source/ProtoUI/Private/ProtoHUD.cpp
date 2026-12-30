// Copyright Proto_00. All Rights Reserved.

#include "ProtoHUD.h"
#include "Character/ProtoPlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Telemetry/ProtoTelemetrySubsystem.h"
#include "Widgets/SProtoTelemetryOverlay.h"
#include "Widgets/SWeakWidget.h"

static TAutoConsoleVariable<int32> CVarProtoDebugHudSafeZone(
	TEXT("proto.DebugHudSafeZone"),
	0,
	TEXT("Draw bottom 15% HUD safe-zone guide band for P1-03 verification (0=Off, 1=On)."),
	ECVF_Default);

AProtoHUD::AProtoHUD()
{
	HealthBarPool.SetNum(ProtoADR::MaxHealthBarPoolSlots); // 40 pooled slots
}

void AProtoHUD::BeginPlay()
{
	Super::BeginPlay();

	if (AProtoPlayerController* PC = Cast<AProtoPlayerController>(GetOwningPlayerController()))
	{
		PC->OnToggleTelemetryDelegate.AddUObject(this, &AProtoHUD::ToggleTelemetryOverlay);
	}
}

void AProtoHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bTelemetryVisible && GEngine && GEngine->GameViewport && TelemetryViewportWrapper.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(TelemetryViewportWrapper.ToSharedRef());
	}
	TelemetryViewportWrapper.Reset();
	TelemetryWidget.Reset();
	bTelemetryVisible = false;

	Super::EndPlay(EndPlayReason);
}

void AProtoHUD::DrawHUD()
{
	Super::DrawHUD();

	if (CVarProtoDebugHudSafeZone.GetValueOnGameThread() > 0 && Canvas)
	{
		const float HudBandHeight = Canvas->SizeY * 0.15f;
		const float BandTopY = Canvas->SizeY - HudBandHeight;
		DrawRect(FLinearColor(0.85f, 0.15f, 0.15f, 0.22f), 0.0f, BandTopY, Canvas->SizeX, HudBandHeight);
		DrawLine(0.0f, BandTopY, Canvas->SizeX, BandTopY, FLinearColor(1.0f, 0.35f, 0.25f, 0.9f), 2.0f);
	}
}

void AProtoHUD::ToggleTelemetryOverlay()
{
	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}

	UWorld* World = GetWorld();
	UProtoTelemetrySubsystem* TelemetrySys = World ? World->GetSubsystem<UProtoTelemetrySubsystem>() : nullptr;

	if (!bTelemetryVisible)
	{
		if (TelemetrySys)
		{
			TelemetrySys->SetCollectionEnabled(true);
		}

		SAssignNew(TelemetryWidget, SProtoTelemetryOverlay)
			.TelemetrySubsystem(TelemetrySys);

		TelemetryViewportWrapper = SNew(SWeakWidget).PossiblyNullContent(TelemetryWidget.ToSharedRef());
		GEngine->GameViewport->AddViewportWidgetContent(TelemetryViewportWrapper.ToSharedRef(), 100);
		bTelemetryVisible = true;
	}
	else
	{
		if (TelemetryViewportWrapper.IsValid())
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(TelemetryViewportWrapper.ToSharedRef());
		}
		TelemetryViewportWrapper.Reset();
		TelemetryWidget.Reset();

		if (TelemetrySys)
		{
			TelemetrySys->SetCollectionEnabled(false);
		}
		bTelemetryVisible = false;
	}
}

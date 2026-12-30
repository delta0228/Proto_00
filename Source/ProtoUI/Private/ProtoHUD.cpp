// Copyright Proto_00. All Rights Reserved.

#include "ProtoHUD.h"
#include "AbilitySystemComponent.h"
#include "Boss/ProtoBossCharacter.h"
#include "Character/ProtoEnemyCharacter.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Character/ProtoPlayerController.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GAS/ProtoAttributeSet.h"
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

	RefreshHealthBarPool();
	DrawPooledHealthBars();
	DrawDeathRecapOverlay();

	if (CVarProtoDebugHudSafeZone.GetValueOnGameThread() > 0 && Canvas)
	{
		const float HudBandHeight = Canvas->SizeY * 0.15f;
		const float BandTopY = Canvas->SizeY - HudBandHeight;
		DrawRect(FLinearColor(0.85f, 0.15f, 0.15f, 0.22f), 0.0f, BandTopY, Canvas->SizeX, HudBandHeight);
		DrawLine(0.0f, BandTopY, Canvas->SizeX, BandTopY, FLinearColor(1.0f, 0.35f, 0.25f, 0.9f), 2.0f);
	}
}

void AProtoHUD::RefreshHealthBarPool()
{
	ActiveHealthBarCount = 0;
	for (FProtoProjectedHealthSlot& Slot : HealthBarPool)
	{
		Slot.bInUse = false;
		Slot.TargetActor = nullptr;
	}

	UWorld* World = GetWorld();
	APlayerController* PC = GetOwningPlayerController();
	if (!World || !PC || !Canvas)
	{
		return;
	}

	for (TActorIterator<AProtoEnemyCharacter> It(World); It && ActiveHealthBarCount < HealthBarPool.Num(); ++It)
	{
		AProtoEnemyCharacter* Enemy = *It;
		if (!IsValid(Enemy))
		{
			continue;
		}

		const bool bIsBoss = Enemy->IsA<AProtoBossCharacter>();
		const FVector HeadWorldPos = Enemy->GetActorLocation() + FVector(0.0, 0.0, bIsBoss ? 255.0 : 125.0);
		FVector2D ScreenPos;
		if (!PC->ProjectWorldLocationToScreen(HeadWorldPos, ScreenPos, true))
		{
			continue;
		}
		if (ScreenPos.X < 0.0 || ScreenPos.X > Canvas->SizeX || ScreenPos.Y < 0.0 || ScreenPos.Y > Canvas->SizeY)
		{
			continue;
		}

		float HpRatio = 1.0f;
		if (UAbilitySystemComponent* ASC = Enemy->GetAbilitySystemComponent())
		{
			if (const UProtoAttributeSet* Attrs = ASC->GetSet<UProtoAttributeSet>())
			{
				HpRatio = FMath::Clamp(Attrs->GetHealth() / FMath::Max(Attrs->GetMaxHealth(), 1.0f), 0.0f, 1.0f);
			}
		}
		if (HpRatio <= 0.0f)
		{
			continue;
		}

		FProtoProjectedHealthSlot& Slot = HealthBarPool[ActiveHealthBarCount++];
		Slot.TargetActor = Enemy;
		Slot.ScreenPos = ScreenPos;
		Slot.HealthRatio = HpRatio;
		Slot.bIsBoss = bIsBoss;
		if (const UProtoPoiseComponent* Poise = Enemy->GetPoiseComponent())
		{
			Slot.PoiseRatio = Poise->GetHeavyStunRatio();
			Slot.bIsPrimed = Poise->IsPrimed();
		}
		Slot.bInUse = true;
	}
}

void AProtoHUD::DrawPooledHealthBars()
{
	if (!Canvas)
	{
		return;
	}

	for (int32 i = 0; i < ActiveHealthBarCount; ++i)
	{
		const FProtoProjectedHealthSlot& Slot = HealthBarPool[i];
		if (!Slot.bInUse)
		{
			continue;
		}

		const float BarW = Slot.bIsBoss ? 120.0f : 56.0f;
		const float BarH = Slot.bIsBoss ? 10.0f : 6.0f;
		const float X = Slot.ScreenPos.X - BarW * 0.5f;
		const float Y = Slot.ScreenPos.Y;

		// Crisp dark OVA frame + high-contrast military crimson fill + amber poise gauge
		DrawRect(FLinearColor(0.02f, 0.03f, 0.05f, 0.88f), X - 1.0f, Y - 1.0f, BarW + 2.0f, BarH + 5.0f);
		DrawRect(FLinearColor(0.78f, 0.14f, 0.14f, 0.95f), X, Y, BarW * Slot.HealthRatio, BarH);
		const FLinearColor PoiseColor = Slot.bIsPrimed
			? FLinearColor(1.0f, 0.82f, 0.12f, 0.95f)
			: FLinearColor(0.32f, 0.68f, 0.92f, 0.85f);
		DrawRect(PoiseColor, X, Y + BarH + 1.0f, BarW * Slot.PoiseRatio, 2.0f);
	}
}

void AProtoHUD::DrawDeathRecapOverlay()
{
	if (!Canvas)
	{
		return;
	}
	const APlayerController* PC = GetOwningPlayerController();
	const AProtoPlayerCharacter* PlayerChar = PC ? Cast<AProtoPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar || !PlayerChar->IsDead())
	{
		return;
	}

	TArray<FProtoDamageLogEntry> Entries;
	PlayerChar->GetRecentDeathRecap(Entries, 5.0f);

	const float BoxW = 460.0f;
	const float BoxH = 60.0f + FMath::Max(1, Entries.Num()) * 20.0f;
	const float BoxX = (Canvas->SizeX - BoxW) * 0.5f;
	const float BoxY = Canvas->SizeY * 0.25f;

	DrawRect(FLinearColor(0.03f, 0.04f, 0.07f, 0.88f), BoxX, BoxY, BoxW, BoxH);
	DrawText(TEXT("UNIT DESTROYED — 5s DEATH RECAP (RESPAWNING...)"), FLinearColor(0.95f, 0.25f, 0.22f, 1.0f), BoxX + 14.0f, BoxY + 12.0f);

	float LineY = BoxY + 38.0f;
	for (const FProtoDamageLogEntry& Entry : Entries)
	{
		const FString Line = FString::Printf(
			TEXT("%s [%s] -> ES: -%.0f | HP: -%.0f%s"),
			*Entry.SourceName,
			*Entry.AttackId.ToString(),
			Entry.DamageToES,
			Entry.DamageToHP,
			Entry.bWasCrit ? TEXT(" (CRIT)") : TEXT(""));
		DrawText(Line, FLinearColor(0.88f, 0.92f, 0.98f, 1.0f), BoxX + 16.0f, LineY);
		LineY += 20.0f;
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

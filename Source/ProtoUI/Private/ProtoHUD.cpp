// Copyright Proto_00. All Rights Reserved.

#include "ProtoHUD.h"
#include "AbilitySystemComponent.h"
#include "Boss/ProtoBossCharacter.h"
#include "Character/ProtoEnemyCharacter.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Character/ProtoPlayerController.h"
#include "CanvasItem.h"
#include "Cinematics/ProtoCutsceneSubsystem.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "Game/ProtoGameStateBase.h"
#include "GAS/ProtoAttributeSet.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformFileManager.h"
#include "Investigation/ProtoClueInteractable.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProtoGameplayTags.h"
#include "Story/ProtoStoryNPC.h"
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

	bBotTelemetryEnabled = FParse::Param(FCommandLine::Get(), TEXT("ProtoBotTelemetry"));
	InitializeKoreanRuntimeFont();
	InitializeDialoguePortraitTextures();

	if (AProtoPlayerController* PC = Cast<AProtoPlayerController>(GetOwningPlayerController()))
	{
		PC->OnToggleTelemetryDelegate.AddUObject(this, &AProtoHUD::ToggleTelemetryOverlay);
	}
}

void AProtoHUD::InitializeKoreanRuntimeFont()
{
	if (KoreanRuntimeFont)
	{
		return;
	}

	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	FString RegularPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Fonts/malgun.ttf")));
	FString BoldPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Fonts/malgunbd.ttf")));

	if (!PlatformFile.FileExists(*RegularPath))
	{
		RegularPath = TEXT("C:/Windows/Fonts/malgun.ttf");
	}
	if (!PlatformFile.FileExists(*BoldPath))
	{
		BoldPath = TEXT("C:/Windows/Fonts/malgunbd.ttf");
	}
	if (!PlatformFile.FileExists(*RegularPath) && !PlatformFile.FileExists(*BoldPath))
	{
		return;
	}
	if (!PlatformFile.FileExists(*RegularPath))
	{
		RegularPath = BoldPath;
	}
	if (!PlatformFile.FileExists(*BoldPath))
	{
		BoldPath = RegularPath;
	}

	KoreanRuntimeFont = NewObject<UFont>(this, TEXT("ProtoKoreanLigneClaireFont"));
	if (!KoreanRuntimeFont)
	{
		return;
	}
	KoreanRuntimeFont->FontCacheType = EFontCacheType::Runtime;
	FCompositeFont& CompFont = KoreanRuntimeFont->GetMutableInternalCompositeFont();
	CompFont.DefaultTypeface.Fonts.Reset();
	CompFont.DefaultTypeface.Fonts.Add(
		FTypefaceEntry(FName(TEXT("Regular")), RegularPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
	CompFont.DefaultTypeface.Fonts.Add(
		FTypefaceEntry(FName(TEXT("Bold")), BoldPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
}

void AProtoHUD::DrawLigneBox(
	float X,
	float Y,
	float W,
	float H,
	const FLinearColor& FillCol,
	const FLinearColor& AccentCol,
	float LeftBarW,
	bool bDrawCornerTicks)
{
	if (!Canvas)
	{
		return;
	}

	const FLinearColor InkBlack(0.012f, 0.016f, 0.024f, FMath::Clamp(FillCol.A + 0.06f, 0.0f, 1.0f));

	// 1. Ligne Claire hard offset comic ink drop-shadow (+4px, +4px)
	DrawRect(FLinearColor(0.008f, 0.012f, 0.018f, 0.68f * FillCol.A), X + 4.0f, Y + 4.0f, W, H);

	// 2. Matte industrial cel panel fill
	DrawRect(FillCol, X, Y, W, H);

	// 3. Bold 2.0px comic ink outer outline on all 4 edges
	DrawLine(X, Y, X + W, Y, InkBlack, 2.2f);
	DrawLine(X, Y + H, X + W, Y + H, InkBlack, 2.2f);
	DrawLine(X, Y, X, Y + H, InkBlack, 2.2f);
	DrawLine(X + W, Y, X + W, Y + H, InkBlack, 2.2f);

	// 4. Crisp colored military-industrial accent bar + subtle inner technical hairline
	if (LeftBarW > 0.5f)
	{
		DrawRect(AccentCol, X + 2.0f, Y + 2.0f, LeftBarW, H - 4.0f);
		DrawLine(X + 2.0f + LeftBarW, Y + 2.0f, X + 2.0f + LeftBarW, Y + H - 2.0f, InkBlack, 1.2f);
	}
	DrawLine(X + 2.0f, Y + 2.0f, X + W - 2.0f, Y + 2.0f, FLinearColor(AccentCol.R, AccentCol.G, AccentCol.B, 0.85f * AccentCol.A), 1.5f);

	// 5. Patlabor / GITS technical drafting corner brackets
	if (bDrawCornerTicks && W >= 140.0f && H >= 42.0f)
	{
		const FLinearColor TickCol(AccentCol.R, AccentCol.G, AccentCol.B, 0.72f * AccentCol.A);
		const float T = 8.0f;
		DrawLine(X + W - T - 4.0f, Y + 5.0f, X + W - 5.0f, Y + 5.0f, TickCol, 1.2f);
		DrawLine(X + W - 5.0f, Y + 5.0f, X + W - 5.0f, Y + 5.0f + T, TickCol, 1.2f);
		DrawLine(X + W - T - 4.0f, Y + H - 5.0f, X + W - 5.0f, Y + H - 5.0f, TickCol, 1.2f);
		DrawLine(X + W - 5.0f, Y + H - 5.0f - T, X + W - 5.0f, Y + H - 5.0f, TickCol, 1.2f);
	}
}

void AProtoHUD::DrawLigneText(
	const FString& Text,
	const FLinearColor& Color,
	float X,
	float Y,
	int32 FontSize,
	bool bBold,
	bool bOutline)
{
	if (!Canvas || Text.IsEmpty())
	{
		return;
	}

	if (!KoreanRuntimeFont)
	{
		DrawText(Text, Color, X, Y, nullptr, static_cast<float>(FontSize) / 11.0f);
		return;
	}

	FSlateFontInfo FontInfo(KoreanRuntimeFont, FontSize, bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	if (bOutline)
	{
		FontInfo.OutlineSettings.OutlineSize = 1;
		FontInfo.OutlineSettings.OutlineColor = FLinearColor(0.01f, 0.014f, 0.020f, 0.92f * Color.A);
	}

	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), FontInfo, Color);
	Item.EnableShadow(FLinearColor(0.01f, 0.014f, 0.022f, 0.65f * Color.A), FVector2D(1.0f, 1.0f));
	Canvas->DrawItem(Item);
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

	UWorld* World = GetWorld();
	const UProtoCutsceneSubsystem* CutsceneSub = World ? World->GetSubsystem<UProtoCutsceneSubsystem>() : nullptr;
	const AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	const bool bCutsceneActive = (CutsceneSub && CutsceneSub->IsCutsceneActive())
		|| (GS && GS->IsBossIntroCutsceneActive());

	if (bCutsceneActive)
	{
		const float Elapsed = CutsceneSub ? CutsceneSub->GetCutsceneElapsedSec() : (GS ? GS->GetBossIntroCutsceneElapsedSec() : 0.0f);
		const FString Title = (GS && !GS->GetActiveCutsceneTitle().IsEmpty())
			? GS->GetActiveCutsceneTitle()
			: TEXT("HEAVY MOBILE UNIT // MECHA WARDEN");
		const FString Subtitle = (GS && !GS->GetActiveCutsceneSubtitle().IsEmpty())
			? GS->GetActiveCutsceneSubtitle()
			: TEXT("CLASS: 450CM ASSAULT FRAME  //  SECTOR-07 HANGAR BAY");
		const bool bCanSkip = CutsceneSub ? CutsceneSub->CanAcceptSkipInput() : (Elapsed >= 0.40f);
		DrawCutsceneOverlay(Elapsed, Title, Subtitle, bCanSkip);
		ExportReadOnlyBotStateIfEnabled();
		return;
	}

	const AProtoPlayerController* ProtoPC = Cast<AProtoPlayerController>(GetOwningPlayerController());
	if (ProtoPC && ProtoPC->IsClueInspectionActive())
	{
		// Mode 3: Forensic Evidence Close-Up Mode (3D clue scan + live bespoke forensic diagram!)
		DrawForensicClueInspectionOverlay();
		ExportReadOnlyBotStateIfEnabled();
		return;
	}
	if (ProtoPC && ProtoPC->IsDialogueActive())
	{
		// Mode 2: Over-the-Shoulder RPG Dialogue Mode (clean framing, zero combat clutter)
		DrawStoryChapterBanner();
		DrawRPGDialogueOverlay();
		ExportReadOnlyBotStateIfEnabled();
		return;
	}

	RefreshHealthBarPool();
	DrawPooledHealthBars();
	DrawBossBannerHUD();
	DrawPlayerStatusHUD();
	DrawMorgueInvestigationHUD();
	DrawStoryNpcMarkersAndBarks();
	DrawRadioCommsStrip();
	DrawStoryChapterBanner();
	DrawMorgueCaseNotebookOverlay();
	DrawDeathRecapOverlay();
	ExportReadOnlyBotStateIfEnabled();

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

	// Keep the Clamp-07 RPG investigation hub clean (hide enemy HP bars until combat confrontation begins)
	if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
	{
		if (GS->IsMorgueInvestigationHoldActive())
		{
			return;
		}
	}

	for (TActorIterator<AProtoEnemyCharacter> It(World); It && ActiveHealthBarCount < HealthBarPool.Num(); ++It)
	{
		AProtoEnemyCharacter* Enemy = *It;
		if (!IsValid(Enemy) || Enemy->IsDead())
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

void AProtoHUD::DrawBossBannerHUD()
{
	UWorld* World = GetWorld();
	if (!Canvas || !World)
	{
		return;
	}

	// Hide Boss HP banner while player is still in peaceful RPG investigation/deduction before boss confrontation
	if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
	{
		if (GS->IsMorgueInvestigationHoldActive())
		{
			return;
		}
	}

	AProtoBossCharacter* ActiveBoss = nullptr;
	for (TActorIterator<AProtoBossCharacter> It(World); It; ++It)
	{
		if (IsValid(*It) && !(*It)->IsDead())
		{
			ActiveBoss = *It;
			break;
		}
	}
	if (!ActiveBoss)
	{
		return;
	}

	float Hp = 1.0f, MaxHp = 1.0f;
	if (UAbilitySystemComponent* ASC = ActiveBoss->GetAbilitySystemComponent())
	{
		if (const UProtoAttributeSet* Attrs = ASC->GetSet<UProtoAttributeSet>())
		{
			Hp = Attrs->GetHealth();
			MaxHp = FMath::Max(Attrs->GetMaxHealth(), 1.0f);
		}
	}
	const float HpRatio = FMath::Clamp(Hp / MaxHp, 0.0f, 1.0f);
	float PoiseRatio = 0.0f;
	bool bHeavyStunned = false;
	bool bPrimed = false;
	if (const UProtoPoiseComponent* Poise = ActiveBoss->GetPoiseComponent())
	{
		PoiseRatio = Poise->GetHeavyStunRatio();
		bHeavyStunned = Poise->IsHeavyStunned();
		bPrimed = Poise->IsPrimed();
	}

	const float BoxW = 420.0f;
	const float BoxH = 54.0f;
	const float BoxX = (Canvas->SizeX - BoxW) * 0.5f;
	const float BoxY = 16.0f;

	DrawRect(FLinearColor(0.03f, 0.04f, 0.07f, 0.84f), BoxX, BoxY, BoxW, BoxH);
	DrawLine(BoxX, BoxY, BoxX + BoxW, BoxY, FLinearColor(0.88f, 0.18f, 0.20f, 0.9f), 2.0f);

	const FString Title = FString::Printf(
		TEXT("BOSS: MECHA WARDEN [PHASE %d]  %.0f / %.0f"),
		ActiveBoss->GetCurrentPhase(),
		Hp,
		MaxHp);
	DrawText(Title, FLinearColor(0.98f, 0.86f, 0.86f, 1.0f), BoxX + 12.0f, BoxY + 6.0f);

	const float InnerW = BoxW - 24.0f;
	DrawRect(FLinearColor(0.16f, 0.06f, 0.08f, 0.95f), BoxX + 12.0f, BoxY + 26.0f, InnerW, 12.0f);
	DrawRect(FLinearColor(0.84f, 0.12f, 0.16f, 0.98f), BoxX + 12.0f, BoxY + 26.0f, InnerW * HpRatio, 12.0f);

	DrawRect(FLinearColor(0.12f, 0.10f, 0.06f, 0.95f), BoxX + 12.0f, BoxY + 41.0f, InnerW, 6.0f);
	const FLinearColor PoiseCol = bHeavyStunned
		? FLinearColor(1.0f, 0.86f, 0.10f, 1.0f)
		: (bPrimed ? FLinearColor(1.0f, 0.58f, 0.08f, 0.98f) : FLinearColor(0.90f, 0.65f, 0.25f, 0.9f));
	DrawRect(PoiseCol, BoxX + 12.0f, BoxY + 41.0f, InnerW * PoiseRatio, 6.0f);

	if (bHeavyStunned)
	{
		DrawRect(FLinearColor(0.75f, 0.45f, 0.02f, 0.88f), BoxX + 50.0f, BoxY + BoxH + 6.0f, BoxW - 100.0f, 22.0f);
		DrawText(TEXT("HEAVY STUN! POISE BROKEN"), FLinearColor::White, BoxX + 120.0f, BoxY + BoxH + 10.0f);
	}
	else if (ActiveBoss->IsActiveAttackUnblockable())
	{
		DrawRect(FLinearColor(0.72f, 0.05f, 0.08f, 0.90f), BoxX + 40.0f, BoxY + BoxH + 6.0f, BoxW - 80.0f, 22.0f);
		DrawText(TEXT("! UNBLOCKABLE RED-FLASH SLAM !"), FLinearColor::White, BoxX + 98.0f, BoxY + BoxH + 10.0f);
	}
}

void AProtoHUD::DrawPlayerStatusHUD()
{
	if (!Canvas)
	{
		return;
	}
	// UI Diet (#5): Hide Combat HUD (HP/ES/EN/weapons) during peaceful crime-scene investigation!
	if (const UWorld* World = GetWorld())
	{
		if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
		{
			if (GS->IsMorgueInvestigationHoldActive() || GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::MissionCleared)
			{
				return;
			}
		}
	}
	const APlayerController* PC = GetOwningPlayerController();
	const AProtoPlayerCharacter* PlayerChar = PC ? Cast<AProtoPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar)
	{
		return;
	}

	float Hp = 1000.0f, MaxHp = 1000.0f, Es = 0.0f, MaxEs = 200.0f, Mana = 200.0f, MaxMana = 200.0f;
	FString StateStr = TEXT("COMBAT");
	FLinearColor StateCol(0.68f, 0.78f, 0.86f, 1.0f);

	if (UAbilitySystemComponent* ASC = PlayerChar->GetAbilitySystemComponent())
	{
		if (const UProtoAttributeSet* Attrs = ASC->GetSet<UProtoAttributeSet>())
		{
			Hp = Attrs->GetHealth();
			MaxHp = FMath::Max(Attrs->GetMaxHealth(), 1.0f);
			Es = Attrs->GetEnergyShield();
			MaxEs = FMath::Max(Attrs->GetMaxEnergyShield(), 1.0f);
			Mana = Attrs->GetMana();
			MaxMana = FMath::Max(Attrs->GetMaxMana(), 1.0f);
		}
		if (ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Dead))
		{
			StateStr = TEXT("DESTROYED");
			StateCol = FLinearColor(0.95f, 0.22f, 0.22f, 1.0f);
		}
		else if (ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_HeavyStun))
		{
			StateStr = TEXT("HEAVY STUN (3.0s)");
			StateCol = FLinearColor(1.0f, 0.72f, 0.12f, 1.0f);
		}
		else if (ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Evading))
		{
			StateStr = TEXT("EVADING [52.9% I-FRAME]");
			StateCol = FLinearColor(0.32f, 0.96f, 0.88f, 1.0f);
		}
		else if (ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Sprinting))
		{
			StateStr = TEXT("SPRINTING (+50% / 600cm/s)");
			StateCol = FLinearColor(0.98f, 0.88f, 0.35f, 1.0f);
		}
		else if (ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_DodgeRolling))
		{
			StateStr = TEXT("DODGE RECOVERY");
			StateCol = FLinearColor(0.55f, 0.85f, 0.98f, 1.0f);
		}
	}

	// Bottom 15% HUD safe-zone panel rendered natively by UE 5.9 Canvas
	const float PanelW = FMath::Min(880.0f, Canvas->SizeX - 40.0f);
	const float PanelH = 68.0f;
	const float PanelX = (Canvas->SizeX - PanelW) * 0.5f;
	const float PanelY = Canvas->SizeY - PanelH - 14.0f;

	DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.82f), PanelX, PanelY, PanelW, PanelH);
	DrawLine(PanelX, PanelY, PanelX + PanelW, PanelY, FLinearColor(0.30f, 0.78f, 0.96f, 0.85f), 2.0f);

	DrawText(TEXT("RX-00 MOBILE ARMOR [UE 5.9 LIVE GAS]"), FLinearColor(0.80f, 0.94f, 1.0f, 1.0f), PanelX + 14.0f, PanelY + 7.0f);
	DrawText(FString::Printf(TEXT("STATE: %s"), *StateStr), StateCol, PanelX + 350.0f, PanelY + 7.0f);

	// HP + ES + Mana bars
	DrawRect(FLinearColor(0.09f, 0.14f, 0.20f, 0.95f), PanelX + 14.0f, PanelY + 30.0f, 220.0f, 15.0f);
	DrawRect(FLinearColor(0.16f, 0.78f, 0.68f, 0.95f), PanelX + 14.0f, PanelY + 30.0f, 220.0f * FMath::Clamp(Hp / MaxHp, 0.0f, 1.0f), 15.0f);
	DrawText(FString::Printf(TEXT("HP %.0f/%.0f"), Hp, MaxHp), FLinearColor(0.02f, 0.05f, 0.08f, 1.0f), PanelX + 68.0f, PanelY + 30.0f);

	DrawRect(FLinearColor(0.09f, 0.14f, 0.22f, 0.95f), PanelX + 244.0f, PanelY + 30.0f, 120.0f, 15.0f);
	DrawRect(FLinearColor(0.45f, 0.82f, 1.0f, 0.95f), PanelX + 244.0f, PanelY + 30.0f, 120.0f * FMath::Clamp(Es / MaxEs, 0.0f, 1.0f), 15.0f);
	DrawText(FString::Printf(TEXT("ES %.0f"), Es), FLinearColor(0.02f, 0.05f, 0.08f, 1.0f), PanelX + 278.0f, PanelY + 30.0f);

	DrawRect(FLinearColor(0.09f, 0.14f, 0.22f, 0.95f), PanelX + 374.0f, PanelY + 30.0f, 150.0f, 15.0f);
	DrawRect(FLinearColor(0.22f, 0.52f, 0.98f, 0.95f), PanelX + 374.0f, PanelY + 30.0f, 150.0f * FMath::Clamp(Mana / MaxMana, 0.0f, 1.0f), 15.0f);
	DrawText(FString::Printf(TEXT("EN %.0f/%.0f"), Mana, MaxMana), FLinearColor::White, PanelX + 410.0f, PanelY + 30.0f);

	DrawText(TEXT("[WASD] Move  [LMB] Beam Slash  [RMB] 3D Bolt  [SPACE] Dodge/Sprint  [F1] Telemetry"), FLinearColor(0.68f, 0.82f, 0.92f, 0.95f), PanelX + 14.0f, PanelY + 50.0f);

	if (bBotTelemetryEnabled)
	{
		DrawRect(FLinearColor(0.05f, 0.10f, 0.16f, 0.82f), Canvas->SizeX - 280.0f, 16.0f, 264.0f, 24.0f);
		DrawText(TEXT("INPUT: REAL-TIME REACTIVE OS BOT"), FLinearColor(1.0f, 0.84f, 0.25f, 1.0f), Canvas->SizeX - 270.0f, 21.0f);
	}
}

void AProtoHUD::ExportReadOnlyBotStateIfEnabled()
{
	if (!bBotTelemetryEnabled || !Canvas)
	{
		return;
	}
	UWorld* World = GetWorld();
	APlayerController* PC = GetOwningPlayerController();
	AProtoPlayerCharacter* PlayerChar = PC ? Cast<AProtoPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!World || !PC || !PlayerChar)
	{
		return;
	}

	const double NowSec = World->GetTimeSeconds();
	if ((NowSec - LastBotExportTimeSec) < 0.04) // ~25 Hz read-only observation snapshot
	{
		return;
	}
	LastBotExportTimeSec = NowSec;

	const FVector PPos = PlayerChar->GetActorLocation();
	FVector2D PScreen = FVector2D::ZeroVector;
	PC->ProjectWorldLocationToScreen(PPos, PScreen, true);

	float PlayerHp = 1000.0f, PlayerMana = 200.0f;
	bool bEvading = false, bDodging = false;
	if (UAbilitySystemComponent* ASC = PlayerChar->GetAbilitySystemComponent())
	{
		if (const UProtoAttributeSet* Attrs = ASC->GetSet<UProtoAttributeSet>())
		{
			PlayerHp = Attrs->GetHealth();
			PlayerMana = Attrs->GetMana();
		}
		bEvading = ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Evading);
		bDodging = ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_DodgeRolling);
	}

	// Collect nearest live enemies (sorted by distance, top 8)
	struct FEnemySnap
	{
		float Dist;
		FVector Pos;
		FVector2D Screen;
		bool bBoss;
		bool bAttacking;
		float Hp;
	};
	TArray<FEnemySnap> Enemies;
	for (TActorIterator<AProtoEnemyCharacter> It(World); It; ++It)
	{
		AProtoEnemyCharacter* E = *It;
		if (!IsValid(E) || E->IsDead())
		{
			continue;
		}
		FEnemySnap S;
		S.Pos = E->GetActorLocation();
		S.Dist = FVector::Dist2D(PPos, S.Pos);
		PC->ProjectWorldLocationToScreen(S.Pos + FVector(0, 0, 50), S.Screen, true);
		const AProtoBossCharacter* Boss = Cast<AProtoBossCharacter>(E);
		S.bBoss = (Boss != nullptr);
		S.bAttacking = Boss && Boss->IsAttackInProgress();
		S.Hp = 100.0f;
		if (UAbilitySystemComponent* EASC = E->GetAbilitySystemComponent())
		{
			if (const UProtoAttributeSet* EAttrs = EASC->GetSet<UProtoAttributeSet>())
			{
				S.Hp = EAttrs->GetHealth();
			}
		}
		Enemies.Add(S);
	}
	Enemies.Sort([](const FEnemySnap& A, const FEnemySnap& B) { return A.Dist < B.Dist; });
	if (Enemies.Num() > 8)
	{
		Enemies.SetNum(8);
	}

	// Collect active Boss Telegraphs
	FString TeleJson = TEXT("[]");
	TArray<FString> TeleItems;
	for (TActorIterator<AProtoTelegraphActor> It(World); It; ++It)
	{
		AProtoTelegraphActor* T = *It;
		if (!IsValid(T))
		{
			continue;
		}
		const FVector TLoc = T->GetActorLocation();
		const float Rad = T->GetHitboxSpec().RadiusCm;
		const float DistP = FVector::Dist2D(PPos, TLoc);
		TeleItems.Add(FString::Printf(
			TEXT("{\"x\":%.1f,\"y\":%.1f,\"r\":%.1f,\"prog\":%.3f,\"dist\":%.1f,\"inside\":%s}"),
			TLoc.X, TLoc.Y, Rad, T->GetNormalizedProgress(), DistP,
			(DistP <= Rad + 45.0f) ? TEXT("true") : TEXT("false")));
	}
	if (TeleItems.Num() > 0)
	{
		TeleJson = TEXT("[") + FString::Join(TeleItems, TEXT(",")) + TEXT("]");
	}

	TArray<FString> EnemyItems;
	for (const FEnemySnap& S : Enemies)
	{
		EnemyItems.Add(FString::Printf(
			TEXT("{\"x\":%.1f,\"y\":%.1f,\"sx\":%.1f,\"sy\":%.1f,\"dist\":%.1f,\"boss\":%s,\"atk\":%s,\"hp\":%.1f}"),
			S.Pos.X, S.Pos.Y, S.Screen.X, S.Screen.Y, S.Dist,
			S.bBoss ? TEXT("true") : TEXT("false"),
			S.bAttacking ? TEXT("true") : TEXT("false"),
			S.Hp));
	}
	const FString EnemyJson = TEXT("[") + FString::Join(EnemyItems, TEXT(",")) + TEXT("]");

	const UProtoCutsceneSubsystem* CutsceneSub = World->GetSubsystem<UProtoCutsceneSubsystem>();
	const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>();
	const bool bCutsceneActive = (CutsceneSub && CutsceneSub->IsCutsceneActive())
		|| (GS && GS->IsBossIntroCutsceneActive());

	const FString Payload = FString::Printf(
		TEXT("{\"t\":%.3f,\"w\":%d,\"h\":%d,\"cutscene\":%s,\"px\":%.1f,\"py\":%.1f,\"psx\":%.1f,\"psy\":%.1f,\"hp\":%.1f,\"mana\":%.1f,\"evading\":%s,\"dodging\":%s,\"dead\":%s,\"enemies\":%s,\"telegraphs\":%s}"),
		NowSec,
		Canvas->SizeX, Canvas->SizeY,
		bCutsceneActive ? TEXT("true") : TEXT("false"),
		PPos.X, PPos.Y, PScreen.X, PScreen.Y,
		PlayerHp, PlayerMana,
		bEvading ? TEXT("true") : TEXT("false"),
		bDodging ? TEXT("true") : TEXT("false"),
		PlayerChar->IsDead() ? TEXT("true") : TEXT("false"),
		*EnemyJson,
		*TeleJson);

	const FString OutPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("LiveBotState.json"));
	const FString TmpPath = OutPath + TEXT(".tmp");
	if (FFileHelper::SaveStringToFile(Payload, *TmpPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		IFileManager::Get().Move(*OutPath, *TmpPath, true, true, false, true);
	}
}

void AProtoHUD::DrawCutsceneOverlay(float ElapsedSec, const FString& Title, const FString& Subtitle, bool bCanSkip)
{
	if (!Canvas)
	{
		return;
	}

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;

	// Single 2.39:1 CinemaScope letterbox (CineCameraComponent::bConstrainAspectRatio is strictly FALSE to avoid double black bars).
	// On 21:9 or 32:9 ultra-wide displays, BarH clamps to 0 automatically.
	const float TargetActiveH = W / 2.39f;
	const float BarH = FMath::Max(0.0f, (H - TargetActiveH) * 0.5f);
	if (BarH > 1.0f)
	{
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 1.0f), 0.0f, 0.0f, W, BarH);
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 1.0f), 0.0f, H - BarH, W, BarH);
		// Subtle 1px OVA military cyan hairline framing the scope viewport
		DrawLine(0.0f, BarH, W, BarH, FLinearColor(0.24f, 0.44f, 0.58f, 0.55f), 1.0f);
		DrawLine(0.0f, H - BarH, W, H - BarH, FLinearColor(0.24f, 0.44f, 0.58f, 0.55f), 1.0f);
	}

	// 80s-90s Military Mecha OVA Boss Reveal Title Plate during Cut 4 Standoff (3.85s..5.55s)
	if (ElapsedSec >= 3.85f && ElapsedSec <= 5.55f)
	{
		float Alpha = 1.0f;
		if (ElapsedSec < 4.10f)
		{
			Alpha = (ElapsedSec - 3.85f) / 0.25f;
		}
		else if (ElapsedSec > 5.25f)
		{
			Alpha = (5.55f - ElapsedSec) / 0.30f;
		}
		Alpha = FMath::Clamp(Alpha, 0.0f, 1.0f);

		const float PlateW = FMath::Min(540.0f, W - 80.0f);
		const float PlateH = 74.0f;
		const float PlateX = 48.0f;
		const float PlateY = H - BarH - PlateH - 22.0f;

		DrawRect(FLinearColor(0.02f, 0.04f, 0.07f, 0.84f * Alpha), PlateX, PlateY, PlateW, PlateH);
		// High-contrast military crimson alert stripe on the left edge
		DrawRect(FLinearColor(0.92f, 0.14f, 0.16f, 0.98f * Alpha), PlateX, PlateY, 5.0f, PlateH);
		DrawLine(PlateX, PlateY, PlateX + PlateW, PlateY, FLinearColor(0.92f, 0.18f, 0.20f, 0.85f * Alpha), 1.5f);

		DrawText(
			TEXT("ALERT // HOSTILE HEAVY FRAME DETECTED"),
			FLinearColor(1.0f, 0.34f, 0.28f, Alpha),
			PlateX + 16.0f,
			PlateY + 8.0f,
			nullptr,
			1.0f);
		DrawText(
			Title,
			FLinearColor(0.96f, 0.98f, 1.0f, Alpha),
			PlateX + 16.0f,
			PlateY + 28.0f,
			nullptr,
			1.35f);
		DrawText(
			Subtitle,
			FLinearColor(0.68f, 0.82f, 0.92f, Alpha),
			PlateX + 16.0f,
			PlateY + 52.0f,
			nullptr,
			0.95f);
	}

	// Skip hint in lower-right letterbox band (appears only after configurable SkipGraceDelaySec)
	if (bCanSkip)
	{
		const float HintY = (BarH >= 28.0f) ? (H - BarH + (BarH - 18.0f) * 0.5f) : (H - 32.0f);
		DrawText(
			TEXT("[ESC / SPACE] SKIP"),
			FLinearColor(0.76f, 0.86f, 0.94f, 0.88f),
			W - 180.0f,
			HintY);
	}

	if (bBotTelemetryEnabled)
	{
		const float BadgeY = (BarH >= 28.0f) ? ((BarH - 18.0f) * 0.5f) : 12.0f;
		DrawText(
			FString::Printf(TEXT("UE 5.9 LIVE SEQUENCER // %.2fs / 6.50s"), ElapsedSec),
			FLinearColor(0.88f, 0.82f, 0.45f, 0.85f),
			W - 315.0f,
			BadgeY);
	}
}

void AProtoHUD::DrawMorgueInvestigationHUD()
{
	UWorld* World = GetWorld();
	APlayerController* PC = GetOwningPlayerController();
	const AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (!Canvas || !World || !PC || !GS || !GS->IsMorgueMissionActive())
	{
		return;
	}

	const EProtoMorgueMissionPhase Phase = GS->GetMorgueMissionPhase();
	const int32 Found = GS->GetCollectedClueCount();
	const int32 Total = GS->GetTotalRequiredClues();
	const int32 Witnesses = GS->GetInterviewedWitnessCount();
	const int32 ActIdx = GS->GetStoryActIndex();

	// 1. Compact Top-Left Imperial Investigation Bureau Strip (UI Diet: 1 objective line + counts only!)
	const float BoxX = 20.0f;
	const float BoxY = 18.0f;
	const float BoxW = 410.0f;
	const float BoxH = 58.0f;
	const FLinearColor IndustrialSlate(0.06f, 0.088f, 0.112f, 0.88f);
	const FLinearColor HazardOchre(0.86f, 0.64f, 0.16f, 1.0f);
	DrawLigneBox(BoxX, BoxY, BoxW, BoxH, IndustrialSlate, HazardOchre, 5.0f, true);

	DrawLigneText(
		FString::Printf(TEXT("ACT %d // 클램프-07    단서 %d/%d · 목격자 %d/4   [TAB] 수첩"), ActIdx, Found, Total, Witnesses),
		FLinearColor(0.96f, 0.78f, 0.30f, 1.0f),
		BoxX + 14.0f,
		BoxY + 7.0f,
		10,
		true);

	FString PhaseLine;
	FLinearColor PhaseCol(0.84f, 0.93f, 0.96f, 1.0f);
	if (Phase == EProtoMorgueMissionPhase::InvestigateClamp07)
	{
		PhaseLine = TEXT("목표: 밤제비호 현장 물증을 감식하고 목격자와 대화하라");
	}
	else if (Phase == EProtoMorgueMissionPhase::DeductionConfrontation)
	{
		PhaseLine = TEXT("물증 5종 확보 — 카일 렌 [E] 대질 심문 또는 [TAB]");
		PhaseCol = FLinearColor(1.0f, 0.84f, 0.25f, 1.0f);
	}
	else if (Phase == EProtoMorgueMissionPhase::BossConfrontation)
	{
		PhaseLine = TEXT("결전: 카일 렌의 중장갑 외골격을 제압하라!");
		PhaseCol = FLinearColor(0.98f, 0.38f, 0.32f, 1.0f);
	}
	else if (Phase == EProtoMorgueMissionPhase::MissionCleared)
	{
		PhaseLine = TEXT("사건 종결 — 에밀 보방 [E]에게 최종 기록을 봉인하라");
		PhaseCol = FLinearColor(0.32f, 0.90f, 0.68f, 1.0f);
	}
	DrawLigneText(PhaseLine, PhaseCol, BoxX + 14.0f, BoxY + 31.0f, 10, false);

	// 2. Progressive 3D Clue Readability (#11):
	//    - Collected: ZERO floating label!
	//    - Far (> InteractionRadiusCm): ONLY a subtle 10px diamond pip (worklight draws gaze naturally)
	//    - Near (<= InteractionRadiusCm): Crisp [E] 감식 prompt!
	const APawn* PlayerPawn = PC->GetPawn();
	const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
	auto EstimateVisualWidthPx = [](const FString& Str, float FontSizePx) -> float
	{
		float Units = 0.0f;
		for (TCHAR Ch : Str)
		{
			Units += (Ch >= 0x1100) ? 1.55f : 0.78f;
		}
		return Units * FontSizePx;
	};

	for (TActorIterator<AProtoClueInteractable> It(World); It; ++It)
	{
		AProtoClueInteractable* Clue = *It;
		if (!IsValid(Clue) || Clue->IsCollected())
		{
			continue;
		}
		const FVector MarkerWorld = Clue->GetActorLocation() + FVector(0.0, 0.0, 148.0);
		FVector2D ScreenPos;
		if (!PC->ProjectWorldLocationToScreen(MarkerWorld, ScreenPos, true))
		{
			continue;
		}
		if (ScreenPos.X < 24.0 || ScreenPos.X > Canvas->SizeX - 24.0 || ScreenPos.Y < 24.0 || ScreenPos.Y > Canvas->SizeY - 60.0)
		{
			continue;
		}

		const float Dist2D = PlayerPawn ? FVector::Dist2D(PlayerLoc, Clue->GetActorLocation()) : 9999.0f;
		if (Dist2D <= Clue->InteractionRadiusCm)
		{
			const FString Label = FString::Printf(TEXT("[E] 감식 // %s: %s"), *Clue->ClueCode, *Clue->ClueTitle);
			const float TagW = FMath::Clamp(EstimateVisualWidthPx(Label, 9.5f) + 22.0f, 120.0f, 360.0f);
			const float TagX = ScreenPos.X - TagW * 0.5f;
			const float TagY = ScreenPos.Y - 26.0f;
			DrawLigneBox(TagX, TagY, TagW, 25.0f, FLinearColor(0.22f, 0.16f, 0.04f, 0.94f), HazardOchre, 4.0f, false);
			DrawLigneText(Label, FLinearColor(1.0f, 0.90f, 0.36f, 1.0f), TagX + 10.0f, TagY + 4.0f, 9, true);
		}
		else if (Dist2D <= 1050.0f)
		{
			// Subtle 10px diamond pip — zero floating text clutter across the hangar!
			const float S = 6.0f;
			const FLinearColor PipInk(0.01f, 0.015f, 0.02f, 0.95f);
			const FLinearColor PipFill(0.95f, 0.80f, 0.28f, 0.92f);
			DrawRect(PipInk, ScreenPos.X - S - 1.5f, ScreenPos.Y - S - 1.5f, (S + 1.5f) * 2.0f, (S + 1.5f) * 2.0f);
			DrawRect(PipFill, ScreenPos.X - S, ScreenPos.Y - S, S * 2.0f, S * 2.0f);
		}
	}

	// 3. Subtle Bottom-Right Acquired Evidence Toast (brief 4.5s confirmation after closing Forensic Close-Up)
	if (GS->GetSecondsSinceLastClueInspect() <= 4.5f && !GS->GetLastInspectedClueCode().IsEmpty())
	{
		const float CardW = 360.0f;
		const float CardH = 48.0f;
		const float CardX = Canvas->SizeX - CardW - 22.0f;
		const float CardY = Canvas->SizeY - CardH - 20.0f;
		DrawLigneBox(CardX, CardY, CardW, CardH, FLinearColor(0.06f, 0.10f, 0.12f, 0.92f), FLinearColor(0.30f, 0.84f, 0.78f, 1.0f), 5.0f, false);
		DrawLigneText(
			FString::Printf(TEXT("수첩 기록 완료 // %s"), *GS->GetLastInspectedClueCode()),
			FLinearColor(0.42f, 0.92f, 0.80f, 1.0f),
			CardX + 14.0f,
			CardY + 6.0f,
			9,
			true);
		DrawLigneText(GS->GetLastInspectedClueTitle(), FLinearColor(0.92f, 0.95f, 0.97f, 1.0f), CardX + 14.0f, CardY + 25.0f, 9, false);
	}

	// 4. Mission Cleared Epilogue Banner
	if (Phase == EProtoMorgueMissionPhase::MissionCleared)
	{
		const float BannerW = 680.0f;
		const float BannerH = 104.0f;
		const float BannerX = (Canvas->SizeX - BannerW) * 0.5f;
		const float BannerY = Canvas->SizeY * 0.22f;
		DrawLigneBox(BannerX, BannerY, BannerW, BannerH, FLinearColor(0.06f, 0.11f, 0.12f, 0.95f), FLinearColor(0.32f, 0.90f, 0.68f, 1.0f), 6.0f, true);
		DrawLigneText(TEXT("TRUE ENDING // 사건 #MORGUE-001 종결"), FLinearColor(0.40f, 0.96f, 0.72f, 1.0f), BannerX + 20.0f, BannerY + 12.0f, 14, true);
		DrawLigneText(TEXT("카일 렌의 중장갑 외골격 무력화 완료. 셀레스트와 이네스 모르그의 경고 기록이 보존되었습니다."), FLinearColor(0.92f, 0.95f, 0.98f, 1.0f), BannerX + 20.0f, BannerY + 46.0f, 10, false);
		DrawLigneText(TEXT("「문을 열지 마세요. 먼저 침묵이 지나가게 두세요.」 — 벨포르 클램프-07 아카이브"), FLinearColor(0.96f, 0.80f, 0.38f, 1.0f), BannerX + 20.0f, BannerY + 72.0f, 10, true);
	}
}

void AProtoHUD::DrawWrappedCanvasText(
	const FString& Text,
	const FLinearColor& Color,
	float StartX,
	float StartY,
	float MaxWidthPx,
	float LineHeightPx,
	int32 FontSize,
	bool bBold)
{
	if (!Canvas || Text.IsEmpty())
	{
		return;
	}

	auto CharWidthPx = [FontSize](TCHAR Ch) -> float
	{
		if (Ch >= 0x1100)
		{
			return static_cast<float>(FontSize) * 1.42f;
		}
		if (Ch == TEXT(' '))
		{
			return static_cast<float>(FontSize) * 0.42f;
		}
		return static_cast<float>(FontSize) * 0.78f;
	};

	auto MeasureStrPx = [&CharWidthPx](const FString& S) -> float
	{
		float W = 0.0f;
		for (TCHAR Ch : S)
		{
			W += CharWidthPx(Ch);
		}
		return W;
	};

	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "), true);

	FString CurrentLine;
	float CurY = StartY;

	for (const FString& Word : Words)
	{
		const FString Candidate = CurrentLine.IsEmpty() ? Word : (CurrentLine + TEXT(" ") + Word);
		if (MeasureStrPx(Candidate) <= MaxWidthPx || CurrentLine.IsEmpty())
		{
			CurrentLine = Candidate;
		}
		else
		{
			DrawLigneText(CurrentLine, Color, StartX, CurY, FontSize, bBold);
			CurY += LineHeightPx;
			CurrentLine = Word;
		}
	}

	if (!CurrentLine.IsEmpty())
	{
		DrawLigneText(CurrentLine, Color, StartX, CurY, FontSize, bBold);
	}
}

void AProtoHUD::InitializeDialoguePortraitTextures()
{
	const TCHAR* Codes[] = {
		TEXT("VAUBAN"),
		TEXT("TARSEM"),
		TEXT("MARCEL"),
		TEXT("NUL"),
		TEXT("SERAPH"),
		TEXT("KYLE"),
		TEXT("HERO"),
	};

	for (const TCHAR* Code : Codes)
	{
		const FString AssetPath = FString::Printf(TEXT("/Game/Textures/Portraits/T_Portrait_%s.T_Portrait_%s"), Code, Code);
		if (UTexture2D* Tex = Cast<UTexture2D>(StaticLoadObject(UTexture2D::StaticClass(), nullptr, *AssetPath)))
		{
			DialoguePortraitTextures.Add(Code, Tex);
		}
	}
}

void AProtoHUD::DrawTacticalPortraitEmblem(
	float X,
	float Y,
	float W,
	float H,
	const FString& PortraitCode,
	const FLinearColor& Accent,
	bool bIsSpeaking)
{
	if (!Canvas)
	{
		return;
	}

	const FLinearColor InkBlack(0.01f, 0.014f, 0.02f, 1.0f);
	auto DrawInkedRect = [this, &InkBlack](const FLinearColor& Fill, float RX, float RY, float RW, float RH)
	{
		DrawRect(Fill, RX, RY, RW, RH);
		DrawLine(RX, RY, RX + RW, RY, InkBlack, 1.8f);
		DrawLine(RX, RY + RH, RX + RW, RY + RH, InkBlack, 1.8f);
		DrawLine(RX, RY, RX, RY + RH, InkBlack, 1.8f);
		DrawLine(RX + RW, RY, RX + RW, RY + RH, InkBlack, 1.8f);
	};

	// Ligne Claire industrial cel portrait card with matte Tokyo-Bay backdrop & bold black ink border
	DrawInkedRect(FLinearColor(0.06f, 0.09f, 0.115f, 0.98f), X, Y, W, H);
	DrawRect(Accent, X + 2.0f, Y + 2.0f, W - 4.0f, 4.0f);

	// Fine Patlabor drafting grid inside portrait frame
	for (float Sy = Y + 14.0f; Sy < Y + H - 24.0f; Sy += 10.0f)
	{
		DrawLine(X + 3.0f, Sy, X + W - 3.0f, Sy, FLinearColor(Accent.R, Accent.G, Accent.B, 0.09f), 1.0f);
	}

	// Prefer high-resolution 90s OVA Ligne Claire UTexture2D portrait artwork if imported!
	if (UTexture2D* PortraitTex = DialoguePortraitTextures.FindRef(PortraitCode))
	{
		const float ImgX = X + 3.0f;
		const float ImgY = Y + 6.0f;
		const float ImgW = W - 6.0f;
		const float ImgH = H - 30.0f;
		DrawTexture(
			PortraitTex,
			ImgX,
			ImgY,
			ImgW,
			ImgH,
			0.0f,
			0.0f,
			1.0f,
			1.0f,
			FLinearColor::White,
			BLEND_Opaque);
		// Crisp Ligne Claire inner frame around portrait artwork
		DrawLine(ImgX, ImgY, ImgX + ImgW, ImgY, InkBlack, 1.8f);
		DrawLine(ImgX, ImgY + ImgH, ImgX + ImgW, ImgY + ImgH, InkBlack, 1.8f);
		DrawLine(ImgX, ImgY, ImgX, ImgY + ImgH, InkBlack, 1.8f);
		DrawLine(ImgX + ImgW, ImgY, ImgX + ImgW, ImgY + ImgH, InkBlack, 1.8f);
	}
	else
	{
		// Fallback silhouette if portrait texture has not been imported yet
		const float Cx = X + W * 0.5f;
		const float BaseY = Y + H - 28.0f;
		const FLinearColor JacketSlate(0.18f, 0.23f, 0.27f, 1.0f);
		const FLinearColor SkinCel(0.84f, 0.80f, 0.75f, 1.0f);

		DrawInkedRect(JacketSlate, Cx - 44.0f, BaseY - 38.0f, 88.0f, 38.0f);
		DrawInkedRect(Accent * 0.82f, Cx - 44.0f, BaseY - 38.0f, 88.0f, 7.0f);

		if (PortraitCode == TEXT("TARSEM"))
		{
			DrawInkedRect(FLinearColor(0.36f, 0.28f, 0.16f, 1.0f), Cx - 17.0f, BaseY - 94.0f, 34.0f, 52.0f);
			DrawInkedRect(Accent, Cx - 24.0f, BaseY - 82.0f, 6.0f, 22.0f);
			DrawInkedRect(Accent, Cx + 18.0f, BaseY - 82.0f, 6.0f, 22.0f);
			DrawRect(FLinearColor(1.0f, 0.86f, 0.30f, 1.0f), Cx - 11.0f, BaseY - 72.0f, 8.0f, 4.0f);
			DrawRect(FLinearColor(1.0f, 0.86f, 0.30f, 1.0f), Cx + 3.0f, BaseY - 72.0f, 8.0f, 4.0f);
		}
		else if (PortraitCode == TEXT("SERAPH"))
		{
			DrawInkedRect(FLinearColor(0.24f, 0.23f, 0.20f, 1.0f), Cx - 24.0f, BaseY - 92.0f, 48.0f, 50.0f);
			DrawInkedRect(Accent, Cx - 15.0f, BaseY - 76.0f, 9.0f, 9.0f);
			DrawInkedRect(Accent, Cx - 4.5f, BaseY - 83.0f, 9.0f, 9.0f);
			DrawInkedRect(Accent, Cx + 6.0f, BaseY - 76.0f, 9.0f, 9.0f);
			DrawLine(Cx - 28.0f, BaseY - 96.0f, Cx + 28.0f, BaseY - 96.0f, Accent, 2.5f);
		}
		else if (PortraitCode == TEXT("NUL"))
		{
			DrawInkedRect(FLinearColor(0.14f, 0.28f, 0.28f, 1.0f), Cx - 26.0f, BaseY - 86.0f, 52.0f, 46.0f);
			DrawInkedRect(Accent, Cx - 18.0f, BaseY - 70.0f, 36.0f, 11.0f);
			DrawLine(Cx - 20.0f, BaseY - 52.0f, Cx + 20.0f, BaseY - 52.0f, Accent, 2.0f);
		}
		else if (PortraitCode == TEXT("KYLE"))
		{
			DrawInkedRect(FLinearColor(0.56f, 0.14f, 0.12f, 1.0f), Cx - 44.0f, BaseY - 40.0f, 88.0f, 40.0f);
			DrawInkedRect(SkinCel, Cx - 20.0f, BaseY - 88.0f, 40.0f, 44.0f);
			DrawInkedRect(FLinearColor(0.16f, 0.10f, 0.11f, 1.0f), Cx - 22.0f, BaseY - 95.0f, 44.0f, 15.0f);
			DrawInkedRect(FLinearColor(0.96f, 0.20f, 0.16f, 1.0f), Cx - 16.0f, BaseY - 74.0f, 32.0f, 8.0f);
		}
		else
		{
			DrawInkedRect(SkinCel, Cx - 19.0f, BaseY - 88.0f, 38.0f, 44.0f);
			DrawInkedRect(FLinearColor(0.14f, 0.17f, 0.21f, 1.0f), Cx - 21.0f, BaseY - 95.0f, 42.0f, 16.0f);
			DrawInkedRect(Accent, Cx - 14.0f, BaseY - 73.0f, 28.0f, 6.0f);
		}
	}

	// Crisp CRT phosphor voice waveform equalizer
	const float TimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	const int32 NumBars = 12;
	const float BarAreaW = W - 16.0f;
	const float BarStep = BarAreaW / static_cast<float>(NumBars);
	for (int32 i = 0; i < NumBars; ++i)
	{
		const float Wave = bIsSpeaking
			? (0.25f + 0.75f * FMath::Abs(FMath::Sin(TimeSec * 14.0f + i * 0.75f)))
			: 0.16f;
		const float BarH = 15.0f * Wave;
		DrawRect(
			Accent * (bIsSpeaking ? 1.0f : 0.45f),
			X + 8.0f + i * BarStep,
			Y + H - 8.0f - BarH,
			BarStep - 3.0f,
			BarH);
	}
}

void AProtoHUD::DrawStoryNpcMarkersAndBarks()
{
	UWorld* World = GetWorld();
	APlayerController* PC = GetOwningPlayerController();
	const AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (!Canvas || !World || !PC || !GS || !GS->IsMorgueMissionActive())
	{
		return;
	}

	const APawn* PlayerPawn = PC->GetPawn();
	const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;

	auto EstimateVisualWidthPx = [](const FString& Str, float FontSizePx) -> float
	{
		float Units = 0.0f;
		for (TCHAR Ch : Str)
		{
			Units += (Ch >= 0x1100) ? 1.50f : 0.76f;
		}
		return Units * FontSizePx;
	};

	AProtoStoryNPC* ClosestBarkNpc = nullptr;
	float ClosestBarkDistSq = TNumericLimits<float>::Max();

	for (TActorIterator<AProtoStoryNPC> It(World); It; ++It)
	{
		AProtoStoryNPC* Npc = *It;
		if (!IsValid(Npc))
		{
			continue;
		}

		const float Dist2D = PlayerPawn ? FVector::Dist2D(PlayerLoc, Npc->GetActorLocation()) : 9999.0f;
		if (Dist2D <= Npc->BarkVisibleRadiusCm && (Dist2D * Dist2D) < ClosestBarkDistSq)
		{
			ClosestBarkDistSq = Dist2D * Dist2D;
			ClosestBarkNpc = Npc;
		}

		const float HeadOffsetZ = (Npc->Archetype == EProtoNpcArchetype::BelariWorker) ? 232.0f : 208.0f;
		FVector2D ScreenPos;
		if (!PC->ProjectWorldLocationToScreen(Npc->GetActorLocation() + FVector(0.0, 0.0, HeadOffsetZ), ScreenPos, true))
		{
			continue;
		}
		if (ScreenPos.X < 24.0 || ScreenPos.X > Canvas->SizeX - 24.0 || ScreenPos.Y < 24.0 || ScreenPos.Y > Canvas->SizeY - 96.0)
		{
			continue;
		}

		const bool bInRange = (Dist2D <= Npc->InteractionRadiusCm);
		const FLinearColor Accent = Npc->GetAccentColor();
		const FString Marker = Npc->GetQuestMarkerSymbol(GS);

		// Progressive NPC Readability (#11):
		// - Far (> InteractionRadiusCm): ONLY a subtle compact ! / !! pip if uninterviewed (ZERO floating nameplates!)
		// - Near (<= InteractionRadiusCm): Clean Imperial Bureau [E] talk prompt!
		if (!Marker.IsEmpty() && Dist2D <= 920.0f)
		{
			const float MW = 24.0f;
			const float MH = 21.0f;
			const float MX = ScreenPos.X - MW * 0.5f;
			const float MY = bInRange ? (ScreenPos.Y - 52.0f) : (ScreenPos.Y - 22.0f);
			const FLinearColor MarkerBg = (Marker == TEXT("!!"))
				? FLinearColor(0.76f, 0.12f, 0.12f, 0.96f)
				: (Marker == TEXT("★") ? FLinearColor(0.12f, 0.56f, 0.38f, 0.96f) : FLinearColor(0.08f, 0.12f, 0.15f, 0.90f));
			const FLinearColor MarkerTxt = (Marker == TEXT("!") || Marker == TEXT("!!"))
				? FLinearColor(1.0f, 0.88f, 0.28f, 1.0f)
				: FLinearColor(0.86f, 0.96f, 1.0f, 1.0f);
			DrawLigneBox(MX, MY, MW, MH, MarkerBg, Accent, 0.0f, false);
			DrawLigneText(Marker, MarkerTxt, MX + (Marker.Len() > 1 ? 5.0f : 8.5f), MY + 1.0f, 10, true);
		}

		if (bInRange)
		{
			const FString Label = FString::Printf(TEXT("[E] %s · 대화"), *Npc->DisplayName);
			const float PlateW = FMath::Clamp(EstimateVisualWidthPx(Label, 9.5f) + 24.0f, 112.0f, 260.0f);
			const float PlateX = ScreenPos.X - PlateW * 0.5f;
			const float PlateY = ScreenPos.Y - 26.0f;
			DrawLigneBox(PlateX, PlateY, PlateW, 25.0f, FLinearColor(0.22f, 0.15f, 0.04f, 0.95f), Accent, 4.0f, false);
			DrawLigneText(Label, FLinearColor(1.0f, 0.92f, 0.40f, 1.0f), PlateX + 10.0f, PlateY + 4.0f, 9, true);
		}
	}

	// Render overhead RPG speech bubble (Bark) ONLY when closely approaching an NPC (<= 420 cm)
	if (IsValid(ClosestBarkNpc) && ClosestBarkDistSq <= FMath::Square(420.0f))
	{
		const FString Bark = ClosestBarkNpc->GetContextualBark(GS);
		if (!Bark.IsEmpty())
		{
			const float HeadOffsetZ = (ClosestBarkNpc->Archetype == EProtoNpcArchetype::BelariWorker) ? 290.0f : 266.0f;
			FVector2D BarkPos;
			if (PC->ProjectWorldLocationToScreen(ClosestBarkNpc->GetActorLocation() + FVector(0.0, 0.0, HeadOffsetZ), BarkPos, true))
			{
				const float EstW = EstimateVisualWidthPx(Bark, 9.5f);
				const float BubbleW = FMath::Clamp(EstW + 28.0f, 220.0f, 440.0f);
				const float BubbleH = (EstW > (BubbleW - 24.0f)) ? 50.0f : 30.0f;
				const float BX = FMath::Clamp(BarkPos.X - BubbleW * 0.5f, 18.0f, Canvas->SizeX - BubbleW - 18.0f);
				const float BY = FMath::Clamp(BarkPos.Y - BubbleH, 120.0f, Canvas->SizeY - 175.0f);
				const FLinearColor Accent = ClosestBarkNpc->GetAccentColor();

				DrawLigneBox(BX, BY, BubbleW, BubbleH, FLinearColor(0.06f, 0.09f, 0.12f, 0.94f), Accent, 4.0f, false);
				DrawWrappedCanvasText(Bark, FLinearColor(0.94f, 0.96f, 0.98f, 1.0f), BX + 12.0f, BY + 5.0f, BubbleW - 22.0f, 19.0f, 9, false);
			}
		}
	}
}

void AProtoHUD::DrawRPGDialogueOverlay()
{
	if (!Canvas)
	{
		return;
	}

	AProtoPlayerController* PC = Cast<AProtoPlayerController>(GetOwningPlayerController());
	if (!PC || !PC->IsDialogueActive())
	{
		return;
	}

	const FProtoDialogueNode& Node = PC->GetCurrentDialogueNode();
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;

	float MouseX = -1000.0f;
	float MouseY = -1000.0f;
	const bool bHasMouse = PC->GetMousePosition(MouseX, MouseY);
	int32 HoveredChoiceIdx = INDEX_NONE;

	// 1. Patlabor/GITS Top Scope Framing Bar with Ligne Claire ink rule
	const float TopBandH = 44.0f;
	DrawRect(FLinearColor(0.025f, 0.036f, 0.048f, 0.92f), 0.0f, 0.0f, W, TopBandH);
	DrawLine(0.0f, TopBandH, W, TopBandH, FLinearColor(0.01f, 0.014f, 0.02f, 1.0f), 2.5f);
	DrawLine(0.0f, TopBandH - 2.0f, W, TopBandH - 2.0f, Node.AccentColor * 0.85f, 1.5f);
	DrawLigneText(TEXT("INTERACTIVE STORY // 벨포르 도크 클램프-07 [TYPE-98 ARCHIVE]"), FLinearColor(0.80f, 0.88f, 0.92f, 0.95f), 24.0f, 12.0f, 10, true);
	DrawLigneText(TEXT("[마우스 클릭 / 1~4] 선택   [SPACE / E] 진행   [ESC] 닫기"), FLinearColor(0.84f, 0.90f, 0.94f, 0.95f), W - 440.0f, 12.0f, 10, false);

	// 2. Main Bottom Ligne Claire Bold-Inked RPG Dialogue Panel
	const int32 NumChoices = Node.Choices.Num();
	const float ChoiceRowH = 30.0f;
	const float ChoiceStepY = 35.0f;
	const float PanelW = FMath::Min(1080.0f, W - 56.0f);
	const float PanelH = (NumChoices > 0) ? (224.0f + NumChoices * ChoiceStepY) : 224.0f;
	const float PanelX = (W - PanelW) * 0.5f;
	const float PanelY = H - PanelH - 18.0f;

	DrawLigneBox(PanelX, PanelY, PanelW, PanelH, FLinearColor(0.065f, 0.092f, 0.118f, 0.96f), Node.AccentColor, 7.0f, true);

	// Left Ligne Claire Tactical Portrait Card (square 1:1 artwork + equalizer strip)
	const float PortX = PanelX + 20.0f;
	const float PortY = PanelY + 14.0f;
	const float PortW = 148.0f;
	const float PortH = 166.0f;
	const bool bSpeaking = !PC->IsDialogueTypewriterFinished();
	DrawTacticalPortraitEmblem(PortX, PortY, PortW, PortH, Node.PortraitCode, Node.AccentColor, bSpeaking);

	// Mood Stencil Tag below Portrait
	DrawLigneBox(PortX, PortY + PortH + 6.0f, PortW, 24.0f, FLinearColor(0.05f, 0.075f, 0.10f, 0.96f), Node.AccentColor, 3.0f, false);
	DrawLigneText(
		FString::Printf(TEXT("감정: %s"), *Node.SpeakerMood),
		Node.AccentColor,
		PortX + 10.0f,
		PortY + PortH + 9.0f,
		9,
		true);

	// Speaker Nameplate + Role
	const float TextX = PortX + PortW + 24.0f;
	const float TextW = PanelW - (PortW + 64.0f);
	DrawLigneText(Node.SpeakerName, FLinearColor(0.98f, 0.99f, 1.0f, 1.0f), TextX, PanelY + 14.0f, 15, true);
	DrawLigneText(Node.SpeakerRole, Node.AccentColor, TextX + 175.0f, PanelY + 19.0f, 10, true);
	DrawLine(TextX, PanelY + 46.0f, TextX + TextW, PanelY + 46.0f, FLinearColor(0.01f, 0.015f, 0.02f, 0.95f), 2.0f);
	DrawLine(TextX, PanelY + 48.0f, TextX + TextW, PanelY + 48.0f, FLinearColor(Node.AccentColor.R, Node.AccentColor.G, Node.AccentColor.B, 0.45f), 1.0f);

	// Stage Direction Cue
	float BodyY = PanelY + 55.0f;
	if (!Node.StageDirection.IsEmpty())
	{
		DrawWrappedCanvasText(Node.StageDirection, FLinearColor(0.64f, 0.80f, 0.86f, 0.96f), TextX, BodyY, TextW, 19.0f, 10, false);
		BodyY += (Node.StageDirection.Len() > 54) ? 40.0f : 24.0f;
	}

	// Typewriter-Revealed Korean Dialogue Line
	const FString RevealedText = PC->GetTypewriterRevealedLine();
	DrawWrappedCanvasText(RevealedText, FLinearColor(0.96f, 0.97f, 0.99f, 1.0f), TextX, BodyY, TextW, 24.0f, 12, false);

	// Interactive Branching Choices (Keyboard [1-4] AND Mouse Hover + Click!)
	if (NumChoices > 0)
	{
		float ChoiceY = PanelY + PanelH - (NumChoices * ChoiceStepY) - 12.0f;
		for (int32 i = 0; i < NumChoices; ++i)
		{
			const FProtoDialogueChoice& Choice = Node.Choices[i];
			FString LockReason;
			const bool bUnlocked = PC->IsDialogueChoiceUnlocked(Choice, LockReason);

			const bool bHovered = bHasMouse
				&& MouseX >= TextX && MouseX <= (TextX + TextW)
				&& MouseY >= ChoiceY && MouseY <= (ChoiceY + ChoiceRowH);
			if (bHovered)
			{
				HoveredChoiceIdx = i;
			}

			FLinearColor TagCol(0.36f, 0.84f, 0.86f, 1.0f);
			FLinearColor RowBg(0.095f, 0.135f, 0.172f, 0.95f);
			if (!bUnlocked)
			{
				TagCol = FLinearColor(0.45f, 0.50f, 0.55f, 0.85f);
				RowBg = FLinearColor(0.055f, 0.068f, 0.082f, 0.90f);
			}
			else if (Choice.bTriggersBossConfrontation || Choice.ChoiceTag.Contains(TEXT("지목")) || Choice.ChoiceTag.Contains(TEXT("보스")) || Choice.ChoiceTag.Contains(TEXT("ACCUSATION")))
			{
				TagCol = FLinearColor(0.96f, 0.30f, 0.24f, 1.0f);
				RowBg = FLinearColor(0.22f, 0.07f, 0.07f, 0.96f);
			}
			else if (Choice.ChoiceTag.Contains(TEXT("증거")) || Choice.ChoiceTag.Contains(TEXT("EVIDENCE")))
			{
				TagCol = FLinearColor(0.98f, 0.78f, 0.22f, 1.0f);
				RowBg = FLinearColor(0.20f, 0.15f, 0.04f, 0.96f);
			}
			else if (Choice.ChoiceTag.Contains(TEXT("공감")) || Choice.ChoiceTag.Contains(TEXT("EMPATHY")))
			{
				TagCol = FLinearColor(0.32f, 0.90f, 0.68f, 1.0f);
			}

			if (bHovered && bUnlocked)
			{
				RowBg = FLinearColor(
					FMath::Min(RowBg.R + 0.10f, 1.0f),
					FMath::Min(RowBg.G + 0.11f, 1.0f),
					FMath::Min(RowBg.B + 0.10f, 1.0f),
					1.0f);
			}

			DrawLigneBox(TextX, ChoiceY, TextW, ChoiceRowH, RowBg, bHovered ? FLinearColor(1.0f, 0.88f, 0.32f, 1.0f) : TagCol, 5.0f, false);

			const FString Prefix = bHovered ? TEXT("▶ ") : TEXT("");
			const FString RowLabel = bUnlocked
				? FString::Printf(TEXT("%s[%d] %s  %s"), *Prefix, i + 1, *Choice.ChoiceTag, *Choice.ChoiceText)
				: FString::Printf(TEXT("%s[%d] [잠금] %s  (%s)"), *Prefix, i + 1, *Choice.ChoiceText, *LockReason);

			DrawLigneText(
				RowLabel,
				bUnlocked ? (bHovered ? FLinearColor(1.0f, 0.95f, 0.68f, 1.0f) : FLinearColor(0.95f, 0.97f, 0.99f, 1.0f)) : FLinearColor(0.55f, 0.60f, 0.66f, 0.92f),
				TextX + 12.0f,
				ChoiceY + 6.0f,
				10,
				bHovered || Choice.bIsCriticalBeat);
			ChoiceY += ChoiceStepY;
		}
	}
	else
	{
		const FString Prompt = bSpeaking ? TEXT("[클릭 / SPACE / E] 전체 보기") : TEXT("[클릭 / SPACE / E] 다음 진행  >>");
		DrawLigneBox(PanelX + PanelW - 260.0f, PanelY + PanelH - 38.0f, 240.0f, 26.0f, FLinearColor(0.10f, 0.15f, 0.19f, 0.96f), Node.AccentColor, 4.0f, false);
		DrawLigneText(Prompt, Node.AccentColor, PanelX + PanelW - 246.0f, PanelY + PanelH - 33.0f, 10, true);
	}

	PC->SetHoveredDialogueChoiceIndex(HoveredChoiceIdx);

	// Locked choice feedback alert banner
	const FString LockedFeedback = PC->GetActiveLockedChoiceFeedback();
	if (!LockedFeedback.IsEmpty())
	{
		DrawLigneBox(TextX, PanelY - 34.0f, TextW, 28.0f, FLinearColor(0.58f, 0.10f, 0.10f, 0.96f), FLinearColor(1.0f, 0.80f, 0.28f, 1.0f), 6.0f, false);
		DrawLigneText(LockedFeedback, FLinearColor(1.0f, 0.95f, 0.90f, 1.0f), TextX + 14.0f, PanelY - 29.0f, 10, true);
	}
}

void AProtoHUD::DrawForensicClueInspectionOverlay()
{
	if (!Canvas)
	{
		return;
	}
	const AProtoPlayerController* PC = Cast<AProtoPlayerController>(GetOwningPlayerController());
	const AProtoClueInteractable* Clue = PC ? PC->GetInspectedClue() : nullptr;
	if (!PC || !Clue)
	{
		return;
	}

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float Elapsed = PC->GetClueInspectionElapsedSec();
	const FLinearColor CyanAccent(0.32f, 0.88f, 0.84f, 1.0f);
	const FLinearColor OchreAccent(0.95f, 0.76f, 0.24f, 1.0f);
	const FLinearColor CrimsonAlert(0.96f, 0.26f, 0.22f, 1.0f);

	// 1. Top Imperial Bureau Forensic Scanner Header Strip
	DrawRect(FLinearColor(0.02f, 0.032f, 0.044f, 0.92f), 0.0f, 0.0f, W, 42.0f);
	DrawLine(0.0f, 42.0f, W, 42.0f, CyanAccent, 1.8f);
	DrawLigneText(
		FString::Printf(TEXT("제국 수사국 현장 감식 스캐너 // %s — %s"), *Clue->ClueCode, *Clue->ClueTitle),
		CyanAccent,
		22.0f,
		11.0f,
		11,
		true);
	DrawLigneText(TEXT("[클릭 / SPACE / E / ESC] 사건 수첩에 기록하고 닫기"), FLinearColor(0.86f, 0.92f, 0.95f, 0.95f), W - 360.0f, 12.0f, 10, false);

	// 2. Left 3D Close-Up Viewfinder Reticle & Animated Scan Sweep Line
	const float RetX = W * 0.26f;
	const float RetY = H * 0.50f;
	const float RetR = 138.0f;
	const float SweepY = (RetY - RetR) + FMath::Fmod(Elapsed * 150.0f, RetR * 2.0f);
	DrawLine(RetX - RetR, SweepY, RetX + RetR, SweepY, FLinearColor(0.32f, 0.92f, 0.86f, 0.55f), 2.0f);
	// Crisp corner framing brackets around the 3D clue
	const float B = 24.0f;
	DrawLine(RetX - RetR, RetY - RetR, RetX - RetR + B, RetY - RetR, CyanAccent, 2.2f);
	DrawLine(RetX - RetR, RetY - RetR, RetX - RetR, RetY - RetR + B, CyanAccent, 2.2f);
	DrawLine(RetX + RetR - B, RetY - RetR, RetX + RetR, RetY - RetR, CyanAccent, 2.2f);
	DrawLine(RetX + RetR, RetY - RetR, RetX + RetR, RetY - RetR + B, CyanAccent, 2.2f);
	DrawLine(RetX - RetR, RetY + RetR, RetX - RetR + B, RetY + RetR, CyanAccent, 2.2f);
	DrawLine(RetX - RetR, RetY + RetR - B, RetX - RetR, RetY + RetR, CyanAccent, 2.2f);
	DrawLine(RetX + RetR - B, RetY + RetR, RetX + RetR, RetY + RetR, CyanAccent, 2.2f);
	DrawLine(RetX + RetR, RetY + RetR - B, RetX + RetR, RetY + RetR, CyanAccent, 2.2f);
	DrawLigneText(
		FString::Printf(TEXT("SCAN LOCK // %s  [100%% VERIFIED]"), *Clue->ClueCode),
		CyanAccent,
		RetX - RetR,
		RetY + RetR + 8.0f,
		9,
		true);

	// 3. Right Imperial Forensic Data Visualization Terminal
	const float PanelW = FMath::Min(640.0f, W * 0.44f);
	const float PanelH = FMath::Min(540.0f, H - 110.0f);
	const float PanelX = W - PanelW - 34.0f;
	const float PanelY = (H - PanelH) * 0.5f + 12.0f;

	DrawLigneBox(PanelX, PanelY, PanelW, PanelH, FLinearColor(0.055f, 0.082f, 0.106f, 0.96f), CyanAccent, 6.0f, true);
	DrawLigneText(FString::Printf(TEXT("%s // %s"), *Clue->ClueCode, *Clue->ClueTitle), OchreAccent, PanelX + 20.0f, PanelY + 14.0f, 13, true);

	// Live Forensic Graph/Blueprint Canvas Box (Upper Half of Panel)
	const float Gx = PanelX + 20.0f;
	const float Gy = PanelY + 48.0f;
	const float Gw = PanelW - 40.0f;
	const float Gh = 248.0f;
	DrawLigneBox(Gx, Gy, Gw, Gh, FLinearColor(0.032f, 0.052f, 0.070f, 0.98f), FLinearColor(0.24f, 0.46f, 0.52f, 0.85f), 0.0f, false);

	// Blueprint subtle grid lines
	for (int32 gi = 1; gi < 6; ++gi)
	{
		const float LineX = Gx + (Gw / 6.0f) * gi;
		DrawLine(LineX, Gy + 4.0f, LineX, Gy + Gh - 4.0f, FLinearColor(0.25f, 0.55f, 0.62f, 0.14f), 1.0f);
	}
	for (int32 gj = 1; gj < 5; ++gj)
	{
		const float LineY = Gy + (Gh / 5.0f) * gj;
		DrawLine(Gx + 4.0f, LineY, Gx + Gw - 4.0f, LineY, FLinearColor(0.25f, 0.55f, 0.62f, 0.14f), 1.0f);
	}

	const int32 Idx = Clue->ClueIndex;
	if (Idx == 0)
	{
		// EV-01: Clamp-07 Mass Sensor Telemetry Graph (18,420 kg -> 18,336 kg at 02:26, -84.0 kg cliff!)
		DrawLigneText(TEXT("도킹 클램프-07 하중 시계열 그래프 (02:10 ~ 02:30)"), CyanAccent, Gx + 12.0f, Gy + 8.0f, 10, true);
		const float TopY = Gy + 58.0f;
		const float DropY = Gy + 158.0f;
		const float DropX = Gx + Gw * 0.66f;
		DrawLine(Gx + 32.0f, TopY, DropX, TopY, OchreAccent, 3.0f);
		DrawLine(DropX, TopY, DropX + 10.0f, DropY, CrimsonAlert, 3.5f);
		DrawLine(DropX + 10.0f, DropY, Gx + Gw - 24.0f, DropY, CrimsonAlert, 3.0f);
		// Flat green fuel/water vent = 0.0 L baseline
		DrawLine(Gx + 32.0f, Gy + 212.0f, Gx + Gw - 24.0f, Gy + 212.0f, FLinearColor(0.30f, 0.88f, 0.64f, 0.90f), 2.0f);
		DrawLigneText(TEXT("18,420 kg"), OchreAccent, Gx + 36.0f, TopY - 20.0f, 9, true);
		DrawLigneText(TEXT("02:26 급감  Δ -84.0 kg (18,336 kg)"), CrimsonAlert, DropX - 96.0f, DropY + 8.0f, 10, true);
		DrawLigneText(TEXT("연료·냉각수 배출 밸브 로그: 0.0 L (변화 없음)"), FLinearColor(0.36f, 0.92f, 0.68f, 1.0f), Gx + 36.0f, Gy + 218.0f, 9, false);
	}
	else if (Idx == 1)
	{
		// EV-02: Human Single-Pivot Servo vs Belari Double-Joint Comparison Schematic
		DrawLigneText(TEXT("생체 관절 규격 대조 // 천장 자석 부츠 & 외골격 냉각수"), CyanAccent, Gx + 12.0f, Gy + 8.0f, 10, true);
		const float HalfW = (Gw - 36.0f) * 0.5f;
		DrawLigneBox(Gx + 12.0f, Gy + 38.0f, HalfW, 132.0f, FLinearColor(0.06f, 0.14f, 0.12f, 0.95f), FLinearColor(0.32f, 0.92f, 0.68f, 1.0f), 4.0f, false);
		DrawLigneText(TEXT("인간형 단일축 서보 [적합 : OK]"), FLinearColor(0.36f, 0.94f, 0.70f, 1.0f), Gx + 24.0f, Gy + 48.0f, 10, true);
		// Single pivot arm diagram
		DrawLine(Gx + 46.0f, Gy + 138.0f, Gx + 110.0f, Gy + 96.0f, FLinearColor(0.36f, 0.94f, 0.70f, 1.0f), 4.0f);
		DrawLine(Gx + 110.0f, Gy + 96.0f, Gx + 185.0f, Gy + 110.0f, FLinearColor(0.36f, 0.94f, 0.70f, 1.0f), 4.0f);
		DrawRect(OchreAccent, Gx + 104.0f, Gy + 90.0f, 12.0f, 12.0f);
		DrawLigneText(TEXT("단일 팔꿈치 축 · 자석 부츠 일치"), FLinearColor(0.84f, 0.94f, 0.92f, 1.0f), Gx + 24.0f, Gy + 146.0f, 9, false);

		const float RightX = Gx + 24.0f + HalfW;
		DrawLigneBox(RightX, Gy + 38.0f, HalfW, 132.0f, FLinearColor(0.16f, 0.06f, 0.07f, 0.95f), CrimsonAlert, 4.0f, false);
		DrawLigneText(TEXT("벨라리 이중 관절 [착용 불가 : X]"), CrimsonAlert, RightX + 12.0f, Gy + 48.0f, 10, true);
		// Double-jointed Belari arm diagram
		DrawLine(RightX + 28.0f, Gy + 138.0f, RightX + 82.0f, Gy + 92.0f, CrimsonAlert, 3.5f);
		DrawLine(RightX + 82.0f, Gy + 92.0f, RightX + 134.0f, Gy + 126.0f, CrimsonAlert, 3.5f);
		DrawLine(RightX + 134.0f, Gy + 126.0f, RightX + 190.0f, Gy + 88.0f, CrimsonAlert, 3.5f);
		DrawLigneText(TEXT("프레임 내 관절 파손 — 타르-셈 배제"), FLinearColor(0.98f, 0.78f, 0.76f, 1.0f), RightX + 12.0f, Gy + 146.0f, 9, false);

		DrawLigneText(TEXT("검출 화학 성분: 구형 인양 외골격 관절 냉각수 (달콤한 금속성) — 일치율 98.7%"), OchreAccent, Gx + 14.0f, Gy + 194.0f, 9, true);
		DrawRect(FLinearColor(0.12f, 0.16f, 0.20f, 1.0f), Gx + 14.0f, Gy + 216.0f, Gw - 28.0f, 14.0f);
		DrawRect(OchreAccent, Gx + 14.0f, Gy + 216.0f, (Gw - 28.0f) * 0.987f, 14.0f);
	}
	else if (Idx == 2)
	{
		// EV-03: 45cm Circular Recycling Hatch Blueprint Cross-Section
		DrawLigneText(TEXT("45cm 재활용 폐기물 해치 단면 스캔 // 인공 근섬유 채취"), CyanAccent, Gx + 12.0f, Gy + 8.0f, 10, true);
		const float Cx = Gx + Gw * 0.34f;
		const float Cy = Gy + 136.0f;
		const float Rad = 72.0f;
		const int32 Segs = 28;
		for (int32 s = 0; s < Segs; ++s)
		{
			const float A0 = (static_cast<float>(s) / Segs) * TWO_PI;
			const float A1 = (static_cast<float>(s + 1) / Segs) * TWO_PI;
			DrawLine(Cx + FMath::Cos(A0) * Rad, Cy + FMath::Sin(A0) * Rad, Cx + FMath::Cos(A1) * Rad, Cy + FMath::Sin(A1) * Rad, OchreAccent, 3.0f);
			DrawLine(Cx + FMath::Cos(A0) * (Rad - 14.0f), Cy + FMath::Sin(A0) * (Rad - 14.0f), Cx + FMath::Cos(A1) * (Rad - 14.0f), Cy + FMath::Sin(A1) * (Rad - 14.0f), CyanAccent, 1.5f);
		}
		DrawLine(Cx - Rad, Cy, Cx + Rad, Cy, FLinearColor(0.95f, 0.95f, 0.95f, 0.6f), 1.2f);
		DrawRect(CrimsonAlert, Cx + 44.0f, Cy - 56.0f, 12.0f, 12.0f);
		DrawRect(CrimsonAlert, Cx - 58.0f, Cy + 40.0f, 12.0f, 12.0f);
		DrawLigneText(TEXT("Ø 45.0 cm"), OchreAccent, Cx - 30.0f, Cy - 22.0f, 11, true);
		DrawLigneText(TEXT("• 패킹 긁힘 흔적: 2시 · 8시 방향"), CrimsonAlert, Gx + Gw * 0.60f, Gy + 68.0f, 9, true);
		DrawLigneText(TEXT("• 채취 시료: TYPE-IV 인공 근섬유"), FLinearColor(0.90f, 0.95f, 0.98f, 1.0f), Gx + Gw * 0.60f, Gy + 98.0f, 9, false);
		DrawLigneText(TEXT("• 무중력 외골격 접이 통과: 가능"), FLinearColor(0.38f, 0.94f, 0.72f, 1.0f), Gx + Gw * 0.60f, Gy + 128.0f, 9, true);
		DrawLigneText(TEXT("• 메인 에어록 개폐 이력: 0회"), OchreAccent, Gx + Gw * 0.60f, Gy + 158.0f, 9, false);
	}
	else if (Idx == 3)
	{
		// EV-04: 4-Species Simultaneous Emergency Translator Oscilloscope (02:17:04.12)
		DrawLigneText(TEXT("비상 번역기 4채널 동시 송출 오실로스코프 (02:17:04.12)"), CyanAccent, Gx + 12.0f, Gy + 8.0f, 10, true);
		const TCHAR* ChNames[4] = { TEXT("CH1 제국 공용어"), TEXT("CH2 벨라리 이중음"), TEXT("CH3 오르핀 진동"), TEXT("CH4 기계수도사 파형") };
		const FLinearColor ChCols[4] = {
			FLinearColor(0.64f, 0.80f, 0.96f, 1.0f),
			OchreAccent,
			FLinearColor(0.28f, 0.92f, 0.74f, 1.0f),
			FLinearColor(0.98f, 0.86f, 0.36f, 1.0f)
		};
		const float SyncX = Gx + 165.0f;
		DrawLine(SyncX, Gy + 36.0f, SyncX, Gy + Gh - 16.0f, CrimsonAlert, 2.0f);
		DrawLigneText(TEXT("02:17:04 동시 송출"), CrimsonAlert, SyncX + 6.0f, Gy + 34.0f, 8, true);
		for (int32 ch = 0; ch < 4; ++ch)
		{
			const float BaseY = Gy + 66.0f + ch * 44.0f;
			DrawLigneText(ChNames[ch], ChCols[ch], Gx + 12.0f, BaseY - 8.0f, 9, true);
			float PrevX = Gx + 148.0f;
			float PrevY = BaseY;
			for (int32 k = 1; k <= 40; ++k)
			{
				const float Nx = Gx + 148.0f + k * ((Gw - 168.0f) / 40.0f);
				const float Amp = (Nx >= SyncX) ? (12.0f * FMath::Sin(k * (0.7f + ch * 0.45f) + Elapsed * 6.0f)) : 1.0f;
				const float Ny = BaseY + Amp;
				DrawLine(PrevX, PrevY, Nx, Ny, ChCols[ch], 2.0f);
				PrevX = Nx;
				PrevY = Ny;
			}
		}
	}
	else
	{
		// EV-05: Torn Star Chart Memo & 3rd Gravity Well Vector Map
		DrawLigneText(TEXT("침묵 항로 성도 벡터 스캔 // 블랙 걸 호 03:05 출항 대조"), CyanAccent, Gx + 12.0f, Gy + 8.0f, 10, true);
		const float Nodes[3][2] = { { 0.20f, 0.68f }, { 0.48f, 0.46f }, { 0.78f, 0.34f } };
		for (int32 n = 0; n < 3; ++n)
		{
			const float Nx = Gx + Gw * Nodes[n][0];
			const float Ny = Gy + Gh * Nodes[n][1];
			if (n > 0)
			{
				DrawLine(Gx + Gw * Nodes[n - 1][0], Gy + Gh * Nodes[n - 1][1], Nx, Ny, OchreAccent, 2.2f);
			}
			const FLinearColor NCol = (n == 2) ? CrimsonAlert : CyanAccent;
			DrawRect(NCol, Nx - 8.0f, Ny - 8.0f, 16.0f, 16.0f);
		}
		DrawLigneText(TEXT("제1 중력우물"), CyanAccent, Gx + Gw * 0.14f, Gy + Gh * 0.76f, 8, false);
		DrawLigneText(TEXT("제2 중력우물"), CyanAccent, Gx + Gw * 0.42f, Gy + Gh * 0.54f, 8, false);
		DrawLigneText(TEXT("제3 중력우물 [침묵 항로]"), CrimsonAlert, Gx + Gw * 0.64f, Gy + Gh * 0.19f, 9, true);
		DrawLigneText(TEXT("자필 메모: 「카일에게는 절대 비밀」   |   BLACK GULL 출항: 03:05"), OchreAccent, Gx + 14.0f, Gy + 216.0f, 9, true);
	}

	// Summary & Vauban Forensic Deduction Note below Diagram
	const float InfoY = Gy + Gh + 18.0f;
	DrawLigneText(TEXT("감식 결과 요약"), OchreAccent, PanelX + 20.0f, InfoY, 10, true);
	DrawWrappedCanvasText(Clue->ClueSummary, FLinearColor(0.94f, 0.96f, 0.98f, 1.0f), PanelX + 20.0f, InfoY + 22.0f, PanelW - 40.0f, 20.0f, 10, false);

	DrawLigneBox(PanelX + 20.0f, InfoY + 74.0f, PanelW - 40.0f, 72.0f, FLinearColor(0.07f, 0.12f, 0.14f, 0.96f), CyanAccent, 5.0f, false);
	DrawLigneText(TEXT("에밀 보방의 현장 소견"), CyanAccent, PanelX + 34.0f, InfoY + 82.0f, 9, true);
	DrawWrappedCanvasText(Clue->VaubanNote, FLinearColor(0.88f, 0.96f, 0.96f, 1.0f), PanelX + 34.0f, InfoY + 102.0f, PanelW - 68.0f, 19.0f, 10, false);

	// Bottom Confirm Button
	DrawLigneBox(PanelX + PanelW - 234.0f, PanelY + PanelH - 42.0f, 214.0f, 28.0f, FLinearColor(0.16f, 0.22f, 0.24f, 0.98f), CyanAccent, 4.0f, false);
	DrawLigneText(TEXT("[E / SPACE / 클릭] 확인 완료"), CyanAccent, PanelX + PanelW - 220.0f, PanelY + PanelH - 36.0f, 10, true);
}

void AProtoHUD::DrawStoryChapterBanner()
{
	UWorld* World = GetWorld();
	const AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (!Canvas || !GS || GS->GetActiveChapterBannerTitle().IsEmpty())
	{
		return;
	}

	const float Elapsed = GS->GetSecondsSinceChapterBanner();
	if (Elapsed > 4.8f)
	{
		return;
	}

	float Alpha = 1.0f;
	if (Elapsed < 0.45f)
	{
		Alpha = Elapsed / 0.45f;
	}
	else if (Elapsed > 3.9f)
	{
		Alpha = (4.8f - Elapsed) / 0.9f;
	}
	Alpha = FMath::Clamp(Alpha, 0.0f, 1.0f);

	const float BannerW = FMath::Min(720.0f, Canvas->SizeX - 80.0f);
	const float BannerH = 74.0f;
	const float BannerX = (Canvas->SizeX - BannerW) * 0.5f;
	const float BannerY = 58.0f;

	DrawLigneBox(
		BannerX,
		BannerY,
		BannerW,
		BannerH,
		FLinearColor(0.06f, 0.09f, 0.115f, 0.94f * Alpha),
		FLinearColor(0.92f, 0.70f, 0.20f, Alpha),
		7.0f,
		true);

	DrawLigneText(
		GS->GetActiveChapterBannerTitle(),
		FLinearColor(0.98f, 0.84f, 0.36f, Alpha),
		BannerX + 22.0f,
		BannerY + 11.0f,
		14,
		true);
	DrawLigneText(
		GS->GetActiveChapterBannerSubtitle(),
		FLinearColor(0.86f, 0.93f, 0.96f, 0.96f * Alpha),
		BannerX + 22.0f,
		BannerY + 43.0f,
		10,
		false);
}

void AProtoHUD::DrawRadioCommsStrip()
{
	UWorld* World = GetWorld();
	const AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (!Canvas || !GS || GS->GetActiveCommsLine().IsEmpty())
	{
		return;
	}

	const float Elapsed = GS->GetSecondsSinceRadioComms();
	if (Elapsed > 7.5f)
	{
		return;
	}

	if (GS->GetSecondsSinceLastClueInspect() <= 9.0f)
	{
		return;
	}

	float Alpha = 1.0f;
	if (Elapsed < 0.30f)
	{
		Alpha = Elapsed / 0.30f;
	}
	else if (Elapsed > 6.7f)
	{
		Alpha = (7.5f - Elapsed) / 0.8f;
	}
	Alpha = FMath::Clamp(Alpha, 0.0f, 1.0f);

	const float CardW = FMath::Min(780.0f, Canvas->SizeX - 60.0f);
	const float CardH = 74.0f;
	const float CardX = (Canvas->SizeX - CardW) * 0.5f;
	const float CardY = Canvas->SizeY - 172.0f;

	DrawLigneBox(
		CardX,
		CardY,
		CardW,
		CardH,
		FLinearColor(0.06f, 0.095f, 0.12f, 0.94f * Alpha),
		FLinearColor(0.30f, 0.84f, 0.80f, Alpha),
		6.0f,
		true);
	DrawLigneText(
		FString::Printf(TEXT("무선 통신 // %s"), *GS->GetActiveCommsSpeaker()),
		FLinearColor(0.42f, 0.90f, 0.86f, Alpha),
		CardX + 18.0f,
		CardY + 8.0f,
		10,
		true);
	DrawWrappedCanvasText(
		GS->GetActiveCommsLine(),
		FLinearColor(0.93f, 0.96f, 0.98f, Alpha),
		CardX + 18.0f,
		CardY + 30.0f,
		CardW - 34.0f,
		19.0f,
		10,
		false);
}

void AProtoHUD::DrawMorgueCaseNotebookOverlay()
{
	UWorld* World = GetWorld();
	AProtoPlayerController* PC = Cast<AProtoPlayerController>(GetOwningPlayerController());
	const AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (!Canvas || !World || !PC || !GS || !PC->IsCaseNotebookOpen() || !GS->IsMorgueMissionActive())
	{
		if (PC)
		{
			PC->SetHoveredNotebookChoiceIndex(INDEX_NONE);
		}
		return;
	}

	float MouseX = -1000.0f;
	float MouseY = -1000.0f;
	const bool bHasMouse = PC->GetMousePosition(MouseX, MouseY);
	int32 HoveredChoice1Based = INDEX_NONE;

	const float PanelW = FMath::Min(880.0f, Canvas->SizeX - 64.0f);
	const float PanelH = FMath::Min(490.0f, Canvas->SizeY - 120.0f);
	const float PanelX = (Canvas->SizeX - PanelW) * 0.5f;
	const float PanelY = (Canvas->SizeY - PanelH) * 0.5f - 8.0f;

	DrawLigneBox(PanelX, PanelY, PanelW, PanelH, FLinearColor(0.06f, 0.088f, 0.114f, 0.97f), FLinearColor(0.88f, 0.66f, 0.18f, 1.0f), 7.0f, true);

	DrawLigneText(
		FString::Printf(TEXT("사건 수첩 // 모르그 항로 (%d / %d 단서 확보)   [TAB] 닫기"), GS->GetCollectedClueCount(), GS->GetTotalRequiredClues()),
		FLinearColor(0.98f, 0.82f, 0.34f, 1.0f),
		PanelX + 20.0f,
		PanelY + 14.0f,
		13,
		true);

	// 4-Species Witness Summary Strip
	DrawLigneBox(PanelX + 20.0f, PanelY + 48.0f, PanelW - 40.0f, 68.0f, FLinearColor(0.09f, 0.125f, 0.155f, 0.95f), FLinearColor(0.36f, 0.84f, 0.84f, 1.0f), 4.0f, false);
	DrawLigneText(TEXT("4종족 목격자 교차 진술 (새벽 02:17 벨포르 클램프-07):"), FLinearColor(0.45f, 0.88f, 0.90f, 1.0f), PanelX + 32.0f, PanelY + 54.0f, 10, true);
	DrawLigneText(TEXT("  [인간] 마르셀: 제국 공용어 고함   |   [벨라리] 타르-셈: 이중 음색 벨라리어 경고"), FLinearColor(0.90f, 0.94f, 0.97f, 1.0f), PanelX + 32.0f, PanelY + 75.0f, 9, false);
	DrawLigneText(TEXT("  [오르핀] 눌: 선체 진동 『위험』   |   [기계수도사] 세라프-9: 비자연 인공 파형 코드"), FLinearColor(0.90f, 0.94f, 0.97f, 1.0f), PanelX + 32.0f, PanelY + 95.0f, 9, false);

	// Clue checklist (5 physical clues)
	const TCHAR* ClueLabels[5] = {
		TEXT("EV-01: 클램프-07 질량 센서 로그 (18,420 kg → 18,336 kg, 연료 배출 없이 -84 kg)"),
		TEXT("EV-02: 무중력 천장 자석 부츠 흔적 & 인간용 외골격 냉각수 (벨라리 착용 불가)"),
		TEXT("EV-03: 45cm 재활용 해치 패킹 긁힘 & 구형 인양 외골격 인공 근섬유"),
		TEXT("EV-04: 비상 번역기 로그 (02:17 셀레스트 모르그 4종족 동시 경고 송출)"),
		TEXT("EV-05: 찢어진 성도 메모 (「침묵 항로, 제3 중력우물, 카일에게는 절대 비밀」)")
	};

	float CurY = PanelY + 128.0f;
	for (int32 i = 0; i < 5; ++i)
	{
		const bool bHas = GS->IsClueCollected(i);
		const FString Line = bHas
			? FString::Printf(TEXT("[확보 완료] %s"), ClueLabels[i])
			: FString::Printf(TEXT("[미확보  ] EV-0%d: 벨포르 클램프-07 현장 단말기를 [E]로 조사하세요"), i + 1);
		DrawLigneText(Line, bHas ? FLinearColor(0.38f, 0.94f, 0.72f, 1.0f) : FLinearColor(0.54f, 0.60f, 0.66f, 0.92f), PanelX + 26.0f, CurY, 10, bHas);
		CurY += 25.0f;
	}

	// Interactive 2-Stage Deduction Panel (Supports Mouse Hover+Click AND [1]/[2]/[3])
	const float DedY = CurY + 10.0f;
	const float DedH = PanelY + PanelH - DedY - 16.0f;
	DrawLigneBox(PanelX + 20.0f, DedY, PanelW - 40.0f, DedH, FLinearColor(0.08f, 0.11f, 0.14f, 0.96f), FLinearColor(0.88f, 0.66f, 0.18f, 1.0f), 5.0f, false);

	if (GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::DeductionConfrontation)
	{
		const int32 Step = GS->GetDeductionStep();
		const TCHAR* PromptHeader = (Step == 0)
			? TEXT("추리 1/2: 왜 02시 17분에 네 종족이 각자 다른 언어를 들었는가? (클릭 또는 [1~3])")
			: TEXT("추리 2/2 — 최종 지목: 밀실 셔틀의 진범을 지목하라! (클릭 또는 [1~3])");
		const TCHAR* Opts[3] = {
			(Step == 0) ? TEXT("[1] 벨라리 인부 타르-셈이 이중 성대로 다른 종족 목소리를 흉내 냈다") : TEXT("[1] 카일 렌: 인간용 외골격 + 45cm 재활용 해치 + -84kg 질량 로그 + 성도 메모"),
			(Step == 0) ? TEXT("[2] 셀레스트가 비상 번역기를 가동해 4종족에게 동시에 경고를 송출했다") : TEXT("[2] 타르-셈: 황색 신문에 보도된 벨라리 인부의 긴 팔과 이중 발성"),
			(Step == 0) ? TEXT("[3] 서로 다른 4종족 공범 4명이 동시에 나이트 스왈로우에 침입했다") : TEXT("[3] 카일 렌 (허세): 물리적 탈출 증거 없이 항로 동기만으로 지목한다")
		};

		DrawLigneText(
			PromptHeader,
			(Step == 0) ? FLinearColor(1.0f, 0.84f, 0.30f, 1.0f) : FLinearColor(1.0f, 0.42f, 0.34f, 1.0f),
			PanelX + 34.0f,
			DedY + 10.0f,
			10,
			true);

		const float RowX = PanelX + 34.0f;
		const float RowW = PanelW - 68.0f;
		for (int32 k = 0; k < 3; ++k)
		{
			const float RY = DedY + 36.0f + k * 30.0f;
			const bool bHover = bHasMouse && MouseX >= RowX && MouseX <= (RowX + RowW) && MouseY >= RY && MouseY <= (RY + 26.0f);
			if (bHover)
			{
				HoveredChoice1Based = k + 1;
			}
			DrawLigneBox(
				RowX,
				RY,
				RowW,
				26.0f,
				bHover ? FLinearColor(0.20f, 0.16f, 0.06f, 0.98f) : FLinearColor(0.06f, 0.09f, 0.12f, 0.92f),
				bHover ? FLinearColor(1.0f, 0.86f, 0.28f, 1.0f) : FLinearColor(0.36f, 0.72f, 0.80f, 0.85f),
				4.0f,
				false);
			DrawLigneText(
				bHover ? (FString(TEXT("▶ ")) + Opts[k]) : FString(Opts[k]),
				bHover ? FLinearColor(1.0f, 0.94f, 0.62f, 1.0f) : FLinearColor(0.92f, 0.95f, 0.98f, 1.0f),
				RowX + 12.0f,
				RY + 4.0f,
				10,
				bHover);
		}

		if (!GS->GetLastDeductionFeedback().IsEmpty())
		{
			const FLinearColor FbCol = GS->WasLastDeductionError()
				? FLinearColor(1.0f, 0.45f, 0.42f, 1.0f)
				: FLinearColor(0.42f, 0.96f, 0.72f, 1.0f);
			DrawLigneText(GS->GetLastDeductionFeedback(), FbCol, PanelX + 34.0f, DedY + 130.0f, 9, true);
		}
	}
	else if (GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::InvestigateClamp07)
	{
		DrawLigneText(
			FString::Printf(TEXT("추리 잠금: 클램프-07의 물리 단서 %d종을 모두 확보하세요 (%d개 남음). 현장 NPC와 대화해 단서를 활용할 수 있습니다."),
				GS->GetTotalRequiredClues(),
				FMath::Max(0, GS->GetTotalRequiredClues() - GS->GetCollectedClueCount())),
			FLinearColor(0.78f, 0.86f, 0.92f, 0.96f),
			PanelX + 34.0f,
			DedY + 22.0f,
			10,
			false);
	}
	else
	{
		DrawLigneText(TEXT("추리 완료 — 카일 렌의 알리바이가 붕괴했습니다! 벨포르 도크-07에서 메카 워든을 제압하세요."), FLinearColor(0.40f, 0.95f, 0.72f, 1.0f), PanelX + 34.0f, DedY + 22.0f, 10, true);
	}

	PC->SetHoveredNotebookChoiceIndex(HoveredChoice1Based);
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

// Copyright Proto_00. All Rights Reserved.

#include "ProtoHUD.h"
#include "AbilitySystemComponent.h"
#include "Boss/ProtoBossCharacter.h"
#include "Character/ProtoEnemyCharacter.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Character/ProtoPlayerController.h"
#include "Cinematics/ProtoCutsceneSubsystem.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/ProtoGameStateBase.h"
#include "GAS/ProtoAttributeSet.h"
#include "HAL/IConsoleManager.h"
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
	if (ProtoPC && ProtoPC->IsDialogueActive())
	{
		// Cinematic RPG Dialogue Mode: hide combat clutter, render RPG conversation overlay & chapter banner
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

	// 1. Top-Left OVA RPG Case Quest Tracker
	const float BoxX = 18.0f;
	const float BoxY = 16.0f;
	const float BoxW = 432.0f;
	const float BoxH = 104.0f;
	DrawRect(FLinearColor(0.03f, 0.05f, 0.09f, 0.88f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(FLinearColor(0.85f, 0.64f, 0.30f, 0.95f), BoxX, BoxY, 4.0f, BoxH);
	DrawLine(BoxX, BoxY, BoxX + BoxW, BoxY, FLinearColor(0.85f, 0.64f, 0.30f, 0.7f), 1.5f);

	DrawText(
		FString::Printf(TEXT("ACT %d // CASE #MORGUE-001: BELFORT CLAMP-07"), ActIdx),
		FLinearColor(0.95f, 0.76f, 0.42f, 1.0f),
		BoxX + 12.0f,
		BoxY + 7.0f);

	FString PhaseLine;
	FLinearColor PhaseCol(0.76f, 0.90f, 0.98f, 1.0f);
	if (Phase == EProtoMorgueMissionPhase::InvestigateClamp07)
	{
		PhaseLine = FString::Printf(TEXT("OBJECTIVE: Clues %d/%d  |  Witnesses %d/4  [E] Talk/Inspect"), Found, Total, Witnesses);
	}
	else if (Phase == EProtoMorgueMissionPhase::DeductionConfrontation)
	{
		PhaseLine = TEXT("ALL 5 CLUES SECURED! Confront KYLE REN [E] or open [TAB]");
		PhaseCol = FLinearColor(1.0f, 0.84f, 0.25f, 1.0f);
	}
	else if (Phase == EProtoMorgueMissionPhase::BossConfrontation)
	{
		PhaseLine = TEXT("CLIMAX: Neutralize Kyle Ren's Heavy Exoskeleton Frame!");
		PhaseCol = FLinearColor(1.0f, 0.38f, 0.34f, 1.0f);
	}
	else if (Phase == EProtoMorgueMissionPhase::MissionCleared)
	{
		PhaseLine = TEXT("EPILOGUE: Speak with Emile Vauban [E] to seal the archive");
		PhaseCol = FLinearColor(0.38f, 0.92f, 0.66f, 1.0f);
	}
	DrawText(PhaseLine, PhaseCol, BoxX + 12.0f, BoxY + 29.0f);
	DrawText(
		FString::Printf(TEXT("STANCE: %s"), *GS->GetStoryDispositionLabel()),
		FLinearColor(0.48f, 0.86f, 0.98f, 0.95f),
		BoxX + 12.0f,
		BoxY + 52.0f);
	DrawText(TEXT("[E] Talk / Inspect Clue   [TAB] Case Notebook   [F1] Telemetry"), FLinearColor(0.62f, 0.76f, 0.88f, 0.95f), BoxX + 12.0f, BoxY + 76.0f);

	// 2. Screen-Projected 3D Clue Beacon Labels (ZERO WidgetComponent!)
	const APawn* PlayerPawn = PC->GetPawn();
	const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
	for (TActorIterator<AProtoClueInteractable> It(World); It; ++It)
	{
		AProtoClueInteractable* Clue = *It;
		if (!IsValid(Clue))
		{
			continue;
		}
		const FVector MarkerWorld = Clue->GetActorLocation() + FVector(0.0, 0.0, 168.0);
		FVector2D ScreenPos;
		if (!PC->ProjectWorldLocationToScreen(MarkerWorld, ScreenPos, true))
		{
			continue;
		}
		if (ScreenPos.X < 20.0 || ScreenPos.X > Canvas->SizeX - 20.0 || ScreenPos.Y < 20.0 || ScreenPos.Y > Canvas->SizeY - 90.0)
		{
			continue;
		}

		const float Dist2D = PlayerPawn ? FVector::Dist2D(PlayerLoc, Clue->GetActorLocation()) : 9999.0f;
		const bool bInRange = (Dist2D <= Clue->InteractionRadiusCm);
		const FString Label = Clue->IsCollected()
			? FString::Printf(TEXT("[OK] %s"), *Clue->ClueCode)
			: (bInRange
				? FString::Printf(TEXT("[E] INSPECT %s: %s"), *Clue->ClueCode, *Clue->ClueTitle)
				: FString::Printf(TEXT("? %s: %s"), *Clue->ClueCode, *Clue->ClueTitle));

		const float TagW = FMath::Clamp(static_cast<float>(Label.Len()) * 7.6f + 16.0f, 84.0f, 320.0f);
		const float TagX = ScreenPos.X - TagW * 0.5f;
		const float TagY = ScreenPos.Y - 22.0f;
		const FLinearColor BgCol = Clue->IsCollected()
			? FLinearColor(0.04f, 0.14f, 0.12f, 0.78f)
			: (bInRange ? FLinearColor(0.22f, 0.15f, 0.03f, 0.92f) : FLinearColor(0.03f, 0.05f, 0.09f, 0.80f));
		const FLinearColor TxtCol = Clue->IsCollected()
			? FLinearColor(0.42f, 0.92f, 0.72f, 0.95f)
			: (bInRange ? FLinearColor(1.0f, 0.88f, 0.35f, 1.0f) : FLinearColor(0.84f, 0.90f, 0.96f, 0.90f));

		DrawRect(BgCol, TagX, TagY, TagW, 22.0f);
		DrawText(Label, TxtCol, TagX + 8.0f, TagY + 4.0f);
	}

	// 3. Recent Inspected Clue & Vauban Noir Dialogue Card (visible for 9 seconds after inspection)
	if (GS->GetSecondsSinceLastClueInspect() <= 9.0f && !GS->GetLastInspectedClueCode().IsEmpty())
	{
		const float CardW = FMath::Min(760.0f, Canvas->SizeX - 60.0f);
		const float CardH = 84.0f;
		const float CardX = (Canvas->SizeX - CardW) * 0.5f;
		const float CardY = Canvas->SizeY - 178.0f;
		DrawRect(FLinearColor(0.03f, 0.05f, 0.09f, 0.92f), CardX, CardY, CardW, CardH);
		DrawRect(FLinearColor(0.32f, 0.78f, 0.94f, 0.95f), CardX, CardY, 4.0f, CardH);
		DrawText(
			FString::Printf(TEXT("EVIDENCE LOGGED // %s: %s"), *GS->GetLastInspectedClueCode(), *GS->GetLastInspectedClueTitle()),
			FLinearColor(0.98f, 0.82f, 0.42f, 1.0f),
			CardX + 14.0f,
			CardY + 8.0f);
		DrawText(GS->GetLastInspectedClueSummary(), FLinearColor(0.90f, 0.94f, 0.98f, 1.0f), CardX + 14.0f, CardY + 30.0f);
		DrawText(FString::Printf(TEXT("[EMILE VAUBAN] %s"), *GS->GetLastInspectedVaubanNote()), FLinearColor(0.55f, 0.88f, 0.98f, 1.0f), CardX + 14.0f, CardY + 54.0f);
	}

	// 4. Mission Cleared Epilogue Banner
	if (Phase == EProtoMorgueMissionPhase::MissionCleared)
	{
		const float BannerW = 620.0f;
		const float BannerH = 92.0f;
		const float BannerX = (Canvas->SizeX - BannerW) * 0.5f;
		const float BannerY = Canvas->SizeY * 0.22f;
		DrawRect(FLinearColor(0.02f, 0.06f, 0.08f, 0.92f), BannerX, BannerY, BannerW, BannerH);
		DrawLine(BannerX, BannerY, BannerX + BannerW, BannerY, FLinearColor(0.38f, 0.92f, 0.66f, 1.0f), 2.5f);
		DrawText(TEXT("TRUE ENDING // CASE #MORGUE-001 CLOSED"), FLinearColor(0.45f, 0.96f, 0.72f, 1.0f), BannerX + 18.0f, BannerY + 12.0f, nullptr, 1.25f);
		DrawText(TEXT("Kyle Ren's exoskeleton neutralized. Celeste & Ines Morgue's lullaby warning preserved."), FLinearColor(0.90f, 0.95f, 0.98f, 1.0f), BannerX + 18.0f, BannerY + 42.0f);
		DrawText(TEXT("\"Do not open the door. Let silence pass first.\" — Belfort Clamp-07 Archive"), FLinearColor(0.96f, 0.82f, 0.48f, 1.0f), BannerX + 18.0f, BannerY + 64.0f);
	}
}

void AProtoHUD::DrawWrappedCanvasText(
	const FString& Text,
	const FLinearColor& Color,
	float StartX,
	float StartY,
	float MaxWidthPx,
	float LineHeightPx,
	float Scale)
{
	if (!Canvas || Text.IsEmpty())
	{
		return;
	}

	const float AvgCharW = 7.4f * Scale;
	const int32 MaxCharsPerLine = FMath::Max(16, FMath::FloorToInt(MaxWidthPx / FMath::Max(AvgCharW, 1.0f)));

	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "), true);

	FString CurrentLine;
	float CurY = StartY;

	for (const FString& Word : Words)
	{
		if (CurrentLine.IsEmpty())
		{
			CurrentLine = Word;
		}
		else if ((CurrentLine.Len() + 1 + Word.Len()) <= MaxCharsPerLine)
		{
			CurrentLine += TEXT(" ") + Word;
		}
		else
		{
			DrawText(CurrentLine, Color, StartX, CurY, nullptr, Scale);
			CurY += LineHeightPx;
			CurrentLine = Word;
		}
	}

	if (!CurrentLine.IsEmpty())
	{
		DrawText(CurrentLine, Color, StartX, CurY, nullptr, Scale);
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

	// Dark military OVA tactical portrait frame
	DrawRect(FLinearColor(0.02f, 0.04f, 0.07f, 0.96f), X, Y, W, H);
	DrawLine(X, Y, X + W, Y, Accent, 2.0f);
	DrawLine(X, Y + H, X + W, Y + H, Accent * 0.65f, 1.5f);
	DrawLine(X, Y, X, Y + H, Accent * 0.55f, 1.0f);
	DrawLine(X + W, Y, X + W, Y + H, Accent * 0.55f, 1.0f);

	// Subtle horizontal CRT scanlines inside portrait frame
	for (float Sy = Y + 8.0f; Sy < Y + H - 24.0f; Sy += 8.0f)
	{
		DrawLine(X + 2.0f, Sy, X + W - 2.0f, Sy, FLinearColor(Accent.R, Accent.G, Accent.B, 0.08f), 1.0f);
	}

	// Stylized 80s-90s SF Anime Bust Silhouette tailored to each species/character
	const float Cx = X + W * 0.5f;
	const float BaseY = Y + H - 30.0f;
	const FLinearColor BodyDark(0.11f, 0.14f, 0.19f, 0.96f);
	const FLinearColor SkinTone(0.76f, 0.78f, 0.80f, 0.92f);

	// Shoulders & collar
	DrawRect(BodyDark, Cx - 42.0f, BaseY - 38.0f, 84.0f, 38.0f);
	DrawRect(Accent * 0.75f, Cx - 42.0f, BaseY - 38.0f, 84.0f, 6.0f);

	if (PortraitCode == TEXT("TARSEM"))
	{
		// Tall slender Belari silhouette + dual amber cheek fins
		DrawRect(FLinearColor(0.22f, 0.17f, 0.10f, 0.95f), Cx - 17.0f, BaseY - 94.0f, 34.0f, 52.0f);
		DrawRect(Accent, Cx - 23.0f, BaseY - 82.0f, 5.0f, 22.0f);
		DrawRect(Accent, Cx + 18.0f, BaseY - 82.0f, 5.0f, 22.0f);
		DrawRect(FLinearColor(1.0f, 0.86f, 0.35f, 1.0f), Cx - 11.0f, BaseY - 72.0f, 8.0f, 4.0f);
		DrawRect(FLinearColor(1.0f, 0.86f, 0.35f, 1.0f), Cx + 3.0f, BaseY - 72.0f, 8.0f, 4.0f);
	}
	else if (PortraitCode == TEXT("SERAPH"))
	{
		// Machine-Monk armored cowl + triple golden optical sensors
		DrawRect(FLinearColor(0.16f, 0.15f, 0.13f, 0.98f), Cx - 24.0f, BaseY - 92.0f, 48.0f, 50.0f);
		DrawRect(Accent, Cx - 14.0f, BaseY - 76.0f, 8.0f, 8.0f);
		DrawRect(Accent, Cx - 4.0f, BaseY - 82.0f, 8.0f, 8.0f);
		DrawRect(Accent, Cx + 6.0f, BaseY - 76.0f, 8.0f, 8.0f);
		DrawLine(Cx - 26.0f, BaseY - 95.0f, Cx + 26.0f, BaseY - 95.0f, Accent, 2.5f);
	}
	else if (PortraitCode == TEXT("NUL"))
	{
		// Orpin acoustic bio-helm + cyan wave ring
		DrawRect(FLinearColor(0.08f, 0.18f, 0.18f, 0.96f), Cx - 26.0f, BaseY - 86.0f, 52.0f, 46.0f);
		DrawRect(Accent, Cx - 18.0f, BaseY - 70.0f, 36.0f, 10.0f);
		DrawLine(Cx - 20.0f, BaseY - 52.0f, Cx + 20.0f, BaseY - 52.0f, Accent, 2.0f);
	}
	else if (PortraitCode == TEXT("KYLE"))
	{
		// Crimson salvage pilot jacket + red tactical mono-visor
		DrawRect(FLinearColor(0.32f, 0.08f, 0.08f, 0.98f), Cx - 44.0f, BaseY - 40.0f, 88.0f, 40.0f);
		DrawRect(SkinTone, Cx - 20.0f, BaseY - 88.0f, 40.0f, 44.0f);
		DrawRect(FLinearColor(0.14f, 0.06f, 0.07f, 0.98f), Cx - 22.0f, BaseY - 94.0f, 44.0f, 14.0f);
		DrawRect(FLinearColor(1.0f, 0.18f, 0.18f, 1.0f), Cx - 16.0f, BaseY - 74.0f, 32.0f, 7.0f);
	}
	else
	{
		// Vauban / Marcel OVA human investigator portrait + visor/collar
		DrawRect(SkinTone, Cx - 19.0f, BaseY - 88.0f, 38.0f, 44.0f);
		DrawRect(FLinearColor(0.10f, 0.12f, 0.16f, 0.98f), Cx - 21.0f, BaseY - 94.0f, 42.0f, 15.0f);
		DrawRect(Accent, Cx - 14.0f, BaseY - 73.0f, 28.0f, 5.0f);
	}

	// Animated voice waveform equalizer bar along bottom of portrait card
	const float TimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	const int32 NumBars = 12;
	const float BarAreaW = W - 16.0f;
	const float BarStep = BarAreaW / static_cast<float>(NumBars);
	for (int32 i = 0; i < NumBars; ++i)
	{
		const float Wave = bIsSpeaking
			? (0.25f + 0.75f * FMath::Abs(FMath::Sin(TimeSec * 14.0f + i * 0.75f)))
			: 0.15f;
		const float BarH = 16.0f * Wave;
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

	// Track closest NPC so only the closest bark is shown prominently if multiple overlap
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

		const float HeadOffsetZ = (Npc->Archetype == EProtoNpcArchetype::BelariWorker) ? 228.0f : 204.0f;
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

		// Quest marker badge (! / !! / ? / star) floating cleanly above nameplate
		if (!Marker.IsEmpty())
		{
			const float MW = 26.0f;
			const float MH = 22.0f;
			const float MX = ScreenPos.X - MW * 0.5f;
			const float MY = ScreenPos.Y - 48.0f;
			const FLinearColor MarkerBg = (Marker == TEXT("!!"))
				? FLinearColor(0.75f, 0.08f, 0.10f, 0.96f)
				: (Marker == TEXT("★") ? FLinearColor(0.10f, 0.58f, 0.38f, 0.96f) : FLinearColor(0.10f, 0.14f, 0.20f, 0.90f));
			const FLinearColor MarkerTxt = (Marker == TEXT("!") || Marker == TEXT("!!"))
				? FLinearColor(1.0f, 0.88f, 0.28f, 1.0f)
				: FLinearColor(0.82f, 0.96f, 1.0f, 1.0f);
			DrawRect(MarkerBg, MX, MY, MW, MH);
			DrawLine(MX, MY, MX + MW, MY, Accent, 2.0f);
			DrawText(Marker, MarkerTxt, MX + (Marker.Len() > 1 ? 5.0f : 9.0f), MY + 3.0f);
		}

		// Nameplate + [E] TALK interactive RPG prompt
		const FString Label = bInRange
			? FString::Printf(TEXT("[E] TALK // %s"), *Npc->DisplayName)
			: FString::Printf(TEXT("%s  (%s)"), *Npc->DisplayName, *Npc->RoleTag);
		const float PlateW = FMath::Clamp(static_cast<float>(Label.Len()) * 7.5f + 18.0f, 110.0f, 340.0f);
		const float PlateX = ScreenPos.X - PlateW * 0.5f;
		const float PlateY = ScreenPos.Y - 22.0f;
		const FLinearColor PlateBg = bInRange
			? FLinearColor(0.18f, 0.12f, 0.03f, 0.94f)
			: FLinearColor(0.03f, 0.05f, 0.09f, 0.84f);
		const FLinearColor PlateTxt = bInRange
			? FLinearColor(1.0f, 0.90f, 0.38f, 1.0f)
			: FLinearColor(0.88f, 0.94f, 0.98f, 0.95f);

		DrawRect(PlateBg, PlateX, PlateY, PlateW, 22.0f);
		DrawRect(Accent, PlateX, PlateY, 3.5f, 22.0f);
		DrawText(Label, PlateTxt, PlateX + 9.0f, PlateY + 4.0f);
	}

	// Render overhead RPG speech bubble (Bark) for the closest nearby NPC
	if (IsValid(ClosestBarkNpc))
	{
		const FString Bark = ClosestBarkNpc->GetContextualBark(GS);
		if (!Bark.IsEmpty())
		{
			const float HeadOffsetZ = (ClosestBarkNpc->Archetype == EProtoNpcArchetype::BelariWorker) ? 286.0f : 262.0f;
			FVector2D BarkPos;
			if (PC->ProjectWorldLocationToScreen(ClosestBarkNpc->GetActorLocation() + FVector(0.0, 0.0, HeadOffsetZ), BarkPos, true))
			{
				const float BubbleW = FMath::Clamp(static_cast<float>(Bark.Len()) * 6.8f + 22.0f, 210.0f, 430.0f);
				const float BubbleH = (Bark.Len() > 54) ? 44.0f : 26.0f;
				const float BX = FMath::Clamp(BarkPos.X - BubbleW * 0.5f, 18.0f, Canvas->SizeX - BubbleW - 18.0f);
				const float BY = FMath::Clamp(BarkPos.Y - BubbleH, 108.0f, Canvas->SizeY - 160.0f);
				const FLinearColor Accent = ClosestBarkNpc->GetAccentColor();

				DrawRect(FLinearColor(0.02f, 0.04f, 0.08f, 0.88f), BX, BY, BubbleW, BubbleH);
				DrawLine(BX, BY, BX + BubbleW, BY, Accent, 1.5f);
				DrawWrappedCanvasText(Bark, FLinearColor(0.92f, 0.96f, 1.0f, 0.98f), BX + 10.0f, BY + 5.0f, BubbleW - 20.0f, 18.0f, 0.92f);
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

	const AProtoPlayerController* PC = Cast<AProtoPlayerController>(GetOwningPlayerController());
	if (!PC || !PC->IsDialogueActive())
	{
		return;
	}

	const FProtoDialogueNode& Node = PC->GetCurrentDialogueNode();
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;

	// 1. Subtle RPG cinematic top/bottom framing bands (preserves the zoomed-in 3D two-shot!)
	const float TopBandH = 42.0f;
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.82f), 0.0f, 0.0f, W, TopBandH);
	DrawLine(0.0f, TopBandH, W, TopBandH, Node.AccentColor * 0.65f, 1.5f);
	DrawText(
		TEXT("INTERACTIVE STORY MODE // BELFORT CLAMP-07"),
		FLinearColor(0.70f, 0.84f, 0.94f, 0.90f),
		24.0f,
		13.0f);
	DrawText(
		TEXT("[1-4] Choose   [SPACE / E / LMB] Advance   [ESC] Close"),
		FLinearColor(0.74f, 0.86f, 0.95f, 0.90f),
		W - 410.0f,
		13.0f);

	// 2. Main Bottom RPG Dialogue Panel
	const int32 NumChoices = Node.Choices.Num();
	const float PanelW = FMath::Min(1040.0f, W - 64.0f);
	const float PanelH = (NumChoices > 0) ? (184.0f + NumChoices * 30.0f) : 186.0f;
	const float PanelX = (W - PanelW) * 0.5f;
	const float PanelY = H - PanelH - 18.0f;

	DrawRect(FLinearColor(0.02f, 0.04f, 0.08f, 0.94f), PanelX, PanelY, PanelW, PanelH);
	DrawRect(Node.AccentColor, PanelX, PanelY, 5.0f, PanelH);
	DrawLine(PanelX, PanelY, PanelX + PanelW, PanelY, Node.AccentColor, 2.0f);

	// Left OVA Tactical Portrait Emblem
	const float PortX = PanelX + 18.0f;
	const float PortY = PanelY + 16.0f;
	const float PortW = 128.0f;
	const float PortH = 148.0f;
	const bool bSpeaking = !PC->IsDialogueTypewriterFinished();
	DrawTacticalPortraitEmblem(PortX, PortY, PortW, PortH, Node.PortraitCode, Node.AccentColor, bSpeaking);

	// Mood tag below portrait
	DrawRect(FLinearColor(0.06f, 0.09f, 0.14f, 0.95f), PortX, PortY + PortH + 4.0f, PortW, 20.0f);
	DrawText(
		FString::Printf(TEXT("MOOD: %s"), *Node.SpeakerMood),
		Node.AccentColor,
		PortX + 8.0f,
		PortY + PortH + 6.0f,
		nullptr,
		0.88f);

	// Speaker Nameplate + Role
	const float TextX = PortX + PortW + 22.0f;
	const float TextW = PanelW - (PortW + 58.0f);
	DrawText(Node.SpeakerName, FLinearColor(0.98f, 0.99f, 1.0f, 1.0f), TextX, PanelY + 14.0f, nullptr, 1.28f);
	DrawText(Node.SpeakerRole, Node.AccentColor, TextX + 220.0f, PanelY + 19.0f, nullptr, 0.95f);
	DrawLine(TextX, PanelY + 42.0f, TextX + TextW, PanelY + 42.0f, FLinearColor(Node.AccentColor.R, Node.AccentColor.G, Node.AccentColor.B, 0.35f), 1.0f);

	// Stage Direction Cue
	float BodyY = PanelY + 50.0f;
	if (!Node.StageDirection.IsEmpty())
	{
		DrawWrappedCanvasText(Node.StageDirection, FLinearColor(0.62f, 0.78f, 0.88f, 0.92f), TextX, BodyY, TextW, 18.0f, 0.92f);
		BodyY += (Node.StageDirection.Len() > 96) ? 40.0f : 24.0f;
	}

	// Typewriter-Revealed Spoken Dialogue Line
	const FString RevealedText = PC->GetTypewriterRevealedLine();
	DrawWrappedCanvasText(RevealedText, FLinearColor(0.95f, 0.97f, 1.0f, 1.0f), TextX, BodyY, TextW, 22.0f, 1.08f);

	// Branching RPG Choices OR Linear Continue Prompt
	if (NumChoices > 0)
	{
		float ChoiceY = PanelY + PanelH - (NumChoices * 30.0f) - 12.0f;
		for (int32 i = 0; i < NumChoices; ++i)
		{
			const FProtoDialogueChoice& Choice = Node.Choices[i];
			FString LockReason;
			const bool bUnlocked = PC->IsDialogueChoiceUnlocked(Choice, LockReason);

			FLinearColor TagCol(0.45f, 0.88f, 0.98f, 1.0f);
			FLinearColor RowBg(0.05f, 0.09f, 0.14f, 0.92f);
			if (!bUnlocked)
			{
				TagCol = FLinearColor(0.48f, 0.52f, 0.58f, 0.85f);
				RowBg = FLinearColor(0.04f, 0.05f, 0.07f, 0.86f);
			}
			else if (Choice.bTriggersBossConfrontation || Choice.ChoiceTag.Contains(TEXT("ACCUSATION")) || Choice.ChoiceTag.Contains(TEXT("ENGAGE")))
			{
				TagCol = FLinearColor(1.0f, 0.36f, 0.32f, 1.0f);
				RowBg = FLinearColor(0.18f, 0.05f, 0.06f, 0.94f);
			}
			else if (Choice.ChoiceTag.Contains(TEXT("EVIDENCE")))
			{
				TagCol = FLinearColor(1.0f, 0.84f, 0.28f, 1.0f);
				RowBg = FLinearColor(0.16f, 0.12f, 0.04f, 0.94f);
			}
			else if (Choice.ChoiceTag.Contains(TEXT("EMPATHY")))
			{
				TagCol = FLinearColor(0.38f, 0.94f, 0.68f, 1.0f);
			}

			DrawRect(RowBg, TextX, ChoiceY, TextW, 25.0f);
			DrawRect(TagCol, TextX, ChoiceY, 3.5f, 25.0f);

			const FString RowLabel = bUnlocked
				? FString::Printf(TEXT("[%d] %s  %s"), i + 1, *Choice.ChoiceTag, *Choice.ChoiceText)
				: FString::Printf(TEXT("[%d] [LOCKED] %s  (%s)"), i + 1, *Choice.ChoiceText, *LockReason);

			DrawText(
				RowLabel,
				bUnlocked ? FLinearColor(0.94f, 0.97f, 1.0f, 1.0f) : FLinearColor(0.52f, 0.56f, 0.64f, 0.90f),
				TextX + 10.0f,
				ChoiceY + 5.0f,
				nullptr,
				0.96f);
			ChoiceY += 30.0f;
		}
	}
	else
	{
		const FString Prompt = bSpeaking ? TEXT("[SPACE / E] REVEAL ALL") : TEXT("[SPACE / E / LMB] CONTINUE  >>");
		DrawRect(FLinearColor(0.06f, 0.11f, 0.17f, 0.92f), PanelX + PanelW - 252.0f, PanelY + PanelH - 34.0f, 236.0f, 24.0f);
		DrawText(Prompt, Node.AccentColor, PanelX + PanelW - 242.0f, PanelY + PanelH - 29.0f);
	}

	// Locked choice feedback strip if player pressed a clue-gated choice early
	const FString LockedFeedback = PC->GetActiveLockedChoiceFeedback();
	if (!LockedFeedback.IsEmpty())
	{
		DrawRect(FLinearColor(0.58f, 0.08f, 0.10f, 0.95f), TextX, PanelY - 28.0f, TextW, 24.0f);
		DrawText(LockedFeedback, FLinearColor(1.0f, 0.92f, 0.88f, 1.0f), TextX + 12.0f, PanelY - 23.0f);
	}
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

	const float BannerW = FMath::Min(680.0f, Canvas->SizeX - 80.0f);
	const float BannerH = 68.0f;
	const float BannerX = (Canvas->SizeX - BannerW) * 0.5f;
	const float BannerY = 58.0f;

	DrawRect(FLinearColor(0.02f, 0.04f, 0.07f, 0.88f * Alpha), BannerX, BannerY, BannerW, BannerH);
	DrawLine(BannerX, BannerY, BannerX + BannerW, BannerY, FLinearColor(0.95f, 0.76f, 0.36f, 0.95f * Alpha), 2.0f);
	DrawLine(BannerX, BannerY + BannerH, BannerX + BannerW, BannerY + BannerH, FLinearColor(0.32f, 0.78f, 0.96f, 0.65f * Alpha), 1.5f);

	DrawText(
		GS->GetActiveChapterBannerTitle(),
		FLinearColor(0.98f, 0.86f, 0.48f, Alpha),
		BannerX + 22.0f,
		BannerY + 11.0f,
		nullptr,
		1.28f);
	DrawText(
		GS->GetActiveChapterBannerSubtitle(),
		FLinearColor(0.84f, 0.92f, 0.98f, 0.95f * Alpha),
		BannerX + 22.0f,
		BannerY + 41.0f,
		nullptr,
		0.95f);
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

	// Avoid overlapping with recent clue inspection card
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

	const float CardW = FMath::Min(740.0f, Canvas->SizeX - 60.0f);
	const float CardH = 68.0f;
	const float CardX = (Canvas->SizeX - CardW) * 0.5f;
	const float CardY = Canvas->SizeY - 166.0f;

	DrawRect(FLinearColor(0.02f, 0.05f, 0.09f, 0.90f * Alpha), CardX, CardY, CardW, CardH);
	DrawRect(FLinearColor(0.32f, 0.84f, 0.98f, 0.95f * Alpha), CardX, CardY, 4.0f, CardH);
	DrawText(
		FString::Printf(TEXT("RADIO COMMS // %s"), *GS->GetActiveCommsSpeaker()),
		FLinearColor(0.45f, 0.90f, 1.0f, Alpha),
		CardX + 14.0f,
		CardY + 8.0f,
		nullptr,
		0.95f);
	DrawWrappedCanvasText(
		GS->GetActiveCommsLine(),
		FLinearColor(0.92f, 0.96f, 1.0f, Alpha),
		CardX + 14.0f,
		CardY + 28.0f,
		CardW - 28.0f,
		18.0f,
		0.95f);
}

void AProtoHUD::DrawMorgueCaseNotebookOverlay()
{
	UWorld* World = GetWorld();
	const AProtoPlayerController* PC = Cast<AProtoPlayerController>(GetOwningPlayerController());
	const AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (!Canvas || !World || !PC || !GS || !PC->IsCaseNotebookOpen() || !GS->IsMorgueMissionActive())
	{
		return;
	}

	const float PanelW = FMath::Min(820.0f, Canvas->SizeX - 80.0f);
	const float PanelH = FMath::Min(440.0f, Canvas->SizeY - 140.0f);
	const float PanelX = (Canvas->SizeX - PanelW) * 0.5f;
	const float PanelY = (Canvas->SizeY - PanelH) * 0.5f - 10.0f;

	DrawRect(FLinearColor(0.02f, 0.04f, 0.07f, 0.95f), PanelX, PanelY, PanelW, PanelH);
	DrawLine(PanelX, PanelY, PanelX + PanelW, PanelY, FLinearColor(0.88f, 0.66f, 0.30f, 1.0f), 2.5f);

	DrawText(
		FString::Printf(TEXT("CASE NOTEBOOK // MORGUE ROUTE (%d / %d CLUES)   [TAB] Close"), GS->GetCollectedClueCount(), GS->GetTotalRequiredClues()),
		FLinearColor(0.98f, 0.82f, 0.42f, 1.0f),
		PanelX + 18.0f,
		PanelY + 14.0f,
		nullptr,
		1.15f);

	// 4-Species Witness Summary Strip
	DrawRect(FLinearColor(0.05f, 0.09f, 0.14f, 0.92f), PanelX + 18.0f, PanelY + 46.0f, PanelW - 36.0f, 64.0f);
	DrawText(TEXT("4-SPECIES WITNESS MATRIX (02:17 BELFORT CLAMP-07):"), FLinearColor(0.48f, 0.86f, 0.98f, 1.0f), PanelX + 28.0f, PanelY + 52.0f);
	DrawText(TEXT("  [Human] Marcel: Imperial Common shout   |   [Belari] Tar-Sem: Dual-tone Belari warning"), FLinearColor(0.86f, 0.90f, 0.95f, 1.0f), PanelX + 28.0f, PanelY + 72.0f);
	DrawText(TEXT("  [Orpin] Nul: Hull vibration 'DANGER'    |   [Machine-Monk] Seraph-9: Non-natural wave code"), FLinearColor(0.86f, 0.90f, 0.95f, 1.0f), PanelX + 28.0f, PanelY + 90.0f);

	// Clue checklist (5 physical clues)
	const TCHAR* ClueLabels[5] = {
		TEXT("EV-01: Clamp-07 Mass Log (18,420 kg -> 18,336 kg, -84 kg delta)"),
		TEXT("EV-02: Ceiling Mag-Boot Prints & Human Exoskeleton Coolant (Belari cannot wear)"),
		TEXT("EV-03: Gravity Well & 45cm Recycling Hatch Seal Scratches + Artificial Muscle Fibers"),
		TEXT("EV-04: Emergency Translator Log (02:17 Celeste Morgue 4-Species Simultaneous Broadcast)"),
		TEXT("EV-05: Torn Paper Star Chart Memo ('Silent Route, 3rd Gravity Well, Do Not Tell Kyle')")
	};

	float CurY = PanelY + 122.0f;
	for (int32 i = 0; i < 5; ++i)
	{
		const bool bHas = GS->IsClueCollected(i);
		const FString Line = bHas
			? FString::Printf(TEXT("[VERIFIED] %s"), ClueLabels[i])
			: FString::Printf(TEXT("[LOCKED  ] EV-0%d: Explore Belfort Clamp-07 & press [E] on yellow beacon"), i + 1);
		DrawText(Line, bHas ? FLinearColor(0.45f, 0.95f, 0.72f, 1.0f) : FLinearColor(0.48f, 0.54f, 0.62f, 0.9f), PanelX + 24.0f, CurY);
		CurY += 22.0f;
	}

	// Interactive 2-Stage Deduction Panel (unlocks when 5/5 clues are secured)
	const float DedY = CurY + 12.0f;
	DrawRect(FLinearColor(0.06f, 0.08f, 0.13f, 0.95f), PanelX + 18.0f, DedY, PanelW - 36.0f, PanelY + PanelH - DedY - 16.0f);

	if (GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::DeductionConfrontation)
	{
		const int32 Step = GS->GetDeductionStep();
		if (Step == 0)
		{
			DrawText(TEXT("DEDUCTION 1/2: Why did 4 species hear 4 different languages at 02:17? (Press [1], [2], or [3])"), FLinearColor(1.0f, 0.84f, 0.30f, 1.0f), PanelX + 28.0f, DedY + 10.0f);
			DrawText(TEXT("  [1] Belari worker Tar-Sem used dual-tone mimicry to confuse witnesses"), FLinearColor(0.88f, 0.92f, 0.96f, 1.0f), PanelX + 28.0f, DedY + 34.0f);
			DrawText(TEXT("  [2] Celeste's Emergency Translator broadcast her warning to all 4 species simultaneously"), FLinearColor(0.88f, 0.92f, 0.96f, 1.0f), PanelX + 28.0f, DedY + 56.0f);
			DrawText(TEXT("  [3] Four alien accomplices broke into Night Swallow together"), FLinearColor(0.88f, 0.92f, 0.96f, 1.0f), PanelX + 28.0f, DedY + 78.0f);
		}
		else if (Step == 1)
		{
			DrawText(TEXT("DEDUCTION 2/2 — FINAL ACCUSATION: Expose the sealed-shuttle culprit! (Press [1], [2], or [3])"), FLinearColor(1.0f, 0.45f, 0.38f, 1.0f), PanelX + 28.0f, DedY + 10.0f);
			DrawText(TEXT("  [1] KYLE REN: Human exoskeleton + 45cm recycling hatch + -84kg mass log + star chart memo"), FLinearColor(0.95f, 0.96f, 0.98f, 1.0f), PanelX + 28.0f, DedY + 34.0f);
			DrawText(TEXT("  [2] TAR-SEM: Long Belari arms and dual-tone voice reported in the tabloid"), FLinearColor(0.88f, 0.92f, 0.96f, 1.0f), PanelX + 28.0f, DedY + 56.0f);
			DrawText(TEXT("  [3] KYLE REN (Bluff): Accuse on motive alone without presenting physical evidence"), FLinearColor(0.88f, 0.92f, 0.96f, 1.0f), PanelX + 28.0f, DedY + 78.0f);
		}

		if (!GS->GetLastDeductionFeedback().IsEmpty())
		{
			const FLinearColor FbCol = GS->WasLastDeductionError()
				? FLinearColor(1.0f, 0.45f, 0.42f, 1.0f)
				: FLinearColor(0.42f, 0.96f, 0.72f, 1.0f);
			DrawText(GS->GetLastDeductionFeedback(), FbCol, PanelX + 28.0f, DedY + 112.0f);
		}
	}
	else if (GS->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::InvestigateClamp07)
	{
		DrawText(
			FString::Printf(TEXT("DEDUCTION LOCKED: Collect all %d physical clues around Clamp-07 first (%d remaining)."),
				GS->GetTotalRequiredClues(),
				FMath::Max(0, GS->GetTotalRequiredClues() - GS->GetCollectedClueCount())),
			FLinearColor(0.76f, 0.84f, 0.92f, 0.95f),
			PanelX + 28.0f,
			DedY + 18.0f);
	}
	else
	{
		DrawText(TEXT("DEDUCTION COMPLETE — Kyle Ren unmasked! Engage Heavy Exoskeleton Frame in Belfort Dock-07."), FLinearColor(0.45f, 0.95f, 0.72f, 1.0f), PanelX + 28.0f, DedY + 18.0f);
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

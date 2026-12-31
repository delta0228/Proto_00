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
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProtoGameplayTags.h"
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

	RefreshHealthBarPool();
	DrawPooledHealthBars();
	DrawBossBannerHUD();
	DrawPlayerStatusHUD();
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

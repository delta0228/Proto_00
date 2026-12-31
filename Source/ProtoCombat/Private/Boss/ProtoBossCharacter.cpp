// Copyright Proto_00. All Rights Reserved.

#include "Boss/ProtoBossCharacter.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Cinematics/ProtoCutsceneSubsystem.h"
#include "Combat/ProtoDamageExecution.h"
#include "Combat/ProtoHitboxLibrary.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/ProtoGameStateBase.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "GAS/ProtoAttributeSet.h"
#include "LevelSequence.h"
#include "Materials/MaterialInterface.h"
#include "ProtoGameplayTags.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AProtoTelegraphActor::AProtoTelegraphActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	TelegraphDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("TelegraphDecal"));
	TelegraphDecal->SetupAttachment(Root);
	TelegraphDecal->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RedGlowMat(TEXT("/Game/Materials/OVA/MI_OVA_SensorRed.MI_OVA_SensorRed"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ClearPlasmaMat(TEXT("/Game/Materials/OVA/M_Master_ClearRadiusEffect.M_Master_ClearRadiusEffect"));

	OuterPerimeterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OuterPerimeterMesh"));
	OuterPerimeterMesh->SetupAttachment(Root);
	OuterPerimeterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OuterPerimeterMesh->SetCastShadow(false);
	OuterPerimeterMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 4.0f));

	InnerFillMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("InnerFillMesh"));
	InnerFillMesh->SetupAttachment(Root);
	InnerFillMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InnerFillMesh->SetCastShadow(false);
	InnerFillMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 8.0f));

	if (CylFinder.Succeeded())
	{
		OuterPerimeterMesh->SetStaticMesh(CylFinder.Object);
		InnerFillMesh->SetStaticMesh(CylFinder.Object);
	}
	if (ClearPlasmaMat.Succeeded())
	{
		OuterPerimeterMesh->SetMaterial(0, ClearPlasmaMat.Object);
	}
	else if (RedGlowMat.Succeeded())
	{
		OuterPerimeterMesh->SetMaterial(0, RedGlowMat.Object);
	}
	if (RedGlowMat.Succeeded())
	{
		InnerFillMesh->SetMaterial(0, RedGlowMat.Object);
	}
}

void AProtoTelegraphActor::InitializeFromSpec(const UDA_BossAttackSpec* InSpec)
{
	if (!InSpec)
	{
		return;
	}
	CachedSpec = InSpec->HitboxSpec;
	TotalWindupSec = FMath::Max(InSpec->WindupSec, 0.05f);
	ElapsedSec = 0.0f;
	bUnblockable = InSpec->bIsUnblockable;

	const float R = FMath::Max(CachedSpec.RadiusCm, 40.0f);
	// Cylinder BasicShape has diameter 100 cm (radius 50 cm), so scale = RadiusCm / 50.0f = exact 1:1 hitbox match!
	const float OuterScaleXY = R / 50.0f;

	if (TelegraphDecal)
	{
		if (CachedSpec.Shape == EProtoHitboxShape::LineBox)
		{
			TelegraphDecal->DecalSize = FVector(120.0f, CachedSpec.WidthCm * 0.5f, CachedSpec.LengthCm * 0.5f);
		}
		else
		{
			TelegraphDecal->DecalSize = FVector(120.0f, R, R);
		}
	}

	if (OuterPerimeterMesh)
	{
		OuterPerimeterMesh->SetRelativeScale3D(FVector(OuterScaleXY, OuterScaleXY, 0.04f));
	}
	if (InnerFillMesh)
	{
		InnerFillMesh->SetRelativeScale3D(FVector(0.15f, 0.15f, 0.05f));
	}

	SetLifeSpan(TotalWindupSec + 0.18f);
}

void AProtoTelegraphActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ElapsedSec += DeltaTime;

	if (InnerFillMesh)
	{
		const float R = FMath::Max(CachedSpec.RadiusCm, 40.0f);
		const float Progress = GetNormalizedProgress();
		const float CurScaleXY = FMath::Max(0.15f, (R / 50.0f) * Progress);
		// Slight vertical flare right at impact (Progress >= 0.98)
		const float ScaleZ = (Progress >= 0.98f) ? 0.35f : 0.05f;
		InnerFillMesh->SetRelativeScale3D(FVector(CurScaleXY, CurScaleXY, ScaleZ));
	}
}

float AProtoTelegraphActor::GetNormalizedProgress() const
{
	return FMath::Clamp(ElapsedSec / FMath::Max(TotalWindupSec, 0.05f), 0.0f, 1.0f);
}

// ============================================================================
// AProtoBossCharacter
// ============================================================================

AProtoBossCharacter::AProtoBossCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.10f;

	bIsSmallEnemy = false;
	TelegraphActorClass = AProtoTelegraphActor::StaticClass();
	EncounterCutsceneSequence = TSoftObjectPtr<ULevelSequence>(
		FSoftObjectPath(TEXT("/Game/Cinematics/LS_BossWarden_Encounter.LS_BossWarden_Encounter")));

	// Boss 450 cm tall Super Tile silhouette
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->InitCapsuleSize(95.0f, 225.0f);
		Capsule->SetCollisionObjectType(PROTO_ECC_BossHitbox);
		Capsule->SetCollisionResponseToChannel(PROTO_ECC_EnemyTarget, ECR_Block);
	}

	if (PoiseComponent)
	{
		PoiseComponent->EntityTier = EProtoPoiseEntityTier::Boss;
		PoiseComponent->BaseHeavyStunThreshold = 260.0f;
	}
}

void AProtoBossCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (const UWorld* World = GetWorld())
	{
		BeginPlayTimeSec = World->GetTimeSeconds();
	}

	// Preload Boss Encounter LevelSequence at BeginPlay so first-frame playback has zero asset-load hitch
	if (bEnableEncounterCutscene && !EncounterCutsceneSequence.IsNull())
	{
		PreloadedEncounterSequence = EncounterCutsceneSequence.LoadSynchronous();
	}

	if (HasAuthority() && AttributeSet)
	{
		AttributeSet->InitMaxHealth(1200.0f);
		AttributeSet->InitHealth(1200.0f);
		AttributeSet->InitArmour(80.0f);
	}
}

void AProtoBossCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || bIsDead)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Freeze Boss AI & attack selection while Boss Encounter Cutscene OR Morgue Investigation Hold is active
	if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
	{
		if (GS->IsBossIntroCutsceneActive() || GS->IsMorgueInvestigationHoldActive())
		{
			return;
		}
	}

	// One-shot Boss Encounter Cutscene trigger when player enters arena threshold (0.60s post-spawn settle)
	if (bEnableEncounterCutscene && !bEncounterCutsceneTriggered && (World->GetTimeSeconds() - BeginPlayTimeSec) >= 0.60)
	{
		if (AActor* EncounterPlayer = FindNearestLivePlayer())
		{
			const float DistToPlayer = FVector::Dist2D(GetActorLocation(), EncounterPlayer->GetActorLocation());
			if (DistToPlayer <= EncounterTriggerRangeCm)
			{
				bEncounterCutsceneTriggered = true;
				if (!PreloadedEncounterSequence && !EncounterCutsceneSequence.IsNull())
				{
					PreloadedEncounterSequence = EncounterCutsceneSequence.LoadSynchronous();
				}
				if (PreloadedEncounterSequence)
				{
					if (UProtoCutsceneSubsystem* CutsceneSub = World->GetSubsystem<UProtoCutsceneSubsystem>())
					{
						if (CutsceneSub->ServerTriggerBossEncounterCutscene(PreloadedEncounterSequence, this, EncounterCutsceneConfig))
						{
							// Give brief 0.55s grace after cutscene ends before first boss telegraph fires
							NextAllowedAttackTimeSec = World->GetTimeSeconds() + EncounterCutsceneConfig.ServerFallbackDurationSec + 0.55;
							return;
						}
					}
				}
			}
		}
	}

	if (ActiveAttackSpec != nullptr || IsActionBlockedByCC())
	{
		return;
	}

	if (AActor* TargetPlayer = FindNearestLivePlayer())
	{
		const float Dist2D = FVector::Dist2D(GetActorLocation(), TargetPlayer->GetActorLocation());
		if (Dist2D <= BossAggroRangeCm)
		{
			TrySelectAndStartBossAttack(TargetPlayer);
		}
	}
}

AActor* AProtoBossCharacter::FindNearestLivePlayer() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	AActor* Nearest = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	const FVector MyLoc = GetActorLocation();

	for (TActorIterator<AProtoPlayerCharacter> It(World); It; ++It)
	{
		AProtoPlayerCharacter* Player = *It;
		if (!IsValid(Player) || Player->IsDead())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(MyLoc, Player->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Nearest = Player;
		}
	}
	return Nearest;
}

const UDA_BossAttackSpec* AProtoBossCharacter::PickNextAttackSpec()
{
	const TArray<TObjectPtr<UDA_BossAttackSpec>>& Pool =
		(CurrentPhase >= 2 && Phase2Attacks.Num() > 0) ? Phase2Attacks : Phase1Attacks;

	if (Pool.Num() > 0)
	{
		const int32 Index = NextAttackCursor % Pool.Num();
		++NextAttackCursor;
		if (Pool[Index])
		{
			return Pool[Index];
		}
	}

	if (!FallbackAttackSpec)
	{
		FallbackAttackSpec = NewObject<UDA_BossAttackSpec>(this, TEXT("RuntimeFallbackBossSlam"));
		FallbackAttackSpec->AttackId = FName(TEXT("BOSS_WARDEN_DEFAULT_SLAM"));
		FallbackAttackSpec->BossId = FName(TEXT("BOSS_MECHA_WARDEN"));
		FallbackAttackSpec->HitboxSpec.Shape = EProtoHitboxShape::Circle;
		FallbackAttackSpec->HitboxSpec.DamageCategory = EProtoDamageCategory::Slam;
		FallbackAttackSpec->HitboxSpec.RadiusCm = 460.0f;
		FallbackAttackSpec->HitboxSpec.CollisionChannel = FName(TEXT("ECC_BossHitbox"));
		FallbackAttackSpec->WindupSec = 1.25f;
		FallbackAttackSpec->ActiveSec = 0.15f;
		FallbackAttackSpec->RecoverySec = 0.65f;
		FallbackAttackSpec->bIsUnblockable = true;
		FallbackAttackSpec->bEvadeableByDodgeRoll = false;
		FallbackAttackSpec->BaseDamage = 95.0f;
		FallbackAttackSpec->PoiseDamage = 45.0f;
	}
	return FallbackAttackSpec;
}

bool AProtoBossCharacter::TriggerMorgueBossConfrontation()
{
	if (!HasAuthority() || bIsDead)
	{
		return false;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	bEncounterCutsceneTriggered = true;
	EncounterCutsceneConfig.CutsceneTitle = TEXT("HOSTILE EXOSKELETON // KYLE REN [MECHA WARDEN]");
	EncounterCutsceneConfig.CutsceneSubtitle = TEXT("BELFORT CLAMP-07 // NIGHT SWALLOW (-84KG MASS DISCREPANCY)");

	if (bEnableEncounterCutscene)
	{
		if (!PreloadedEncounterSequence && !EncounterCutsceneSequence.IsNull())
		{
			PreloadedEncounterSequence = EncounterCutsceneSequence.LoadSynchronous();
		}
		if (PreloadedEncounterSequence)
		{
			if (UProtoCutsceneSubsystem* CutsceneSub = World->GetSubsystem<UProtoCutsceneSubsystem>())
			{
				if (CutsceneSub->ServerTriggerBossEncounterCutscene(PreloadedEncounterSequence, this, EncounterCutsceneConfig))
				{
					NextAllowedAttackTimeSec = World->GetTimeSeconds() + EncounterCutsceneConfig.ServerFallbackDurationSec + 0.55;
					return true;
				}
			}
		}
	}

	// Fallback if no LevelSequence present (e.g. headless automation test world): unlock combat immediately
	NextAllowedAttackTimeSec = World->GetTimeSeconds();
	return true;
}

bool AProtoBossCharacter::TrySelectAndStartBossAttack(AActor* TargetActor)
{
	if (!HasAuthority() || !IsValid(TargetActor) || ActiveAttackSpec != nullptr || IsActionBlockedByCC())
	{
		return false;
	}

	if (const UWorld* World = GetWorld())
	{
		if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
		{
			if (GS->IsBossIntroCutsceneActive() || GS->IsMorgueInvestigationHoldActive())
			{
				return false;
			}
		}
	}

	const double NowSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (NowSec < NextAllowedAttackTimeSec)
	{
		return false;
	}

	const FVector ToTarget = (TargetActor->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!ToTarget.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.0, ToTarget.Rotation().Yaw, 0.0));
	}

	if (const UDA_BossAttackSpec* Spec = PickNextAttackSpec())
	{
		StartBossAttack(Spec);
		return ActiveAttackSpec != nullptr;
	}
	return false;
}

void AProtoBossCharacter::StartBossAttack(const UDA_BossAttackSpec* AttackSpec)
{
	if (!HasAuthority() || !AttackSpec || IsActionBlockedByCC())
	{
		return;
	}

	ActiveAttackSpec = AttackSpec;
	LockedAttackOrigin = GetActorLocation();
	LockedAttackForward = GetActorForwardVector().GetSafeNormal2D();

	if (AttackSpec->bIsUnblockable)
	{
		OnBossUnblockableFlash.Broadcast(AttackSpec->SidechainDuckingDb);
	}

	if (UWorld* World = GetWorld())
	{
		if (TelegraphActorClass)
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = this;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			const FVector Right2D(-LockedAttackForward.Y, LockedAttackForward.X, 0.0);
			// Place telegraph strictly on hangar floor plane (Z = floor height)
			const float FloorZ = LockedAttackOrigin.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const FVector SpawnLoc(
				LockedAttackOrigin.X + LockedAttackForward.X * AttackSpec->HitboxSpec.OffsetCm.X + Right2D.X * AttackSpec->HitboxSpec.OffsetCm.Y,
				LockedAttackOrigin.Y + LockedAttackForward.Y * AttackSpec->HitboxSpec.OffsetCm.X + Right2D.Y * AttackSpec->HitboxSpec.OffsetCm.Y,
				FloorZ);
			ActiveTelegraph = World->SpawnActor<AProtoTelegraphActor>(
				TelegraphActorClass,
				SpawnLoc,
				LockedAttackForward.Rotation(),
				SpawnParams);
			if (ActiveTelegraph)
			{
				ActiveTelegraph->InitializeFromSpec(AttackSpec);
			}
		}

		World->GetTimerManager().SetTimer(
			AttackWindupTimerHandle,
			this,
			&AProtoBossCharacter::OnBossWindupFinished,
			FMath::Max(AttackSpec->WindupSec, 0.05f),
			false);
	}
}

void AProtoBossCharacter::OnBossWindupFinished()
{
	if (!HasAuthority() || !ActiveAttackSpec)
	{
		return;
	}
	const UDA_BossAttackSpec* ExecutedSpec = ActiveAttackSpec;
	ActiveAttackSpec = nullptr;

	if (UWorld* World = GetWorld())
	{
		const float PhaseCooldownScale = (CurrentPhase >= 2) ? 0.75f : 1.0f;
		NextAllowedAttackTimeSec = World->GetTimeSeconds()
			+ (ExecutedSpec->RecoverySec + InterAttackCooldownSec) * PhaseCooldownScale;
	}

	if (IsActionBlockedByCC())
	{
		return;
	}

	TArray<AActor*> Ignored{ this };
	TArray<AActor*> HitActors;
	UProtoHitboxLibrary::EvaluateActorsInHitbox(
		this,
		LockedAttackOrigin,
		LockedAttackForward,
		ExecutedSpec->HitboxSpec,
		Ignored,
		HitActors);

	for (AActor* Target : HitActors)
	{
		AProtoPlayerCharacter* PlayerTarget = Cast<AProtoPlayerCharacter>(Target);
		if (!PlayerTarget || PlayerTarget->IsDead())
		{
			continue;
		}
		UAbilitySystemComponent* TargetASC = PlayerTarget->GetAbilitySystemComponent();
		if (!TargetASC)
		{
			continue;
		}

		// Route strictly through GAS UGE_ProtoDamage -> UProtoDamageExecution
		FProtoDamageApplyParams DmgParams;
		DmgParams.PhysicalDamage = ExecutedSpec->BaseDamage;
		DmgParams.DamageCategory = ExecutedSpec->HitboxSpec.DamageCategory;
		DmgParams.bIsMeleeHit = (ExecutedSpec->HitboxSpec.DamageCategory == EProtoDamageCategory::Strike
			|| ExecutedSpec->HitboxSpec.DamageCategory == EProtoDamageCategory::Slam);
		DmgParams.bEvadeableByDodgeRoll = ExecutedSpec->bEvadeableByDodgeRoll;
		DmgParams.PoiseDamage = ExecutedSpec->PoiseDamage;
		DmgParams.InstigatorActor = this;
		DmgParams.SourceDataObject = ExecutedSpec;

		UProtoDamageExecution::ApplyDamageEffect(AbilitySystemComponent, TargetASC, DmgParams);
	}
}

void AProtoBossCharacter::HandleServerDeath()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AttackWindupTimerHandle);
		if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
		{
			if (GS->IsMorgueMissionActive())
			{
				GS->SetMorgueMissionPhase(EProtoMorgueMissionPhase::MissionCleared);
			}
		}
	}
	ActiveAttackSpec = nullptr;
	if (IsValid(ActiveTelegraph))
	{
		ActiveTelegraph->Destroy();
		ActiveTelegraph = nullptr;
	}
	Super::HandleServerDeath();
}

void AProtoBossCharacter::DetachDestructibleShoulderVisuals()
{
	TArray<UStaticMeshComponent*> MeshComps;
	GetComponents<UStaticMeshComponent>(MeshComps);
	for (UStaticMeshComponent* Comp : MeshComps)
	{
		if (Comp && Comp->GetName().Contains(TEXT("Boss_Shoulder")))
		{
			Comp->SetVisibility(false, true);
		}
	}
}

void AProtoBossCharacter::CheckPhaseTransition()
{
	if (!HasAuthority() || CurrentPhase >= 2 || !AttributeSet)
	{
		return;
	}

	const float MaxHP = FMath::Max(AttributeSet->GetMaxHealth(), 1.0f);
	if ((AttributeSet->GetHealth() / MaxHP) <= 0.50f)
	{
		CurrentPhase = 2;
		bDestructiblePartsDetached = true;
		DetachDestructibleShoulderVisuals();
		if (AbilitySystemComponent)
		{
			AbilitySystemComponent->SetReplicatedStateTag(ProtoGameplayTags::State_Boss_Phase2, true);
		}
		OnBossPhaseChanged.Broadcast(CurrentPhase);
	}
}

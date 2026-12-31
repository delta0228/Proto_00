// Copyright Proto_00. All Rights Reserved.

#include "Character/ProtoPlayerCharacter.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Camera/ProtoCameraRigComponent.h"
#include "Character/ProtoPlayerState.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Combat/ProtoProjectile.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "GAS/Abilities/GA_ProtoDodgeRoll.h"
#include "GAS/Abilities/GA_ProtoPrimaryAttack.h"
#include "GAS/Abilities/GA_ProtoSprint.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "GAS/ProtoAttributeSet.h"
#include "Materials/MaterialInterface.h"
#include "Movement/ProtoCharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "ProtoCoreTypes.h"
#include "ProtoGameplayTags.h"
#include "Targeting/ProtoAimTargetingComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AProtoPlayerCharacter::AProtoPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UProtoCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// ADR Lock: 180 cm total height (half-height 90 cm), 38 cm radius
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->InitCapsuleSize(ProtoADR::PlayerCapsuleRadiusCm, ProtoADR::PlayerCapsuleHalfHeightCm);
		Capsule->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		Capsule->SetCollisionResponseToChannel(PROTO_ECC_SmallEnemy, ECR_Block);
	}

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	CameraRigComponent = CreateDefaultSubobject<UProtoCameraRigComponent>(TEXT("CameraRigComponent"));
	CameraRigComponent->InitializeRig(CameraBoom, FollowCamera);

	AimTargetingComponent = CreateDefaultSubobject<UProtoAimTargetingComponent>(TEXT("AimTargetingComponent"));

	PoiseComponent = CreateDefaultSubobject<UProtoPoiseComponent>(TEXT("PoiseComponent"));
	PoiseComponent->EntityTier = EProtoPoiseEntityTier::Player;

	// Real in-engine UE 5.9 VFX meshes (Evade Vernier Streak + Beam Slash Arc)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CyanBeamMat(TEXT("/Game/Materials/OVA/MI_OVA_BeamCyan.MI_OVA_BeamCyan"));

	EvadeThrusterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EvadeThrusterMesh"));
	EvadeThrusterMesh->SetupAttachment(RootComponent);
	EvadeThrusterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EvadeThrusterMesh->SetCastShadow(false);
	EvadeThrusterMesh->SetRelativeLocation(FVector(-95.0f, 0.0f, 12.0f));
	EvadeThrusterMesh->SetRelativeScale3D(FVector(1.8f, 0.22f, 0.14f));
	EvadeThrusterMesh->SetVisibility(false);

	BeamSlashArcMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeamSlashArcMesh"));
	BeamSlashArcMesh->SetupAttachment(RootComponent);
	BeamSlashArcMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeamSlashArcMesh->SetCastShadow(false);
	BeamSlashArcMesh->SetRelativeLocation(FVector(125.0f, 0.0f, 18.0f));
	BeamSlashArcMesh->SetRelativeScale3D(FVector(0.28f, 2.2f, 0.08f));
	BeamSlashArcMesh->SetVisibility(false);

	if (CubeFinder.Succeeded())
	{
		EvadeThrusterMesh->SetStaticMesh(CubeFinder.Object);
		BeamSlashArcMesh->SetStaticMesh(CubeFinder.Object);
	}
	if (CyanBeamMat.Succeeded())
	{
		EvadeThrusterMesh->SetMaterial(0, CyanBeamMat.Object);
		BeamSlashArcMesh->SetMaterial(0, CyanBeamMat.Object);
	}

	DefaultPhase1Abilities.Add(UGA_ProtoDodgeRoll::StaticClass());
	DefaultPhase1Abilities.Add(UGA_ProtoSprint::StaticClass());
	DefaultPhase1Abilities.Add(UGA_ProtoPrimaryAttack::StaticClass());
	SecondaryProjectileClass = AProtoProjectile::StaticClass();
}

void AProtoPlayerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AProtoPlayerCharacter, bIsDead);
}

void AProtoPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 1. Live in-engine Evade Vernier Thruster visibility synced directly to GAS State.Combat.Evading
	if (EvadeThrusterMesh)
	{
		const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
		const bool bEvading = ASC && ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Evading);
		EvadeThrusterMesh->SetVisibility(bEvading);
	}

	// 2. Live in-engine Beam Slash Arc sweep animation
	if (BeamSlashArcMesh && BeamSlashVisualRemainingSec > 0.0f)
	{
		BeamSlashVisualRemainingSec = FMath::Max(0.0f, BeamSlashVisualRemainingSec - DeltaTime);
		if (BeamSlashVisualRemainingSec <= 0.0f)
		{
			BeamSlashArcMesh->SetVisibility(false);
		}
		else
		{
			const float U = 1.0f - (BeamSlashVisualRemainingSec / 0.18f);
			const float SweepYaw = FMath::Lerp(-55.0f, 55.0f, U);
			const FRotator RelRot(0.0f, SweepYaw, 0.0f);
			const FVector RelDir = RelRot.Vector();
			BeamSlashArcMesh->SetRelativeLocation(RelDir * 135.0f + FVector(0.0f, 0.0f, 20.0f));
			BeamSlashArcMesh->SetRelativeRotation(RelRot);
		}
	}

	// 3. Velocity-synced SkeletalMesh animation (Idle <-> Run) for rigged Meshy AI Hero!
	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		if (!bHeroAnimInitialized && SkelMesh->GetSkeletalMeshAsset())
		{
			bHeroAnimInitialized = true;
			SkelMesh->SetVisibility(true, true);
			SkelMesh->SetHiddenInGame(false, true);
			SkelMesh->SetRelativeLocation(FVector(0.0, 0.0, -90.0));
			SkelMesh->SetRelativeRotation(FRotator::ZeroRotator);
			// Blender meters -> UE cm FBX AnimSequence exports root track at 1.0 (not 100.0), so match exact 100x scale!
			SkelMesh->SetRelativeScale3D(FVector(100.0, 100.0, 100.0));
			SkelMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			if (UMaterialInterface* WhiteMat = Cast<UMaterialInterface>(StaticLoadObject(
				UMaterialInterface::StaticClass(),
				nullptr,
				TEXT("/Game/Materials/OVA/MI_OVA_ArmorWhite.MI_OVA_ArmorWhite"))))
			{
				SkelMesh->SetMaterial(0, WhiteMat);
			}

			IdleAnimAsset = Cast<UAnimSequence>(StaticLoadObject(
				UAnimSequence::StaticClass(),
				nullptr,
				TEXT("/Game/Meshes/Characters/Anim_MeshyHero_Idle.Anim_MeshyHero_Idle")));
			RunAnimAsset = Cast<UAnimSequence>(StaticLoadObject(
				UAnimSequence::StaticClass(),
				nullptr,
				TEXT("/Game/Meshes/Characters/Anim_MeshyHero_Run.Anim_MeshyHero_Run")));
			if (IdleAnimAsset)
			{
				SkelMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				SkelMesh->PlayAnimation(IdleAnimAsset, true);
				bIsPlayingRunAnim = false;
			}
		}

		if (IdleAnimAsset && RunAnimAsset)
		{
			const float Speed2D = GetVelocity().Size2D();
			const bool bShouldRun = (Speed2D > 45.0f);
			if (bShouldRun && !bIsPlayingRunAnim)
			{
				SkelMesh->PlayAnimation(RunAnimAsset, true);
				bIsPlayingRunAnim = true;
			}
			else if (!bShouldRun && bIsPlayingRunAnim)
			{
				SkelMesh->PlayAnimation(IdleAnimAsset, true);
				SkelMesh->SetPlayRate(1.0f);
				bIsPlayingRunAnim = false;
			}
			if (bIsPlayingRunAnim)
			{
				SkelMesh->SetPlayRate(FMath::Clamp(Speed2D / 360.0f, 0.72f, 1.65f));
			}
		}
	}

	// 4. Server passive energy/mana regeneration so extended live combat stays fluid
	if (HasAuthority() && !bIsDead)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			if (UProtoAttributeSet* Attrs = const_cast<UProtoAttributeSet*>(ASC->GetSet<UProtoAttributeSet>()))
			{
				if (Attrs->GetMana() < Attrs->GetMaxMana())
				{
					Attrs->SetMana(FMath::Min(Attrs->GetMaxMana(), Attrs->GetMana() + 18.0f * DeltaTime));
				}
			}
		}
	}
}

void AProtoPlayerCharacter::MulticastPlayBeamSlashVFX_Implementation(FVector_NetQuantizeNormal AimDir, float RadiusCm)
{
	if (!BeamSlashArcMesh)
	{
		return;
	}
	const float ScaleY = FMath::Clamp(RadiusCm / 72.0f, 1.4f, 3.2f);
	BeamSlashArcMesh->SetRelativeScale3D(FVector(0.24f, ScaleY, 0.08f));
	BeamSlashVisualRemainingSec = 0.18f;
	BeamSlashArcMesh->SetVisibility(true);
}

bool AProtoPlayerCharacter::FireSecondaryBeamBolt(const FVector& AimDir)
{
	if (!HasAuthority() || bIsDead)
	{
		return false;
	}
	UWorld* World = GetWorld();
	if (!World || !SecondaryProjectileClass)
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	if ((Now - LastSecondaryBoltTimeSec) < 0.32)
	{
		return false;
	}

	// Check & spend Mana (8 EN)
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		if (UProtoAttributeSet* Attrs = const_cast<UProtoAttributeSet*>(ASC->GetSet<UProtoAttributeSet>()))
		{
			if (Attrs->GetMana() < 8.0f)
			{
				return false;
			}
			Attrs->SetMana(FMath::Max(0.0f, Attrs->GetMana() - 8.0f));
		}
	}

	LastSecondaryBoltTimeSec = Now;
	const FVector FlatDir = AimDir.GetSafeNormal2D().IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : AimDir.GetSafeNormal2D();
	SetActorRotation(FRotator(0.0, FlatDir.Rotation().Yaw, 0.0));

	// Launch slightly upward (+6 deg) so 3D ProjectileMovement (GravityScale=0.35) arcs cleanly into targets
	const FRotator LaunchRot = FRotator(4.0, FlatDir.Rotation().Yaw, 0.0);
	const FVector MuzzleLoc = GetActorLocation() + FlatDir * 72.0f + FVector(0.0f, 0.0f, 25.0f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (AProtoProjectile* Bolt = World->SpawnActor<AProtoProjectile>(SecondaryProjectileClass, MuzzleLoc, LaunchRot, SpawnParams))
	{
		Bolt->InitializeProjectile(this, 90.0f, EProtoDamageType::Lightning, 32.0f);
		return true;
	}
	return false;
}

UAbilitySystemComponent* AProtoPlayerCharacter::GetAbilitySystemComponent() const
{
	if (const AProtoPlayerState* PS = GetPlayerState<AProtoPlayerState>())
	{
		return PS->GetAbilitySystemComponent();
	}
	return nullptr;
}

UProtoCharacterMovementComponent* AProtoPlayerCharacter::GetProtoMovementComponent() const
{
	return Cast<UProtoCharacterMovementComponent>(GetCharacterMovement());
}

void AProtoPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitialSpawnLocation = GetActorLocation();
	InitializeAbilityActorInfo();
	GrantDefaultPhase1Abilities();

	if (HasAuthority())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			if (UProtoAttributeSet* Attrs = const_cast<UProtoAttributeSet*>(ASC->GetSet<UProtoAttributeSet>()))
			{
				Attrs->InitMaxHealth(1000.0f);
				Attrs->InitHealth(1000.0f);
				Attrs->InitMaxEnergyShield(200.0f);
				Attrs->InitEnergyShield(200.0f);
				Attrs->InitMaxMana(200.0f);
				Attrs->InitMana(200.0f);
				Attrs->InitArmour(120.0f);
			}
		}
	}
}

void AProtoPlayerCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitializeAbilityActorInfo();
}

void AProtoPlayerCharacter::InitializeAbilityActorInfo()
{
	AProtoPlayerState* PS = GetPlayerState<AProtoPlayerState>();
	if (!PS)
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent())
	{
		ASC->InitAbilityActorInfo(PS, this);
	}

	if (HasAuthority())
	{
		PS->RefreshSpiritFromEquipment();
	}
}

void AProtoPlayerCharacter::GrantDefaultPhase1Abilities()
{
	if (!HasAuthority() || bDefaultAbilitiesGranted)
	{
		return;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : DefaultPhase1Abilities)
	{
		if (AbilityClass)
		{
			ASC->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
		}
	}

	bDefaultAbilitiesGranted = true;
}

void AProtoPlayerCharacter::NotifyServerDamageTaken(EProtoDamageCategory DamageCategory)
{
	if (!HasAuthority())
	{
		return;
	}

	UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!ASC)
	{
		return;
	}

	if (ASC->CanEvadeDamageCategory(DamageCategory))
	{
		return;
	}

	if (ASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Sprinting))
	{
		for (FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive())
			{
				if (UGA_ProtoSprint* SprintAbility = Cast<UGA_ProtoSprint>(Spec.GetPrimaryInstance()))
				{
					SprintAbility->NotifyHitWhileSprinting();
					break;
				}
			}
		}
	}
}

void AProtoPlayerCharacter::AppendDamageLogLocal(const FProtoDamageLogEntry& Entry)
{
	DamageRecapLog.Add(Entry);
	if (DamageRecapLog.Num() > 32)
	{
		DamageRecapLog.RemoveAt(0, DamageRecapLog.Num() - 32);
	}
}

void AProtoPlayerCharacter::RecordDamageLog(const FProtoDamageLogEntry& Entry)
{
	AppendDamageLogLocal(Entry);
	if (HasAuthority() && !IsLocallyControlled())
	{
		ClientRecordDamageLog(Entry);
	}
}

void AProtoPlayerCharacter::ClientRecordDamageLog_Implementation(const FProtoDamageLogEntry& Entry)
{
	FProtoDamageLogEntry ClientEntry = Entry;
	if (const UWorld* World = GetWorld())
	{
		ClientEntry.TimestampSec = World->GetTimeSeconds();
	}
	AppendDamageLogLocal(ClientEntry);
}

void AProtoPlayerCharacter::GetRecentDeathRecap(TArray<FProtoDamageLogEntry>& OutEntries, float WindowSec) const
{
	OutEntries.Reset();
	const double NowSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	for (const FProtoDamageLogEntry& Entry : DamageRecapLog)
	{
		if ((NowSec - Entry.TimestampSec) <= static_cast<double>(WindowSec) || NowSec <= 0.0)
		{
			OutEntries.Add(Entry);
		}
	}
}

void AProtoPlayerCharacter::HandleServerDeath()
{
	if (!HasAuthority() || bIsDead)
	{
		return;
	}

	bIsDead = true;
	if (UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_Dead, true);
		ASC->CancelAllAbilities();
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			RespawnTimerHandle,
			this,
			&AProtoPlayerCharacter::OnRespawnTimerExpired,
			FMath::Max(RespawnDelaySec, 0.5f),
			false);
	}
}

void AProtoPlayerCharacter::OnRespawnTimerExpired()
{
	if (!HasAuthority())
	{
		return;
	}

	bIsDead = false;
	SetActorLocation(InitialSpawnLocation, false, nullptr, ETeleportType::TeleportPhysics);
	if (UProtoAbilitySystemComponent* ASC = Cast<UProtoAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		ASC->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_Dead, false);
		if (UProtoAttributeSet* Attrs = const_cast<UProtoAttributeSet*>(ASC->GetSet<UProtoAttributeSet>()))
		{
			Attrs->SetHealth(Attrs->GetMaxHealth());
			Attrs->SetEnergyShield(Attrs->GetMaxEnergyShield());
			Attrs->SetMana(Attrs->GetMaxMana());
		}
	}
}

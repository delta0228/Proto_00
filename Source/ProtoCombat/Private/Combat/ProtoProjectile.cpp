// Copyright Proto_00. All Rights Reserved.

#include "Combat/ProtoProjectile.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Combat/ProtoDamageExecution.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "ProtoGameplayTags.h"

AProtoProjectile::AProtoProjectile()
{
	bReplicates = true;
	SetReplicateMovement(true);
	InitialLifeSpan = 4.0f;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(18.0f);
	CollisionSphere->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CollisionSphere->SetCollisionResponseToChannel(PROTO_ECC_EnemyTarget, ECR_Block);
	RootComponent = CollisionSphere;

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->InitialSpeed = 1800.0f;
	ProjectileMovement->MaxSpeed = 1800.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	// ADR Lock: 3D ProjectileMovement gravity scale in [0.3, 0.5]
	ProjectileMovement->ProjectileGravityScale = 0.35f;
}

void AProtoProjectile::BeginPlay()
{
	Super::BeginPlay();
	CollisionSphere->OnComponentHit.AddDynamic(this, &AProtoProjectile::OnProjectileHit);
}

void AProtoProjectile::InitializeProjectile(AActor* InInstigator, float InBaseDamage, EProtoDamageType InDamageType, float InPoiseDamage)
{
	SetInstigator(Cast<APawn>(InInstigator));
	SetOwner(InInstigator);
	if (InInstigator)
	{
		CollisionSphere->IgnoreActorWhenMoving(InInstigator, true);
	}
	BaseDamage = InBaseDamage;
	DamageType = InDamageType;
	PoiseDamage = InPoiseDamage;
}

void AProtoProjectile::OnProjectileHit(
	UPrimitiveComponent* HitComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (!HasAuthority())
	{
		return;
	}

	if (IsValid(OtherActor) && OtherActor != GetOwner() && OtherActor != GetInstigator())
	{
		if (const IAbilitySystemInterface* TargetASI = Cast<IAbilitySystemInterface>(OtherActor))
		{
			if (UAbilitySystemComponent* TargetASC = TargetASI->GetAbilitySystemComponent())
			{
				UAbilitySystemComponent* SourceASC = nullptr;
				if (const IAbilitySystemInterface* SrcASI = Cast<IAbilitySystemInterface>(GetInstigator()))
				{
					SourceASC = SrcASI->GetAbilitySystemComponent();
				}

				// Route strictly through GAS UGE_ProtoDamage -> UProtoDamageExecution
				FProtoDamageApplyParams DmgParams;
				DmgParams.DamageCategory = EProtoDamageCategory::Projectile;
				DmgParams.bIsMeleeHit = false;
				DmgParams.bEvadeableByDodgeRoll = true;
				DmgParams.PoiseDamage = PoiseDamage;
				DmgParams.InstigatorActor = GetInstigator() ? static_cast<AActor*>(GetInstigator()) : GetOwner();
				switch (DamageType)
				{
				case EProtoDamageType::Lightning: DmgParams.LightningDamage = BaseDamage; break;
				case EProtoDamageType::Cold:      DmgParams.ColdDamage = BaseDamage; break;
				case EProtoDamageType::Fire:      DmgParams.FireDamage = BaseDamage; break;
				case EProtoDamageType::Chaos:     DmgParams.ChaosDamage = BaseDamage; break;
				default:                          DmgParams.PhysicalDamage = BaseDamage; break;
				}

				UProtoDamageExecution::ApplyDamageEffect(SourceASC, TargetASC, DmgParams);
			}
		}
	}

	Destroy();
}

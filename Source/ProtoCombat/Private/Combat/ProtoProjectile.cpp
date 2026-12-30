// Copyright Proto_00. All Rights Reserved.

#include "Combat/ProtoProjectile.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Combat/ProtoDamageExecution.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GAS/ProtoAttributeSet.h"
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
				if (UProtoAttributeSet* TargetAttrs = const_cast<UProtoAttributeSet*>(TargetASC->GetSet<UProtoAttributeSet>()))
				{
					FProtoDamageEvalInput EvalIn;
					EvalIn.DamageCategory = EProtoDamageCategory::Projectile;
					EvalIn.bIsMeleeHit = false;
					EvalIn.bTargetEvading = TargetASC->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Evading);
					EvalIn.BasePoiseDamage = PoiseDamage;
					EvalIn.TargetArmour = TargetAttrs->GetArmour();
					EvalIn.TargetLightResist = TargetAttrs->GetLightningResist();
					EvalIn.TargetColdResist = TargetAttrs->GetColdResist();
					EvalIn.TargetFireResist = TargetAttrs->GetFireResist();
					EvalIn.TargetChaosResist = TargetAttrs->GetChaosResist();
					EvalIn.TargetCurrentES = TargetAttrs->GetEnergyShield();
					EvalIn.TargetCurrentHP = TargetAttrs->GetHealth();
					EvalIn.CritRoll = FMath::FRand();

					switch (DamageType)
					{
					case EProtoDamageType::Lightning: EvalIn.FlatLightning = BaseDamage; break;
					case EProtoDamageType::Cold:      EvalIn.FlatCold = BaseDamage; break;
					case EProtoDamageType::Fire:      EvalIn.FlatFire = BaseDamage; break;
					case EProtoDamageType::Chaos:     EvalIn.FlatChaos = BaseDamage; break;
					default:                          EvalIn.WeaponBaseDamage = BaseDamage; break;
					}

					const FProtoDamageEvalResult EvalOut = UProtoDamageExecution::EvaluateEightStageDamage(EvalIn);
					if (!EvalOut.bWasEvaded)
					{
						TargetAttrs->SetEnergyShield(FMath::Max(0.0f, TargetAttrs->GetEnergyShield() - EvalOut.DamageToES));
						TargetAttrs->SetHealth(FMath::Max(0.0f, TargetAttrs->GetHealth() - EvalOut.DamageToHP));
						if (UProtoPoiseComponent* PoiseComp = OtherActor->FindComponentByClass<UProtoPoiseComponent>())
						{
							PoiseComp->AddHeavyStunBuildup(EvalOut.ComputedPoiseBuildup);
						}
					}
				}
			}
		}
	}

	Destroy();
}

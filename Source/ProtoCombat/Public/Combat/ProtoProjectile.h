// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProtoCoreTypes.h"
#include "ProtoProjectile.generated.h"

class USphereComponent;
class UProjectileMovementComponent;

/**
 * Phase 2/3 Server-Authoritative 3D Network Projectile (EXECUTION_PLAN.md 2.2 & 3.1).
 * Uses 3D ProjectileMovement (GravityScale 0.3..0.5) so projectiles respect pillars & cliffs
 * while characters navigate 2D NavMesh.
 */
UCLASS()
class PROTOCOMBAT_API AProtoProjectile : public AActor
{
	GENERATED_BODY()

public:
	AProtoProjectile();

	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Combat|Projectile")
	void InitializeProjectile(AActor* InInstigator, float InBaseDamage, EProtoDamageType InDamageType, float InPoiseDamage);

protected:
	UFUNCTION()
	void OnProjectileHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Projectile")
	TObjectPtr<USphereComponent> CollisionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Projectile")
	float BaseDamage = 28.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Projectile")
	float PoiseDamage = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Proto|Projectile")
	EProtoDamageType DamageType = EProtoDamageType::Lightning;
};

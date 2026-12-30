// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ProtoGameStateBase.generated.h"

/**
 * Replicated Listen Server session state holding shared telemetry counters.
 */
UCLASS()
class PROTOCORE_API AProtoGameStateBase : public AGameStateBase
{
	GENERATED_BODY()

public:
	AProtoGameStateBase();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Session")
	int32 GetActiveEnemyCount() const { return ActiveEnemyCount; }

	void RegisterEnemy(AActor* EnemyActor);
	void UnregisterEnemy(AActor* EnemyActor);

protected:
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Session")
	int32 ActiveEnemyCount = 0;

private:
	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<AActor>> TrackedEnemies;
};

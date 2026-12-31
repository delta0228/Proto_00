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

	/** Authoritative Boss Encounter Cutscene state replicated to all clients (AI freeze, invulnerability, HUD letterbox). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	void SetBossIntroCutsceneActive(bool bActive, const FString& InTitle = TEXT(""), const FString& InSubtitle = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	bool IsBossIntroCutsceneActive() const { return bBossIntroCutsceneActive; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	float GetBossIntroCutsceneElapsedSec() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	const FString& GetActiveCutsceneTitle() const { return ActiveCutsceneTitle; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Cinematics")
	const FString& GetActiveCutsceneSubtitle() const { return ActiveCutsceneSubtitle; }

protected:
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Session")
	int32 ActiveEnemyCount = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Cinematics")
	bool bBossIntroCutsceneActive = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Cinematics")
	float BossIntroCutsceneStartServerTime = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Cinematics")
	FString ActiveCutsceneTitle;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Cinematics")
	FString ActiveCutsceneSubtitle;

private:
	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<AActor>> TrackedEnemies;
};

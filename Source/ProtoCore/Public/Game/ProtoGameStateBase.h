// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ProtoGameStateBase.generated.h"

/**
 * Story Mission Phase for the integrated Morgue Route ("모르그 항로의 살인사건") Clamp-07 3D scenario.
 * Non-Morgue maps (L_Phase1_Greybox, L_Phase3_HangarSector) stay in None for full backward compatibility.
 */
UENUM(BlueprintType)
enum class EProtoMorgueMissionPhase : uint8
{
	None = 0,
	InvestigateClamp07,
	DeductionConfrontation,
	BossConfrontation,
	MissionCleared
};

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

	// ---- Morgue Route Integrated 3D Investigation & Deduction State ----
	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	void InitializeMorgueMission(int32 InTotalRequiredClues = 5);

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	void SetMorgueMissionPhase(EProtoMorgueMissionPhase NewPhase);

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	EProtoMorgueMissionPhase GetMorgueMissionPhase() const { return MorgueMissionPhase; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	bool IsMorgueMissionActive() const { return MorgueMissionPhase != EProtoMorgueMissionPhase::None; }

	/** True while player is exploring Clamp-07 clues or solving the deduction panel (holds Boss/AI in standby). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	bool IsMorgueInvestigationHoldActive() const
	{
		return MorgueMissionPhase == EProtoMorgueMissionPhase::InvestigateClamp07
			|| MorgueMissionPhase == EProtoMorgueMissionPhase::DeductionConfrontation;
	}

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	void RecordClueCollected(
		int32 ClueIndex,
		const FString& Code,
		const FString& Title,
		const FString& Summary,
		const FString& VaubanNote);

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	bool IsClueCollected(int32 ClueIndex) const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	int32 GetCollectedClueCount() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	int32 GetTotalRequiredClues() const { return TotalRequiredClues; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	void SetDeductionProgress(int32 NewStep, const FString& Feedback, bool bIsError);

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	int32 GetDeductionStep() const { return DeductionStep; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	const FString& GetLastDeductionFeedback() const { return LastDeductionFeedback; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	bool WasLastDeductionError() const { return bLastDeductionWasError; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	const FString& GetLastInspectedClueCode() const { return LastInspectedClueCode; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	const FString& GetLastInspectedClueTitle() const { return LastInspectedClueTitle; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	const FString& GetLastInspectedClueSummary() const { return LastInspectedClueSummary; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	const FString& GetLastInspectedVaubanNote() const { return LastInspectedVaubanNote; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Morgue")
	float GetSecondsSinceLastClueInspect() const;

	// ---- RPG Interactive Story State (Replicated Acts, Flags, Chapter Banners, Radio Comms) ----
	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	void AddStoryFlag(FName FlagName);

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	bool HasStoryFlag(FName FlagName) const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	int32 GetInterviewedWitnessCount() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	int32 GetStoryActIndex() const { return StoryActIndex; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	FString GetStoryDispositionLabel() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	void TriggerStoryChapterBanner(const FString& Title, const FString& Subtitle);

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	const FString& GetActiveChapterBannerTitle() const { return ActiveChapterBannerTitle; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	const FString& GetActiveChapterBannerSubtitle() const { return ActiveChapterBannerSubtitle; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	float GetSecondsSinceChapterBanner() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	void TriggerRadioComms(const FString& Speaker, const FString& Line);

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	const FString& GetActiveCommsSpeaker() const { return ActiveCommsSpeaker; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	const FString& GetActiveCommsLine() const { return ActiveCommsLine; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	float GetSecondsSinceRadioComms() const;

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

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	EProtoMorgueMissionPhase MorgueMissionPhase = EProtoMorgueMissionPhase::None;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	int32 CollectedClueMask = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	int32 TotalRequiredClues = 5;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	int32 DeductionStep = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	FString LastDeductionFeedback;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	bool bLastDeductionWasError = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	FString LastInspectedClueCode;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	FString LastInspectedClueTitle;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	FString LastInspectedClueSummary;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	FString LastInspectedVaubanNote;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Morgue")
	float LastClueInspectServerTime = -999.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Story")
	TArray<FName> StoryFlags;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Story")
	int32 StoryActIndex = 1;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Story")
	FString ActiveChapterBannerTitle;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Story")
	FString ActiveChapterBannerSubtitle;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Story")
	float ChapterBannerServerTime = -999.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Story")
	FString ActiveCommsSpeaker;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Story")
	FString ActiveCommsLine;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Proto|Story")
	float CommsServerTime = -999.0f;

private:
	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<AActor>> TrackedEnemies;
};

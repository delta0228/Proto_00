// Copyright Proto_00. All Rights Reserved.

#include "Game/ProtoGameStateBase.h"
#include "Net/UnrealNetwork.h"

AProtoGameStateBase::AProtoGameStateBase()
{
	bReplicates = true;
}

void AProtoGameStateBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AProtoGameStateBase, ActiveEnemyCount);
	DOREPLIFETIME(AProtoGameStateBase, bBossIntroCutsceneActive);
	DOREPLIFETIME(AProtoGameStateBase, BossIntroCutsceneStartServerTime);
	DOREPLIFETIME(AProtoGameStateBase, ActiveCutsceneTitle);
	DOREPLIFETIME(AProtoGameStateBase, ActiveCutsceneSubtitle);
	DOREPLIFETIME(AProtoGameStateBase, MorgueMissionPhase);
	DOREPLIFETIME(AProtoGameStateBase, CollectedClueMask);
	DOREPLIFETIME(AProtoGameStateBase, TotalRequiredClues);
	DOREPLIFETIME(AProtoGameStateBase, DeductionStep);
	DOREPLIFETIME(AProtoGameStateBase, LastDeductionFeedback);
	DOREPLIFETIME(AProtoGameStateBase, bLastDeductionWasError);
	DOREPLIFETIME(AProtoGameStateBase, LastInspectedClueCode);
	DOREPLIFETIME(AProtoGameStateBase, LastInspectedClueTitle);
	DOREPLIFETIME(AProtoGameStateBase, LastInspectedClueSummary);
	DOREPLIFETIME(AProtoGameStateBase, LastInspectedVaubanNote);
	DOREPLIFETIME(AProtoGameStateBase, LastClueInspectServerTime);
}

void AProtoGameStateBase::InitializeMorgueMission(int32 InTotalRequiredClues)
{
	if (!HasAuthority())
	{
		return;
	}
	TotalRequiredClues = FMath::Max(1, InTotalRequiredClues);
	if (MorgueMissionPhase == EProtoMorgueMissionPhase::None)
	{
		MorgueMissionPhase = EProtoMorgueMissionPhase::InvestigateClamp07;
	}
}

void AProtoGameStateBase::SetMorgueMissionPhase(EProtoMorgueMissionPhase NewPhase)
{
	if (!HasAuthority())
	{
		return;
	}
	MorgueMissionPhase = NewPhase;
}

void AProtoGameStateBase::RecordClueCollected(
	int32 ClueIndex,
	const FString& Code,
	const FString& Title,
	const FString& Summary,
	const FString& VaubanNote)
{
	if (!HasAuthority() || ClueIndex < 0 || ClueIndex >= 30)
	{
		return;
	}

	CollectedClueMask |= (1 << ClueIndex);
	LastInspectedClueCode = Code;
	LastInspectedClueTitle = Title;
	LastInspectedClueSummary = Summary;
	LastInspectedVaubanNote = VaubanNote;

	const double ServerNow = GetServerWorldTimeSeconds();
	LastClueInspectServerTime = static_cast<float>(ServerNow > 0.0 ? ServerNow : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0));

	if (MorgueMissionPhase == EProtoMorgueMissionPhase::InvestigateClamp07 && GetCollectedClueCount() >= TotalRequiredClues)
	{
		MorgueMissionPhase = EProtoMorgueMissionPhase::DeductionConfrontation;
	}
}

bool AProtoGameStateBase::IsClueCollected(int32 ClueIndex) const
{
	if (ClueIndex < 0 || ClueIndex >= 30)
	{
		return false;
	}
	return (CollectedClueMask & (1 << ClueIndex)) != 0;
}

int32 AProtoGameStateBase::GetCollectedClueCount() const
{
	int32 Count = 0;
	int32 Mask = CollectedClueMask;
	while (Mask != 0)
	{
		Count += (Mask & 1);
		Mask >>= 1;
	}
	return Count;
}

void AProtoGameStateBase::SetDeductionProgress(int32 NewStep, const FString& Feedback, bool bIsError)
{
	if (!HasAuthority())
	{
		return;
	}
	DeductionStep = FMath::Max(0, NewStep);
	LastDeductionFeedback = Feedback;
	bLastDeductionWasError = bIsError;
}

float AProtoGameStateBase::GetSecondsSinceLastClueInspect() const
{
	if (LastClueInspectServerTime < -100.0f)
	{
		return 9999.0f;
	}
	const double ServerNow = GetServerWorldTimeSeconds();
	const double Now = ServerNow > 0.0 ? ServerNow : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
	return FMath::Max(0.0f, static_cast<float>(Now) - LastClueInspectServerTime);
}

void AProtoGameStateBase::SetBossIntroCutsceneActive(bool bActive, const FString& InTitle, const FString& InSubtitle)
{
	if (!HasAuthority())
	{
		return;
	}

	bBossIntroCutsceneActive = bActive;
	if (bActive)
	{
		const double ServerNow = GetServerWorldTimeSeconds();
		BossIntroCutsceneStartServerTime = static_cast<float>(ServerNow > 0.0 ? ServerNow : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0));
		ActiveCutsceneTitle = InTitle;
		ActiveCutsceneSubtitle = InSubtitle;
	}
	else
	{
		ActiveCutsceneTitle.Reset();
		ActiveCutsceneSubtitle.Reset();
	}
}

float AProtoGameStateBase::GetBossIntroCutsceneElapsedSec() const
{
	if (!bBossIntroCutsceneActive)
	{
		return 0.0f;
	}
	const double ServerNow = GetServerWorldTimeSeconds();
	const double Now = ServerNow > 0.0 ? ServerNow : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
	return FMath::Max(0.0f, static_cast<float>(Now) - BossIntroCutsceneStartServerTime);
}

void AProtoGameStateBase::RegisterEnemy(AActor* EnemyActor)
{
	if (!HasAuthority() || !IsValid(EnemyActor))
	{
		return;
	}

	TrackedEnemies.Add(EnemyActor);
	ActiveEnemyCount = TrackedEnemies.Num();
}

void AProtoGameStateBase::UnregisterEnemy(AActor* EnemyActor)
{
	if (!HasAuthority())
	{
		return;
	}

	TrackedEnemies.Remove(EnemyActor);
	ActiveEnemyCount = TrackedEnemies.Num();
}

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
	DOREPLIFETIME(AProtoGameStateBase, StoryFlags);
	DOREPLIFETIME(AProtoGameStateBase, StoryActIndex);
	DOREPLIFETIME(AProtoGameStateBase, ActiveChapterBannerTitle);
	DOREPLIFETIME(AProtoGameStateBase, ActiveChapterBannerSubtitle);
	DOREPLIFETIME(AProtoGameStateBase, ChapterBannerServerTime);
	DOREPLIFETIME(AProtoGameStateBase, ActiveCommsSpeaker);
	DOREPLIFETIME(AProtoGameStateBase, ActiveCommsLine);
	DOREPLIFETIME(AProtoGameStateBase, CommsServerTime);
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
		StoryActIndex = 1;
		TriggerStoryChapterBanner(
			TEXT("ACT I // THE SILENT CLAMP"),
			TEXT("BELFORT DOCK CLAMP-07  —  INVESTIGATE THE NIGHT SWALLOW & 4-SPECIES WITNESSES"));
		TriggerRadioComms(
			TEXT("EMILE VAUBAN [PARTNER]"),
			TEXT("02:17 on Clamp-07. Four species heard four different voices inside a locked shuttle. Talk to the witnesses [E] and sweep the deck."));
	}
}

void AProtoGameStateBase::SetMorgueMissionPhase(EProtoMorgueMissionPhase NewPhase)
{
	if (!HasAuthority())
	{
		return;
	}
	const EProtoMorgueMissionPhase PrevPhase = MorgueMissionPhase;
	MorgueMissionPhase = NewPhase;

	if (PrevPhase != NewPhase)
	{
		if (NewPhase == EProtoMorgueMissionPhase::DeductionConfrontation)
		{
			StoryActIndex = 3;
			TriggerStoryChapterBanner(
				TEXT("ACT III // MINUS 84 KILOGRAMS"),
				TEXT("ALL 5 CLUES SECURED  —  CONFRONT KYLE REN [E] OR OPEN CASE NOTEBOOK [TAB]"));
		}
		else if (NewPhase == EProtoMorgueMissionPhase::BossConfrontation)
		{
			StoryActIndex = 4;
			TriggerStoryChapterBanner(
				TEXT("ACT IV // IRON CONFESSION"),
				TEXT("KYLE REN LAUNCHED THE HEAVY EXOSKELETON — NEUTRALIZE THE MECHA WARDEN"));
		}
		else if (NewPhase == EProtoMorgueMissionPhase::MissionCleared)
		{
			StoryActIndex = 4;
			TriggerStoryChapterBanner(
				TEXT("EPILOGUE // LET SILENCE PASS"),
				TEXT("CASE #MORGUE-001 CLOSED — SPEAK WITH EMILE VAUBAN [E] FOR FINAL REPORT"));
			TriggerRadioComms(
				TEXT("EMILE VAUBAN [PARTNER]"),
				TEXT("The exoskeleton is down. Tar-Sem is cleared, and Celeste's lullaby log is intact. Return to me [E] to close the Belfort dossier."));
		}
	}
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
		SetMorgueMissionPhase(EProtoMorgueMissionPhase::DeductionConfrontation);
	}
	else if (StoryActIndex < 2 && GetCollectedClueCount() >= 2)
	{
		StoryActIndex = 2;
		TriggerStoryChapterBanner(
			TEXT("ACT II // FOUR TONGUES OF 02:17"),
			TEXT("PHYSICAL EVIDENCE IS MOUNTING  —  CROSS-EXAMINE WITNESSES WITH YOUR CLUES"));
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

void AProtoGameStateBase::AddStoryFlag(FName FlagName)
{
	if (!HasAuthority() || FlagName.IsNone())
	{
		return;
	}
	if (!StoryFlags.Contains(FlagName))
	{
		StoryFlags.Add(FlagName);
		if (StoryActIndex < 2 && GetInterviewedWitnessCount() >= 2)
		{
			StoryActIndex = 2;
			TriggerStoryChapterBanner(
				TEXT("ACT II // FOUR TONGUES OF 02:17"),
				TEXT("WITNESS ACCOUNTS CONTRADICT ON THE SURFACE  —  FIND THE PHYSICAL LINK"));
		}
	}
}

bool AProtoGameStateBase::HasStoryFlag(FName FlagName) const
{
	return !FlagName.IsNone() && StoryFlags.Contains(FlagName);
}

int32 AProtoGameStateBase::GetInterviewedWitnessCount() const
{
	static const FName WitnessFlags[4] = {
		FName(TEXT("Flag.Interviewed.Marcel")),
		FName(TEXT("Flag.Interviewed.TarSem")),
		FName(TEXT("Flag.Interviewed.Nul")),
		FName(TEXT("Flag.Interviewed.Seraph9"))
	};
	int32 Count = 0;
	for (const FName& F : WitnessFlags)
	{
		if (StoryFlags.Contains(F))
		{
			++Count;
		}
	}
	return Count;
}

FString AProtoGameStateBase::GetStoryDispositionLabel() const
{
	const bool bLogic = StoryFlags.Contains(FName(TEXT("Flag.Stance.Logic")));
	const bool bEmpathy = StoryFlags.Contains(FName(TEXT("Flag.Stance.Empathy")));
	if (bLogic && bEmpathy)
	{
		return TEXT("BALANCED INVESTIGATOR");
	}
	if (bLogic)
	{
		return TEXT("FORENSIC LOGICIAN");
	}
	if (bEmpathy)
	{
		return TEXT("EMPATHIC OBSERVER");
	}
	return TEXT("UNALIGNED");
}

void AProtoGameStateBase::TriggerStoryChapterBanner(const FString& Title, const FString& Subtitle)
{
	if (!HasAuthority())
	{
		return;
	}
	ActiveChapterBannerTitle = Title;
	ActiveChapterBannerSubtitle = Subtitle;
	const double ServerNow = GetServerWorldTimeSeconds();
	ChapterBannerServerTime = static_cast<float>(ServerNow > 0.0 ? ServerNow : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0));
}

float AProtoGameStateBase::GetSecondsSinceChapterBanner() const
{
	if (ChapterBannerServerTime < -100.0f)
	{
		return 9999.0f;
	}
	const double ServerNow = GetServerWorldTimeSeconds();
	const double Now = ServerNow > 0.0 ? ServerNow : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
	return FMath::Max(0.0f, static_cast<float>(Now) - ChapterBannerServerTime);
}

void AProtoGameStateBase::TriggerRadioComms(const FString& Speaker, const FString& Line)
{
	if (!HasAuthority())
	{
		return;
	}
	ActiveCommsSpeaker = Speaker;
	ActiveCommsLine = Line;
	const double ServerNow = GetServerWorldTimeSeconds();
	CommsServerTime = static_cast<float>(ServerNow > 0.0 ? ServerNow : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0));
}

float AProtoGameStateBase::GetSecondsSinceRadioComms() const
{
	if (CommsServerTime < -100.0f)
	{
		return 9999.0f;
	}
	const double ServerNow = GetServerWorldTimeSeconds();
	const double Now = ServerNow > 0.0 ? ServerNow : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
	return FMath::Max(0.0f, static_cast<float>(Now) - CommsServerTime);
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

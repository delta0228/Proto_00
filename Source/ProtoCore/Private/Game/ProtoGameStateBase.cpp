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
			TEXT("ACT I // 침묵의 클램프-07"),
			TEXT("벨포르 도크 클램프-07  —  나이트 스왈로우 밀실 사건 현장 조사"));
		TriggerRadioComms(
			TEXT("에밀 보방 [수사 파트너]"),
			TEXT("새벽 02:17, 클램프-07. 잠긴 셔틀 안에서 네 종족이 서로 다른 목소리를 들었다고 해. 목격자와 대화하고[E] 현장 단서를 확보하자."));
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
				TEXT("ACT III // 마이너스 84 킬로그램"),
				TEXT("물증 5종 확보 완료  —  카일 렌 대질 심문 [E] 또는 사건 수첩 [TAB]"));
		}
		else if (NewPhase == EProtoMorgueMissionPhase::BossConfrontation)
		{
			StoryActIndex = 4;
			TriggerStoryChapterBanner(
				TEXT("ACT IV // 강철의 자백"),
				TEXT("카일 렌이 중장갑 외골격에 탑승했다 — 메카 워든을 제압하라"));
		}
		else if (NewPhase == EProtoMorgueMissionPhase::MissionCleared)
		{
			StoryActIndex = 4;
			TriggerStoryChapterBanner(
				TEXT("EPILOGUE // 침묵이 지나가게 두라"),
				TEXT("사건 #MORGUE-001 종결 — 에밀 보방 [E]에게 최종 보고서를 봉인하라"));
			TriggerRadioComms(
				TEXT("에밀 보방 [수사 파트너]"),
				TEXT("외골격을 제압했어. 타르-셈의 누명도 벗겨졌고 셀레스트의 경고 기록도 무사해. 내게 돌아와[E] 사건 파일을 마감하자."));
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
			TEXT("ACT II // 02시 17분의 네 언어"),
			TEXT("현장 물증이 모이기 시작했다  —  목격자에게 단서를 제시해 반박하라"));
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
				TEXT("ACT II // 02시 17분의 네 언어"),
				TEXT("목격자 증언이 엇갈리고 있다  —  물리적 연결고리를 찾아라"));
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
		return TEXT("균형 수사관 [LOGIC+EMPATHY]");
	}
	if (bLogic)
	{
		return TEXT("논리 감식형 [FORENSIC LOGIC]");
	}
	if (bEmpathy)
	{
		return TEXT("공감 수사형 [EMPATHIC OBSERVER]");
	}
	return TEXT("수사 성향 미정");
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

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

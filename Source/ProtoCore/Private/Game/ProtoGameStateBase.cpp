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

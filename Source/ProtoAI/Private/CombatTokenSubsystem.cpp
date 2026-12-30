// Copyright Proto_00. All Rights Reserved.

#include "CombatTokenSubsystem.h"
#include "Engine/World.h"

bool UCombatTokenSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer))
	{
		return false;
	}

	const UWorld* World = Cast<UWorld>(Outer);
	// ADR Lock: Server Only
	return World && World->GetNetMode() != NM_Client;
}

void UCombatTokenSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (const UWorld* World = GetWorld())
	{
		ReclaimExpiredTokens(World->GetTimeSeconds());
	}
}

TStatId UCombatTokenSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCombatTokenSubsystem, STATGROUP_Tickables);
}

bool UCombatTokenSubsystem::RequestAttackToken(AActor* Requester, EProtoCombatTokenType TokenType, bool bIsElite, bool bIsBoss)
{
	if (!IsValid(Requester))
	{
		return false;
	}

	if (bIsBoss)
	{
		return true;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const double NowSec = World->GetTimeSeconds();
	ReclaimExpiredTokens(NowSec);

	for (FProtoTokenLease& Lease : ActiveLeases)
	{
		if (Lease.Holder == Requester)
		{
			Lease.ExpireTimeSec = NowSec + TokenAutoReturnSec;
			return true;
		}
	}

	const int32 Cost = bIsElite ? 2 : 1;
	const int32 Capacity = (TokenType == EProtoCombatTokenType::Melee) ? MaxMeleeSlots : MaxRangedSlots;
	if (GetUsedSlots(TokenType) + Cost > Capacity)
	{
		return false;
	}

	FProtoTokenLease NewLease;
	NewLease.Holder = Requester;
	NewLease.TokenType = TokenType;
	NewLease.SlotCost = Cost;
	NewLease.ExpireTimeSec = NowSec + TokenAutoReturnSec;
	ActiveLeases.Add(NewLease);
	return true;
}

void UCombatTokenSubsystem::ReleaseAttackToken(AActor* Holder)
{
	ActiveLeases.RemoveAll([Holder](const FProtoTokenLease& Lease)
	{
		return !Lease.Holder.IsValid() || Lease.Holder == Holder;
	});
}

int32 UCombatTokenSubsystem::GetUsedSlots(EProtoCombatTokenType TokenType) const
{
	int32 Total = 0;
	for (const FProtoTokenLease& Lease : ActiveLeases)
	{
		if (Lease.Holder.IsValid() && Lease.TokenType == TokenType)
		{
			Total += Lease.SlotCost;
		}
	}
	return Total;
}

void UCombatTokenSubsystem::ReclaimExpiredTokens(double NowSec)
{
	ActiveLeases.RemoveAll([NowSec](const FProtoTokenLease& Lease)
	{
		return !Lease.Holder.IsValid() || Lease.ExpireTimeSec <= NowSec;
	});
}

// Copyright Proto_00. All Rights Reserved.

#include "Telemetry/ProtoTelemetrySubsystem.h"
#include "Engine/World.h"
#include "Game/ProtoGameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformTime.h"
#include "NiagaraComponent.h"
#include "RHI.h"
#include "UObject/UObjectIterator.h"

void UProtoTelemetrySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bCollectionEnabled)
	{
		return;
	}

	const float RawCpuMs = DeltaTime * 1000.0f;
	const float RawGpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());

	SmoothedCpuMs = (SmoothedCpuMs <= 0.0f) ? RawCpuMs : FMath::Lerp(SmoothedCpuMs, RawCpuMs, 0.15f);
	SmoothedGpuMs = (SmoothedGpuMs <= 0.0f) ? RawGpuMs : FMath::Lerp(SmoothedGpuMs, RawGpuMs, 0.15f);

	LatestSnapshot.CpuMs = SmoothedCpuMs;
	LatestSnapshot.GpuMs = SmoothedGpuMs;

	// Throttle heavier world queries to 4 Hz while keeping CPU/GPU smooth every frame
	AccumulatedTime += DeltaTime;
	if (AccumulatedTime < 0.25f)
	{
		return;
	}
	AccumulatedTime = 0.0f;

	FTextureMemoryStats MemStats;
	RHIGetTextureMemoryStats(MemStats);
	const uint64 TotalAllocatedTextureBytes = MemStats.StreamingMemorySize + MemStats.NonStreamingMemorySize;
	LatestSnapshot.VramMb = static_cast<float>(TotalAllocatedTextureBytes) / (1024.0f * 1024.0f);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (const AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
	{
		LatestSnapshot.ActiveEnemies = GS->GetActiveEnemyCount();
	}

	int32 ActiveParticleSystems = 0;
	for (TObjectIterator<UNiagaraComponent> It; It; ++It)
	{
		const UNiagaraComponent* Comp = *It;
		if (IsValid(Comp) && Comp->GetWorld() == World && Comp->IsActive())
		{
			++ActiveParticleSystems;
		}
	}
	LatestSnapshot.ActiveParticles = ActiveParticleSystems;

	if (const APlayerController* LocalPC = World->GetFirstPlayerController())
	{
		if (const APlayerState* PS = LocalPC->GetPlayerState<APlayerState>())
		{
			LatestSnapshot.PingMs = PS->GetPingInMilliseconds();
		}
	}
}

TStatId UProtoTelemetrySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UProtoTelemetrySubsystem, STATGROUP_Tickables);
}

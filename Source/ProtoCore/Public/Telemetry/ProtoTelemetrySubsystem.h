// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ProtoCoreTypes.h"
#include "ProtoTelemetrySubsystem.generated.h"

class UNiagaraComponent;

/**
 * P1-09 F1 Telemetry collector (CPU ms, GPU ms, VRAM MB, Active Enemies, Active Particles, Ping ms).
 * Uses O(1) explicit component registration / event counter instead of global TObjectIterator world scans.
 */
UCLASS()
class PROTOCORE_API UProtoTelemetrySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableInEditor() const override { return false; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Telemetry")
	FProtoTelemetrySnapshot GetLatestSnapshot() const { return LatestSnapshot; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Telemetry")
	void SetCollectionEnabled(bool bEnabled) { bCollectionEnabled = bEnabled; }

	UFUNCTION(BlueprintCallable, Category = "Proto|Telemetry")
	bool IsCollectionEnabled() const { return bCollectionEnabled; }

	/** O(1) particle registration replacing expensive global TObjectIterator scans. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Telemetry")
	void RegisterParticleComponent(const UNiagaraComponent* Component);

	UFUNCTION(BlueprintCallable, Category = "Proto|Telemetry")
	void UnregisterParticleComponent(const UNiagaraComponent* Component);

	/** Lightweight counter for pooled/transient VFX bursts without a persistent UNiagaraComponent reference. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Telemetry")
	void AddManualActiveParticleCount(int32 Delta);

private:
	FProtoTelemetrySnapshot LatestSnapshot;
	TSet<TWeakObjectPtr<const UNiagaraComponent>> RegisteredParticles;
	int32 ManualActiveParticleCount = 0;

	bool bCollectionEnabled = false;
	float AccumulatedTime = 0.0f;
	float SmoothedCpuMs = 0.0f;
	float SmoothedGpuMs = 0.0f;
};

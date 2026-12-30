// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ProtoCoreTypes.h"
#include "ProtoTelemetrySubsystem.generated.h"

/**
 * P1-09 F1 Telemetry collector (CPU ms, GPU ms, VRAM MB, Active Enemies, Active Particles, Ping ms).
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

private:
	FProtoTelemetrySnapshot LatestSnapshot;
	bool bCollectionEnabled = false;
	float AccumulatedTime = 0.0f;
	float SmoothedCpuMs = 0.0f;
	float SmoothedGpuMs = 0.0f;
};

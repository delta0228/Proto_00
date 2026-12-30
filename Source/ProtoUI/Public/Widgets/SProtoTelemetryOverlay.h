// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ProtoCoreTypes.h"
#include "Widgets/SCompoundWidget.h"

class UProtoTelemetrySubsystem;

/**
 * P1-09 Pure Slate F1 Telemetry Overlay (zero world-space UI overhead).
 * Displays: CPU ms, GPU ms, VRAM MB, Active Enemies, Active Particles, Ping ms.
 */
class PROTOUI_API SProtoTelemetryOverlay : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SProtoTelemetryOverlay) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UProtoTelemetrySubsystem>, TelemetrySubsystem)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FText GetTelemetryText() const;

	TWeakObjectPtr<UProtoTelemetrySubsystem> TelemetrySubsystem;
};

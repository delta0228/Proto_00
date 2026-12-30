// Copyright Proto_00. All Rights Reserved.

#include "Widgets/SProtoTelemetryOverlay.h"
#include "Styling/CoreStyle.h"
#include "Telemetry/ProtoTelemetrySubsystem.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

void SProtoTelemetryOverlay::Construct(const FArguments& InArgs)
{
	TelemetrySubsystem = InArgs._TelemetrySubsystem;

	ChildSlot
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Top)
	.Padding(FMargin(16.0f, 16.0f, 0.0f, 0.0f))
	[
		SNew(SBorder)
		.BorderBackgroundColor(FLinearColor(0.04f, 0.04f, 0.06f, 0.80f))
		.Padding(FMargin(12.0f, 8.0f))
		[
			SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Mono", 11))
			.ColorAndOpacity(FLinearColor(0.88f, 0.94f, 0.86f, 1.0f))
			.Text(this, &SProtoTelemetryOverlay::GetTelemetryText)
		]
	];
}

FText SProtoTelemetryOverlay::GetTelemetryText() const
{
	FProtoTelemetrySnapshot Snap;
	if (TelemetrySubsystem.IsValid())
	{
		Snap = TelemetrySubsystem->GetLatestSnapshot();
	}

	return FText::FromString(FString::Printf(
		TEXT("PROTO_00 TELEMETRY [F1]\n")
		TEXT("CPU ms          : %6.2f ms\n")
		TEXT("GPU ms          : %6.2f ms\n")
		TEXT("VRAM MB         : %6.1f MB\n")
		TEXT("Active Enemies  : %d\n")
		TEXT("Active Particles: %d\n")
		TEXT("Ping ms         : %6.1f ms"),
		Snap.CpuMs,
		Snap.GpuMs,
		Snap.VramMb,
		Snap.ActiveEnemies,
		Snap.ActiveParticles,
		Snap.PingMs));
}

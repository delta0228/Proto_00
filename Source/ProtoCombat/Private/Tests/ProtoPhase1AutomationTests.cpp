// Copyright Proto_00. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GAS/ProtoAbilitySystemComponent.h"
#include "Movement/ProtoCharacterMovementComponent.h"
#include "ProtoCoreTypes.h"
#include "ProtoGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase1CameraADRTest,
	"Proto_00.Phase1.CameraADRAndFrustum",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase1CameraADRTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Camera Pitch ADR"), ProtoADR::CameraPitchDeg, -52.0f);
	TestEqual(TEXT("Camera Yaw ADR"), ProtoADR::CameraYawDeg, 45.0f);
	TestEqual(TEXT("Camera FOV_h ADR"), ProtoADR::CameraFovHorizontalDeg, 45.0f);
	TestEqual(TEXT("Camera Arm ADR"), ProtoADR::CameraArmLengthCm, 2250.0f);
	TestTrue(TEXT("TargetOffset (-71,-71,0)"), ProtoADR::CameraTargetOffsetCm.Equals(FVector(-71.0, -71.0, 0.0), 0.01));

	const double PitchRad = FMath::DegreesToRadians(52.0);
	const double FovHRad = FMath::DegreesToRadians(static_cast<double>(ProtoADR::CameraFovHorizontalDeg));
	const double FovVRad = 2.0 * FMath::Atan(FMath::Tan(FovHRad * 0.5) / (16.0 / 9.0));
	const double HeightCm = 2.0 * ProtoADR::CameraArmLengthCm * FMath::Tan(FovVRad * 0.5);
	const double CharScreenPct = (ProtoADR::PlayerHeightCm * FMath::Cos(PitchRad)) / HeightCm * 100.0;
	const double OffsetHoriz = FMath::Sqrt(71.0 * 71.0 + 71.0 * 71.0);
	const double HudShiftPct = (OffsetHoriz * FMath::Sin(PitchRad)) / HeightCm * 100.0;

	TestTrue(TEXT("180cm 8-9 head character screen height ~10.57%"), FMath::IsNearlyEqual(CharScreenPct, 10.57, 0.1));
	TestTrue(TEXT("Bottom 15% HUD vertical shift ~+7.55%"), FMath::IsNearlyEqual(HudShiftPct, 7.55, 0.1));
	TestTrue(TEXT("Ultrawide clamp is 21:9"), FMath::IsNearlyEqual(ProtoADR::MaxAllowedAspectRatio, 21.0f / 9.0f, 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase1DodgeRollIntegralTest,
	"Proto_00.Phase1.DodgeRollAsymmetricIntegral",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase1DodgeRollIntegralTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("u=0.0 is 1.65x"), FMath::IsNearlyEqual(FRootMotionSource_ProtoDodgeRoll::EvaluateSpeedMultiplier(0.0f), 1.65f, 0.001f));
	TestTrue(TEXT("u=0.35 is 1.65x"), FMath::IsNearlyEqual(FRootMotionSource_ProtoDodgeRoll::EvaluateSpeedMultiplier(0.35f), 1.65f, 0.001f));
	TestTrue(TEXT("u=0.50 is 1.00x"), FMath::IsNearlyEqual(FRootMotionSource_ProtoDodgeRoll::EvaluateSpeedMultiplier(0.50f), 1.00f, 0.001f));
	TestTrue(TEXT("u=0.65 is 0.35x"), FMath::IsNearlyEqual(FRootMotionSource_ProtoDodgeRoll::EvaluateSpeedMultiplier(0.65f), 0.35f, 0.001f));
	TestTrue(TEXT("u=1.00 is 0.35x"), FMath::IsNearlyEqual(FRootMotionSource_ProtoDodgeRoll::EvaluateSpeedMultiplier(1.00f), 0.35f, 0.001f));

	constexpr int32 Steps = 10000;
	const double AvgSpeed = ProtoADR::DodgeDistanceCm / ProtoADR::DodgeDurationSec; // 400 cm/s
	double IntegratedDist = 0.0;
	double EvadeWindowDist = 0.0;
	for (int32 i = 0; i < Steps; ++i)
	{
		const float U = (static_cast<float>(i) + 0.5f) / static_cast<float>(Steps);
		const double Mult = FRootMotionSource_ProtoDodgeRoll::EvaluateSpeedMultiplier(U);
		const double DeltaDist = (AvgSpeed * Mult) * (static_cast<double>(ProtoADR::DodgeDurationSec) / Steps);
		IntegratedDist += DeltaDist;
		if (U <= ProtoADR::DodgeEvadeWindowEndU)
		{
			EvadeWindowDist += DeltaDist;
		}
	}

	TestTrue(TEXT("Total asymmetric roll distance == 460.0 cm"), FMath::IsNearlyEqual(IntegratedDist, 460.0, 0.05));
	TestTrue(TEXT("Evade window [0..0.529] covers ~80.3% of roll distance"), FMath::IsNearlyEqual(EvadeWindowDist / IntegratedDist, 0.803, 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase1EvadeCategoryTest,
	"Proto_00.Phase1.DodgeEvadeCategoryGating",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase1EvadeCategoryTest::RunTest(const FString& Parameters)
{
	UProtoAbilitySystemComponent* ASC = NewObject<UProtoAbilitySystemComponent>(GetTransientPackage());
	TestNotNull(TEXT("ASC constructed"), ASC);

	TestFalse(TEXT("Strike not evaded without Evading tag"), ASC->CanEvadeDamageCategory(EProtoDamageCategory::Strike));

	ASC->SetReplicatedStateTag(ProtoGameplayTags::State_Combat_Evading, true);
	TestTrue(TEXT("Strike evaded during [0..0.529]"), ASC->CanEvadeDamageCategory(EProtoDamageCategory::Strike));
	TestTrue(TEXT("Projectile evaded during [0..0.529]"), ASC->CanEvadeDamageCategory(EProtoDamageCategory::Projectile));
	TestFalse(TEXT("GroundAoE NOT evaded"), ASC->CanEvadeDamageCategory(EProtoDamageCategory::GroundAoE));
	TestFalse(TEXT("Slam NOT evaded"), ASC->CanEvadeDamageCategory(EProtoDamageCategory::Slam));
	TestFalse(TEXT("DoT NOT evaded"), ASC->CanEvadeDamageCategory(EProtoDamageCategory::DoT));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase1CollisionAndAimTest,
	"Proto_00.Phase1.CollisionChannelsAndAimConstants",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase1CollisionAndAimTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("ECC_AimGround == GameTraceChannel1"), PROTO_ECC_AimGround, ECC_GameTraceChannel1);
	TestEqual(TEXT("ECC_EnemyTarget == GameTraceChannel2"), PROTO_ECC_EnemyTarget, ECC_GameTraceChannel2);
	TestEqual(TEXT("ECC_CameraOcclusion == GameTraceChannel3"), PROTO_ECC_CameraOcclusion, ECC_GameTraceChannel3);
	TestEqual(TEXT("ECC_SmallEnemy == GameTraceChannel4"), PROTO_ECC_SmallEnemy, ECC_GameTraceChannel4);
	TestEqual(TEXT("ECC_BossHitbox == GameTraceChannel5"), PROTO_ECC_BossHitbox, ECC_GameTraceChannel5);
	TestEqual(TEXT("Aim chest offset +115 cm"), ProtoADR::AimChestOffsetCm, 115.0f);
	TestEqual(TEXT("Aim ground clamp +-250 cm"), ProtoADR::AimGroundClampDeltaCm, 250.0f);
	TestEqual(TEXT("Sprint hold 0.30 s"), ProtoADR::SprintHoldThresholdSec, 0.30f);
	TestEqual(TEXT("Sprint HeavyStun 3.0 s"), ProtoADR::SprintHitHeavyStunSec, 3.0f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

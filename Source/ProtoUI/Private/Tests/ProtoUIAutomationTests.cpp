// Copyright Proto_00. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "ProtoHUD.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase3HealthBarPoolTest,
	"Proto_00.Phase3.HealthBarPoolMax40Slots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase3HealthBarPoolTest::RunTest(const FString& Parameters)
{
	AProtoHUD* HudCDO = GetMutableDefault<AProtoHUD>();
	TestNotNull(TEXT("AProtoHUD CDO valid"), HudCDO);
	if (HudCDO)
	{
		TestEqual(TEXT("Screen-projected healthbar pool locked to 40 slots"), HudCDO->GetHealthBarPoolCapacity(), ProtoADR::MaxHealthBarPoolSlots);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

// Copyright Proto_00. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "ProtoDungeonGenerator.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase3ProceduralSector50SeedsTest,
	"Proto_00.Phase3.ProceduralSector50SeedsZeroDisconnection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase3ProceduralSector50SeedsTest::RunTest(const FString& Parameters)
{
	// Phase 3 Done Gate (EXECUTION_PLAN.md 3.3): 50 consecutive distinct seeds -> 0 disconnected exits
	for (int32 Seed = 1001; Seed <= 1050; ++Seed)
	{
		const FProtoDungeonLayout Layout = AProtoDungeonGenerator::BuildDeterministicLayout(Seed);
		TestTrue(
			FString::Printf(TEXT("Seed %d Entrance->Midpoint->Boss->Exit connected"), Seed),
			Layout.bPathVerifiedConnected);

		int32 BossCellCount = 0;
		for (const FProtoDungeonCell& Cell : Layout.Cells)
		{
			if (Cell.bIsBossSuperTile)
			{
				TestTrue(TEXT("Boss Super Tile cell must be walkable"), Cell.bWalkable);
				++BossCellCount;
			}
			TestTrue(TEXT("Safe 4-rotation steps strictly in [0, 3]"), Cell.SafeRotationSteps90 >= 0 && Cell.SafeRotationSteps90 <= 3);
		}
		// 4x4 cells * 400 cm = 16x16 m Boss Super Tile Arena
		TestEqual(FString::Printf(TEXT("Seed %d Boss Super Tile has 16 cells (16x16 m)"), Seed), BossCellCount, 16);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

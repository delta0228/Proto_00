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
	// Phase 3 Done Gate: 50 consecutive distinct seeds with genuine impassable interior obstacles -> 0 disconnected exits
	for (int32 Seed = 1001; Seed <= 1050; ++Seed)
	{
		const FProtoDungeonLayout Layout = AProtoDungeonGenerator::BuildDeterministicLayout(Seed);
		TestTrue(
			FString::Printf(TEXT("Seed %d Entrance->Midpoint->Boss->Exit connected"), Seed),
			Layout.bPathVerifiedConnected);
		TestTrue(
			FString::Printf(TEXT("Seed %d placed genuine impassable obstacles (%d >= 15)"), Seed, Layout.BlockedObstacleCount),
			Layout.BlockedObstacleCount >= 15);

		int32 BossCellCount = 0;
		for (const FProtoDungeonCell& Cell : Layout.Cells)
		{
			if (Cell.bIsBossSuperTile)
			{
				TestTrue(TEXT("Boss Super Tile cell must be walkable"), Cell.bWalkable);
				TestFalse(TEXT("Boss Super Tile cell cannot be blocked obstacle"), Cell.bBlockedObstacle);
				++BossCellCount;
			}
			TestTrue(TEXT("Safe 4-rotation steps strictly in [0, 3]"), Cell.SafeRotationSteps90 >= 0 && Cell.SafeRotationSteps90 <= 3);
		}
		TestEqual(FString::Printf(TEXT("Seed %d Boss Super Tile has 16 cells (16x16 m)"), Seed), BossCellCount, 16);
	}

	// Non-trivial negative BFS verification: sealing the Exit cell MUST make VerifyLayoutConnected return false
	FProtoDungeonLayout BrokenLayout = AProtoDungeonGenerator::BuildDeterministicLayout(1991);
	TestTrue(TEXT("Baseline layout connected before severing"), AProtoDungeonGenerator::VerifyLayoutConnected(BrokenLayout));
	const int32 ExitIdx = BrokenLayout.GetCellIndex(BrokenLayout.ExitCell.X, BrokenLayout.ExitCell.Y);
	BrokenLayout.Cells[ExitIdx].bWalkable = false;
	BrokenLayout.Cells[ExitIdx].bBlockedObstacle = true;
	TestFalse(TEXT("Severed layout MUST fail BFS reachability check"), AProtoDungeonGenerator::VerifyLayoutConnected(BrokenLayout));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

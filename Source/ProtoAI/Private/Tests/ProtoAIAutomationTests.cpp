// Copyright Proto_00. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "CombatTokenSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase2CombatTokenSwarmTest,
	"Proto_00.Phase2.CombatTokenSwarmCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase2CombatTokenSwarmTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("ProtoTokenTestWorld")));
	TestNotNull(TEXT("TestWorld created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	TestWorld->InitializeActorsForPlay(FURL());
	UCombatTokenSubsystem* TokenSys = TestWorld->GetSubsystem<UCombatTokenSubsystem>();
	TestNotNull(TEXT("UCombatTokenSubsystem created on server world"), TokenSys);

	if (TokenSys)
	{
		TArray<AActor*> Enemies;
		int32 Granted = 0;
		for (int32 i = 0; i < 10; ++i)
		{
			AActor* Dummy = TestWorld->SpawnActor<AActor>();
			Enemies.Add(Dummy);
			if (TokenSys->RequestAttackToken(Dummy, EProtoCombatTokenType::Melee, false, false))
			{
				++Granted;
			}
		}

		// ADR Lock: 10 enemies aggro -> strictly max 4 simultaneous melee attackers
		TestEqual(TEXT("Max 4 simultaneous melee tokens granted out of 10"), Granted, UCombatTokenSubsystem::MaxMeleeSlots);
		TestEqual(TEXT("Used melee slots == 4"), TokenSys->GetUsedSlots(EProtoCombatTokenType::Melee), 4);

		// Boss is exempt from token cap
		AActor* Boss = TestWorld->SpawnActor<AActor>();
		TestTrue(TEXT("Boss exempt from melee token cap"), TokenSys->RequestAttackToken(Boss, EProtoCombatTokenType::Melee, false, true));

		// Release 2 melee holders -> Elite (cost 2) can now acquire
		TokenSys->ReleaseAttackToken(Enemies[0]);
		TokenSys->ReleaseAttackToken(Enemies[1]);
		TestEqual(TEXT("Used melee slots == 2 after release"), TokenSys->GetUsedSlots(EProtoCombatTokenType::Melee), 2);
		AActor* Elite = TestWorld->SpawnActor<AActor>();
		TestTrue(TEXT("Elite consumes 2 melee slots"), TokenSys->RequestAttackToken(Elite, EProtoCombatTokenType::Melee, true, false));
		TestEqual(TEXT("Used melee slots == 4 with Elite"), TokenSys->GetUsedSlots(EProtoCombatTokenType::Melee), 4);
	}

	TestWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

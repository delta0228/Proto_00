// Copyright Proto_00. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Boss/ProtoBossCharacter.h"
#include "Camera/ProtoCameraRigComponent.h"
#include "Character/ProtoEnemyCharacter.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Character/ProtoPlayerController.h"
#include "Cinematics/ProtoCutsceneSubsystem.h"
#include "Combat/ProtoDamageExecution.h"
#include "Combat/ProtoHitboxLibrary.h"
#include "Combat/ProtoPoiseComponent.h"
#include "Data/ProtoSkillDataAsset.h"
#include "Engine/World.h"
#include "Game/ProtoGameStateBase.h"
#include "GAS/Abilities/GA_ProtoDodgeRoll.h"
#include "GAS/Abilities/GA_ProtoPrimaryAttack.h"
#include "GAS/ProtoAttributeSet.h"
#include "Investigation/ProtoClueInteractable.h"
#include "Kismet/GameplayStatics.h"
#include "LevelSequence.h"
#include "ProtoGameplayTags.h"
#include "Story/ProtoStoryNPC.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase2DamagePipelineTest,
	"Proto_00.Phase2.EightStageDamagePipeline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase2DamagePipelineTest::RunTest(const FString& Parameters)
{
	// Deterministic 8-stage test:
	// Stage 1: (80 + 20) * 1.0 = 100 Phys
	// Stage 2: ConvPhysToLight=0.6, ConvPhysToFire=0.6 (sum 1.2 -> normalized to 0.5 / 0.5 -> 50 Light, 50 Fire, 0 Phys)
	// Stage 3: Increased +50% -> 75 Light, 75 Fire
	// Stage 4: More [0.2, 0.25] -> * 1.2 * 1.25 = * 1.5 -> 112.5 Light, 112.5 Fire
	// Stage 6: Crit (roll 0.01 < 0.25, 2.0x) -> 225 Light, 225 Fire
	// Stage 7: LightResist=0.50 -> 112.5; FireResist=0.90 capped at 0.75 -> 56.25; Total = 168.75
	// Stage 8: ES=100 -> DamageToES=100, DamageToHP=68.75
	FProtoDamageEvalInput In;
	In.WeaponBaseDamage = 80.0f;
	In.FlatPhysical = 20.0f;
	In.DamageEffectiveness = 1.0f;
	In.ConvPhysToLight = 0.6f;
	In.ConvPhysToFire = 0.6f;
	In.SumIncreased = 0.5f;
	In.MoreMultipliers = { 0.20f, 0.25f };
	In.CritChance = 0.25f;
	In.CritMultiplier = 2.0f;
	In.CritRoll = 0.01f;
	In.TargetLightResist = 0.50f;
	In.TargetFireResist = 0.90f; // Must clamp to TargetMaxResistCap (0.75)
	In.TargetMaxResistCap = 0.75f;
	In.TargetCurrentES = 100.0f;
	In.TargetCurrentHP = 200.0f;

	const FProtoDamageEvalResult Out = UProtoDamageExecution::EvaluateEightStageDamage(In);
	TestTrue(TEXT("Crit triggered"), Out.bWasCrit);
	TestFalse(TEXT("Not evaded"), Out.bWasEvaded);
	TestTrue(TEXT("Normalized Phys == 0"), FMath::IsNearlyEqual(Out.PostMitPhysical, 0.0f, 0.01f));
	TestTrue(TEXT("Light == 112.5"), FMath::IsNearlyEqual(Out.PostMitLightning, 112.5f, 0.01f));
	TestTrue(TEXT("Fire == 56.25 (75% cap)"), FMath::IsNearlyEqual(Out.PostMitFire, 56.25f, 0.01f));
	TestTrue(TEXT("Total == 168.75 (<0.01% error)"), FMath::IsNearlyEqual(Out.TotalFinalDamage, 168.75f, 0.01f));
	TestTrue(TEXT("ES absorbs 100"), FMath::IsNearlyEqual(Out.DamageToES, 100.0f, 0.01f));
	TestTrue(TEXT("HP absorbs 68.75"), FMath::IsNearlyEqual(Out.DamageToHP, 68.75f, 0.01f));

	// Stage 5 Evade test: Strike evaded == 0, Slam NOT evaded
	FProtoDamageEvalInput EvadeIn = In;
	EvadeIn.bTargetEvading = true;
	EvadeIn.DamageCategory = EProtoDamageCategory::Strike;
	const FProtoDamageEvalResult EvadeOut = UProtoDamageExecution::EvaluateEightStageDamage(EvadeIn);
	TestTrue(TEXT("Strike evaded"), EvadeOut.bWasEvaded);
	TestEqual(TEXT("Evaded damage == 0"), EvadeOut.TotalFinalDamage, 0.0f);

	EvadeIn.DamageCategory = EProtoDamageCategory::Slam;
	const FProtoDamageEvalResult SlamOut = UProtoDamageExecution::EvaluateEightStageDamage(EvadeIn);
	TestFalse(TEXT("Slam NOT evaded"), SlamOut.bWasEvaded);
	TestTrue(TEXT("Slam deals full damage"), SlamOut.TotalFinalDamage > 160.0f);

	// Stage 7 Armour DR = A / (A + 10D) max 0.90
	FProtoDamageEvalInput ArmIn;
	ArmIn.WeaponBaseDamage = 100.0f;
	ArmIn.TargetArmour = 1000.0f; // 1000 / (1000 + 1000) = 50% DR -> 50 dmg
	ArmIn.CritRoll = 1.0f;
	const FProtoDamageEvalResult ArmOut = UProtoDamageExecution::EvaluateEightStageDamage(ArmIn);
	TestTrue(TEXT("Armour 1000 vs 100 Phys -> 50 dmg"), FMath::IsNearlyEqual(ArmOut.PostMitPhysical, 50.0f, 0.01f));
	// Pure Phys Melee poise bonus = 1.5 * 1.5 = 2.25x
	TestTrue(TEXT("Phys+Melee Poise == 2.25x (112.5)"), FMath::IsNearlyEqual(ArmOut.ComputedPoiseBuildup, 112.5f, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase2PoiseAndBossCapsTest,
	"Proto_00.Phase2.PoiseHeavyStunAndBossCaps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase2PoiseAndBossCapsTest::RunTest(const FString& Parameters)
{
	UProtoPoiseComponent* BossPoise = NewObject<UProtoPoiseComponent>(GetTransientPackage());
	BossPoise->EntityTier = EProtoPoiseEntityTier::Boss;
	BossPoise->BaseHeavyStunThreshold = 100.0f;

	// Light Stun < 15% ignored
	TestFalse(TEXT("LightStun <15% ignored"), BossPoise->TryApplyLightStun(0.14f, 0.0f));
	TestTrue(TEXT("LightStun >=15% triggers"), BossPoise->TryApplyLightStun(0.25f, 0.10f));

	// Boss Primed threshold = 70%
	TestFalse(TEXT("69% not primed"), BossPoise->AddHeavyStunBuildup(69.0f));
	TestFalse(TEXT("IsPrimed false at 69%"), BossPoise->IsPrimed());
	TestFalse(TEXT("71% primed"), BossPoise->AddHeavyStunBuildup(2.0f));
	TestTrue(TEXT("IsPrimed true at 71%"), BossPoise->IsPrimed());

	// Trigger Boss 6.0s HeavyStun -> ends -> +500% threshold surge (600.0) -> decays over 16.5s back to 100.0
	TestTrue(TEXT("100% triggers HeavyStun"), BossPoise->AddHeavyStunBuildup(30.0f));
	TestTrue(TEXT("Boss is HeavyStunned"), BossPoise->IsHeavyStunned());

	BossPoise->SimulateStep(5.9f);
	TestTrue(TEXT("Boss still HeavyStunned at 5.9s"), BossPoise->IsHeavyStunned());
	BossPoise->SimulateStep(0.2f);
	TestFalse(TEXT("Boss HeavyStun expired after 6.0s"), BossPoise->IsHeavyStunned());
	TestTrue(TEXT("Surge threshold == 600 (+500%)"), FMath::IsNearlyEqual(BossPoise->GetEffectiveHeavyStunThreshold(), 600.0f, 1.0f));

	BossPoise->SimulateStep(16.5f);
	TestTrue(TEXT("Threshold returns to 100 after 16.5s"), FMath::IsNearlyEqual(BossPoise->GetEffectiveHeavyStunThreshold(), 100.0f, 0.5f));

	// Boss Freeze max 3 consumes (4.0s active + 14.0s recovery)
	for (int32 i = 0; i < 3; ++i)
	{
		TestTrue(TEXT("Boss Freeze consume succeeds"), BossPoise->TryTriggerFreeze());
		BossPoise->SimulateStep(4.1f);  // expire freeze
		BossPoise->SimulateStep(14.1f); // expire recovery
	}
	TestEqual(TEXT("Boss Freeze consumes == 3"), BossPoise->GetBossFreezeConsumes(), 3);
	TestFalse(TEXT("4th Boss Freeze blocked"), BossPoise->TryTriggerFreeze());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase2HitboxBoundaryTest,
	"Proto_00.Phase2.HitboxSingleSourceBoundary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase2HitboxBoundaryTest::RunTest(const FString& Parameters)
{
	const FVector Origin(0.0, 0.0, 0.0);
	const FVector Fwd(1.0, 0.0, 0.0);

	// 1. Circle R=300: +295 inside (hit), +305 outside (miss)
	FProtoHitboxSpec Circle;
	Circle.Shape = EProtoHitboxShape::Circle;
	Circle.RadiusCm = 300.0f;
	TestTrue(TEXT("Circle 5cm inside hits"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Circle, FVector(295.0, 0.0, 0.0)));
	TestFalse(TEXT("Circle 5cm outside misses"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Circle, FVector(305.0, 0.0, 0.0)));

	// 2. DonutRing Inner=150 Outer=320
	FProtoHitboxSpec Donut;
	Donut.Shape = EProtoHitboxShape::DonutRing;
	Donut.InnerRadiusCm = 150.0f;
	Donut.RadiusCm = 320.0f;
	TestFalse(TEXT("Donut inner safe zone misses"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Donut, FVector(145.0, 0.0, 0.0)));
	TestTrue(TEXT("Donut ring band hits"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Donut, FVector(155.0, 0.0, 0.0)));
	TestTrue(TEXT("Donut outer inside hits"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Donut, FVector(315.0, 0.0, 0.0)));
	TestFalse(TEXT("Donut outer outside misses"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Donut, FVector(325.0, 0.0, 0.0)));

	// 3. Cone R=250 HalfAngle=45 deg
	FProtoHitboxSpec Cone;
	Cone.Shape = EProtoHitboxShape::Cone;
	Cone.RadiusCm = 250.0f;
	Cone.HalfAngleDeg = 45.0f;
	TestTrue(TEXT("Cone center hits"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Cone, FVector(200.0, 50.0, 0.0)));
	TestFalse(TEXT("Cone 60deg outside misses"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Cone, FVector(100.0, 200.0, 0.0)));

	// 4. LineBox L=400 W=120
	FProtoHitboxSpec Box;
	Box.Shape = EProtoHitboxShape::LineBox;
	Box.LengthCm = 400.0f;
	Box.WidthCm = 120.0f;
	TestTrue(TEXT("LineBox 5cm inside hits"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Box, FVector(395.0, 55.0, 0.0)));
	TestFalse(TEXT("LineBox 5cm past width misses"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Box, FVector(200.0, 65.0, 0.0)));
	TestFalse(TEXT("LineBox 5cm past length misses"), UProtoHitboxLibrary::EvaluatePointInHitbox(Origin, Fwd, Box, FVector(405.0, 0.0, 0.0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase2SkillScalingAndDodgeFormulaTest,
	"Proto_00.Phase2.SkillAttackSpeedScalingAndDodgeFormula",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase2SkillScalingAndDodgeFormulaTest::RunTest(const FString& Parameters)
{
	UProtoSkillDataAsset* Skill = NewObject<UProtoSkillDataAsset>(GetTransientPackage());
	Skill->WindupSec = 0.30f;
	Skill->ActiveSec = 0.15f;
	Skill->RecoverySec = 0.45f;
	Skill->BaseAttackTimeScale = 1.0f;

	float W = 0.0f, A = 0.0f, R = 0.0f;
	UGA_ProtoPrimaryAttack::ComputeScaledSkillTimings(Skill, 1.5f, W, A, R); // +50% AttackSpeed -> 1 / 1.5
	TestTrue(TEXT("Windup scaled by 1/1.5 (0.20s)"), FMath::IsNearlyEqual(W, 0.20f, 0.001f));
	TestTrue(TEXT("Active scaled by 1/1.5 (0.10s)"), FMath::IsNearlyEqual(A, 0.10f, 0.001f));
	TestTrue(TEXT("Recovery scaled by 1/1.5 (0.30s)"), FMath::IsNearlyEqual(R, 0.30f, 0.001f));

	float DistCm = 0.0f, DurSec = 0.0f;
	UGA_ProtoDodgeRoll::ComputeScaledDodgeMetrics(1.0f, 1.0f, 1.0f, 0.0f, DistCm, DurSec);
	TestTrue(TEXT("Baseline Dodge D=460cm"), FMath::IsNearlyEqual(DistCm, 460.0f, 0.01f));
	TestTrue(TEXT("Baseline Dodge T=1.15s"), FMath::IsNearlyEqual(DurSec, 1.15f, 0.001f));

	// M=1.21 (sqrt=1.1), R=1.0, S=1.0, A=0.4 -> floor((5.0*1.1)*10)/10 = 5.5m (550cm), T = 1.15/1.1 = 1.04545s
	UGA_ProtoDodgeRoll::ComputeScaledDodgeMetrics(1.21f, 1.0f, 1.0f, 0.4f, DistCm, DurSec);
	TestTrue(TEXT("Scaled Dodge D=550cm"), FMath::IsNearlyEqual(DistCm, 550.0f, 0.01f));
	TestTrue(TEXT("Scaled Dodge T=1.045s"), FMath::IsNearlyEqual(DurSec, 1.15f / 1.1f, 0.002f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoPhase2LiveCombatIntegrationTest,
	"Proto_00.Phase2.LiveGasExecCalcEnemyDeathBossAttackAndCapsuleHitbox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoPhase2LiveCombatIntegrationTest::RunTest(const FString& Parameters)
{
	// 1. Capsule-aware Hitbox verification: 450 cm Boss (Radius=95 cm) at X=240 cm MUST be hit by 160 cm Cone slash
	FProtoHitboxSpec SlashCone;
	SlashCone.Shape = EProtoHitboxShape::Cone;
	SlashCone.RadiusCm = 160.0f;
	SlashCone.HalfAngleDeg = 55.0f;
	TestFalse(TEXT("Center-point only misses Boss at 240cm"),
		UProtoHitboxLibrary::EvaluatePointInHitbox(FVector::ZeroVector, FVector::ForwardVector, SlashCone, FVector(240.0, 0.0, 0.0)));
	TestTrue(TEXT("Capsule-aware hitbox hits 95cm-radius Boss at 240cm"),
		UProtoHitboxLibrary::EvaluateCapsuleInHitbox(FVector::ZeroVector, FVector::ForwardVector, SlashCone, FVector(240.0, 0.0, 0.0), 95.0f, 225.0f));
	TestFalse(TEXT("Capsule-aware hitbox misses 95cm-radius Boss at 270cm (>255cm)"),
		UProtoHitboxLibrary::EvaluateCapsuleInHitbox(FVector::ZeroVector, FVector::ForwardVector, SlashCone, FVector(270.0, 0.0, 0.0), 95.0f, 225.0f));

	// 2. Live UWorld GAS ExecCalc (UGE_ProtoDamage) -> Enemy Death & Boss Phase 2 + Autonomous Attack Start
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("ProtoLiveCombatWorld")));
	TestNotNull(TEXT("Live combat test world created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}
	TestWorld->InitializeActorsForPlay(FURL());

	AProtoEnemyCharacter* Enemy = TestWorld->SpawnActor<AProtoEnemyCharacter>(FVector(200.0, 0.0, 100.0), FRotator::ZeroRotator);
	AProtoBossCharacter* Boss = TestWorld->SpawnActor<AProtoBossCharacter>(FVector(600.0, 0.0, 230.0), FRotator::ZeroRotator);
	AProtoPlayerCharacter* Player = TestWorld->SpawnActor<AProtoPlayerCharacter>(FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);
	TestNotNull(TEXT("Enemy spawned"), Enemy);
	TestNotNull(TEXT("Boss spawned"), Boss);
	TestNotNull(TEXT("Player spawned"), Player);

	if (Enemy && Boss && Player)
	{
		Enemy->DispatchBeginPlay();
		Boss->DispatchBeginPlay();
		Player->DispatchBeginPlay();

		// Apply lethal damage strictly through GAS UGE_ProtoDamage -> UProtoDamageExecution
		FProtoDamageApplyParams LethalParams;
		LethalParams.PhysicalDamage = 500.0f;
		LethalParams.DamageCategory = EProtoDamageCategory::Strike;
		LethalParams.InstigatorActor = Player;
		TestTrue(TEXT("GAS ExecCalc applied to Enemy"),
			UProtoDamageExecution::ApplyDamageEffect(nullptr, Enemy->GetAbilitySystemComponent(), LethalParams));
		TestTrue(TEXT("Enemy died via PostGameplayEffectExecute"), Enemy->IsDead());
		TestTrue(TEXT("Dead enemy has replicated State.Combat.Dead tag"),
			Enemy->GetAbilitySystemComponent()->HasMatchingGameplayTag(ProtoGameplayTags::State_Combat_Dead));

		// Apply >50% damage (750 vs 1200 HP) to Boss via GAS ExecCalc -> Phase 2 + Destructible Parts + HeavyStun CC block -> Post-Stun Attack Start
		FProtoDamageApplyParams BossHitParams;
		BossHitParams.PhysicalDamage = 750.0f;
		BossHitParams.DamageCategory = EProtoDamageCategory::Strike;
		BossHitParams.InstigatorActor = Player;
		TestTrue(TEXT("GAS ExecCalc applied to Boss"),
			UProtoDamageExecution::ApplyDamageEffect(nullptr, Boss->GetAbilitySystemComponent(), BossHitParams));
		TestEqual(TEXT("Boss transitioned to Phase 2 automatically via ExecCalc"), Boss->GetCurrentPhase(), 2);
		TestTrue(TEXT("Boss destructible parts detached"), Boss->AreDestructiblePartsDetached());
		TestTrue(TEXT("Boss has replicated State.Boss.Phase2 tag"),
			Boss->GetAbilitySystemComponent()->HasMatchingGameplayTag(ProtoGameplayTags::State_Boss_Phase2));

		// Verify 1500 dmg triggered Boss HeavyStun and genuinely blocks Boss attack while stunned
		TestTrue(TEXT("Boss entered HeavyStun from ExecCalc poise buildup"), Boss->GetPoiseComponent()->IsHeavyStunned());
		TestFalse(TEXT("Boss attack blocked while HeavyStunned"), Boss->TrySelectAndStartBossAttack(Player));

		// Advance past 6.0s Boss HeavyStun -> Boss autonomously starts Phase 2 attack in C++
		Boss->GetPoiseComponent()->SimulateStep(6.1f);
		TestFalse(TEXT("Boss HeavyStun expired after 6.1s"), Boss->GetPoiseComponent()->IsHeavyStunned());
		TestTrue(TEXT("Boss autonomously starts Phase 2 attack in C++"), Boss->TrySelectAndStartBossAttack(Player));
		TestTrue(TEXT("Boss attack is in progress"), Boss->IsAttackInProgress());
	}

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoCutsceneControllerVerificationTest,
	"Proto_00.Cinematics.CutsceneRuntimeGuardsAndCleanup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoCutsceneControllerVerificationTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("ProtoCutsceneTestWorld")));
	TestNotNull(TEXT("Cutscene test world created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}
	TestWorld->InitializeActorsForPlay(FURL());

	AProtoGameStateBase* GS = TestWorld->SpawnActor<AProtoGameStateBase>();
	TestWorld->SetGameState(GS);
	AProtoBossCharacter* Boss = TestWorld->SpawnActor<AProtoBossCharacter>(FVector(600.0, 0.0, 230.0), FRotator::ZeroRotator);
	AProtoPlayerCharacter* Player = TestWorld->SpawnActor<AProtoPlayerCharacter>(FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);
	UProtoCutsceneSubsystem* CutsceneSub = TestWorld->GetSubsystem<UProtoCutsceneSubsystem>();

	TestNotNull(TEXT("GameState spawned"), GS);
	TestNotNull(TEXT("Boss spawned"), Boss);
	TestNotNull(TEXT("Player spawned"), Player);
	TestNotNull(TEXT("CutsceneSubsystem active"), CutsceneSub);

	if (GS && Boss && Player && CutsceneSub)
	{
		Boss->DispatchBeginPlay();
		Player->DispatchBeginPlay();

		FProtoCutscenePlaybackConfig Config;
		Config.SkipGraceDelaySec = 0.40f;
		Config.CameraBlendOutSec = 0.45f;

		// 1. Null / missing ULevelSequence asset guard — must abort cleanly without locking state
		TestFalse(TEXT("Null sequence rejected cleanly"), CutsceneSub->ServerTriggerBossEncounterCutscene(nullptr, Boss, Config));
		TestFalse(TEXT("Cutscene not active after null asset"), CutsceneSub->IsCutsceneActive());
		TestFalse(TEXT("GameState cutscene flag false after null asset"), GS->IsBossIntroCutsceneActive());

		// 2. Valid ULevelSequence triggers server gate, freezes Boss AI, grants cutscene invulnerability
		ULevelSequence* TransientSeq = NewObject<ULevelSequence>(GetTransientPackage(), TEXT("LS_TestBossIntro"));
		TransientSeq->Initialize();

		TestTrue(TEXT("Valid Boss encounter cutscene starts"), CutsceneSub->ServerTriggerBossEncounterCutscene(TransientSeq, Boss, Config));
		TestTrue(TEXT("Cutscene active"), CutsceneSub->IsCutsceneActive());
		TestTrue(TEXT("Replicated GameState cutscene flag active"), GS->IsBossIntroCutsceneActive());

		// 3. Duplicate trigger guard
		TestFalse(TEXT("Duplicate cutscene trigger rejected"), CutsceneSub->ServerTriggerBossEncounterCutscene(TransientSeq, Boss, Config));

		// 4. Boss AI freeze & Cutscene Invulnerability gate (test against Boss ASC which is self-owned without PlayerState)
		TestFalse(TEXT("Boss attack blocked during cutscene"), Boss->TrySelectAndStartBossAttack(Player));
		const UProtoAttributeSet* BossAttrs = Boss->GetAbilitySystemComponent()->GetSet<UProtoAttributeSet>();
		const float PreHP = BossAttrs ? BossAttrs->GetHealth() : 0.0f;
		FProtoDamageApplyParams DmgParams;
		DmgParams.PhysicalDamage = 250.0f;
		DmgParams.DamageCategory = EProtoDamageCategory::Strike;
		DmgParams.InstigatorActor = Player;
		UProtoDamageExecution::ApplyDamageEffect(nullptr, Boss->GetAbilitySystemComponent(), DmgParams);
		TestEqual(TEXT("Target took 0 damage during cutscene invulnerability"), BossAttrs ? BossAttrs->GetHealth() : -1.0f, PreHP);

		// 5. Skip grace delay enforced before 0.40s
		TestFalse(TEXT("Skip rejected within 0.40s grace window"), CutsceneSub->RequestSkipCutscene(false));

		// 6. Skip + single idempotent cleanup restores TimeDilation, clears GameState flag, unlocks Boss combat
		UGameplayStatics::SetGlobalTimeDilation(TestWorld, 0.35f);
		TestTrue(TEXT("Force skip succeeds"), CutsceneSub->RequestSkipCutscene(true));
		TestFalse(TEXT("Cutscene inactive after skip"), CutsceneSub->IsCutsceneActive());
		TestFalse(TEXT("GameState cutscene flag cleared"), GS->IsBossIntroCutsceneActive());
		TestTrue(TEXT("GlobalTimeDilation restored to 1.0"), FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(TestWorld), 1.0f, 0.001f));

		// Calling cleanup a second time must be 100% idempotent
		CutsceneSub->EndCutsceneCleanup(true);
		TestFalse(TEXT("Idempotent double cleanup keeps state clean"), GS->IsBossIntroCutsceneActive());

		// Boss combat resumes cleanly after cutscene ends
		TestTrue(TEXT("Boss can attack immediately after cutscene ends"), Boss->TrySelectAndStartBossAttack(Player));
	}

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoMorgueIntegratedMissionFlowTest,
	"Proto_00.Morgue.InvestigationDeductionToBossFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoMorgueIntegratedMissionFlowTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("ProtoMorgueMissionTestWorld")));
	TestNotNull(TEXT("Morgue mission test world created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}
	TestWorld->InitializeActorsForPlay(FURL());

	AProtoGameStateBase* GS = TestWorld->SpawnActor<AProtoGameStateBase>();
	TestWorld->SetGameState(GS);
	AProtoBossCharacter* Boss = TestWorld->SpawnActor<AProtoBossCharacter>(FVector(900.0, 0.0, 230.0), FRotator::ZeroRotator);
	AProtoPlayerCharacter* Player = TestWorld->SpawnActor<AProtoPlayerCharacter>(FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);
	AProtoPlayerController* PC = TestWorld->SpawnActor<AProtoPlayerController>();

	TArray<AProtoClueInteractable*> Clues;
	for (int32 i = 0; i < 5; ++i)
	{
		AProtoClueInteractable* Clue = TestWorld->SpawnActor<AProtoClueInteractable>(FVector(120.0 * (i + 1), 0.0, 0.0), FRotator::ZeroRotator);
		if (Clue)
		{
			Clue->ClueIndex = i;
			Clue->ClueCode = FString::Printf(TEXT("EV-0%d"), i + 1);
			Clue->DispatchBeginPlay();
			Clues.Add(Clue);
		}
	}

	if (GS && Boss && Player && PC && Clues.Num() == 5)
	{
		Boss->DispatchBeginPlay();
		Player->DispatchBeginPlay();
		PC->DispatchBeginPlay();

		// 1. Spawning 5 clues activates InvestigateClamp07 and holds Boss combat in standby
		TestEqual(TEXT("Mission starts in InvestigateClamp07"), GS->GetMorgueMissionPhase(), EProtoMorgueMissionPhase::InvestigateClamp07);
		TestTrue(TEXT("Investigation hold active"), GS->IsMorgueInvestigationHoldActive());
		TestFalse(TEXT("Boss attack frozen during investigation"), Boss->TrySelectAndStartBossAttack(Player));

		// 2. Collect all 5 clues -> automatically advances to DeductionConfrontation
		for (int32 i = 0; i < 5; ++i)
		{
			TestTrue(TEXT("Clue interaction succeeds"), Clues[i]->Interact(Player));
		}
		TestEqual(TEXT("All 5 clues recorded"), GS->GetCollectedClueCount(), 5);
		TestEqual(TEXT("Phase advances to DeductionConfrontation"), GS->GetMorgueMissionPhase(), EProtoMorgueMissionPhase::DeductionConfrontation);

		// 3. Wrong answer on Deduction 1 (blaming Tar-Sem) stays on step 0 with error feedback
		PC->ServerSubmitMorgueDeduction(1);
		TestEqual(TEXT("Wrong deduction stays on step 0"), GS->GetDeductionStep(), 0);
		TestTrue(TEXT("Error feedback flagged"), GS->WasLastDeductionError());

		// 4. Correct Deduction 1 (Choice 2: Emergency Translator) advances to step 1
		PC->ServerSubmitMorgueDeduction(2);
		TestEqual(TEXT("Deduction 1 advances to step 1"), GS->GetDeductionStep(), 1);
		TestFalse(TEXT("Correct deduction clears error"), GS->WasLastDeductionError());

		// 5. Wrong Final Accusation (Choice 2: Tar-Sem Bad Branch) keeps phase in DeductionConfrontation
		PC->ServerSubmitMorgueDeduction(2);
		TestEqual(TEXT("Bad accusation keeps DeductionConfrontation for retry"), GS->GetMorgueMissionPhase(), EProtoMorgueMissionPhase::DeductionConfrontation);
		TestTrue(TEXT("Bad branch error flagged"), GS->WasLastDeductionError());

		// 6. Correct Final Accusation (Choice 1: Kyle Ren + -84kg/45cm/fibers/memo) unlocks BossConfrontation!
		Boss->bEnableEncounterCutscene = false; // Skip LevelSequence playback in headless unit world
		PC->ServerSubmitMorgueDeduction(1);
		TestEqual(TEXT("True accusation unlocks BossConfrontation"), GS->GetMorgueMissionPhase(), EProtoMorgueMissionPhase::BossConfrontation);
		TestFalse(TEXT("Investigation hold released"), GS->IsMorgueInvestigationHoldActive());
		TestTrue(TEXT("Boss can now attack in live 3D combat"), Boss->TrySelectAndStartBossAttack(Player));

		// 7. Defeating Boss Kyle Ren completes the mission cleanly
		Boss->HandleServerDeath();
		TestEqual(TEXT("Defeating Boss transitions to MissionCleared"), GS->GetMorgueMissionPhase(), EProtoMorgueMissionPhase::MissionCleared);
	}

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProtoRPGStoryDialogueFlowTest,
	"Proto_00.Story.RPGDialogueAndBranchingFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProtoRPGStoryDialogueFlowTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("Created test world for RPG story dialogue flow"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	AProtoGameStateBase* GS = TestWorld->SpawnActor<AProtoGameStateBase>();
	TestWorld->SetGameState(GS);
	AProtoBossCharacter* Boss = TestWorld->SpawnActor<AProtoBossCharacter>(FVector(700.0, 0.0, 225.0), FRotator::ZeroRotator);
	AProtoPlayerCharacter* Player = TestWorld->SpawnActor<AProtoPlayerCharacter>(FVector(0.0, 0.0, 90.0), FRotator::ZeroRotator);
	AProtoPlayerController* PC = TestWorld->SpawnActor<AProtoPlayerController>();
	AProtoStoryNPC* Marcel = TestWorld->SpawnActor<AProtoStoryNPC>(FVector(160.0, 0.0, 0.0), FRotator::ZeroRotator);
	AProtoStoryNPC* Kyle = TestWorld->SpawnActor<AProtoStoryNPC>(FVector(240.0, 0.0, 0.0), FRotator::ZeroRotator);

	if (GS && Boss && Player && PC && Marcel && Kyle)
	{
		Marcel->ConfigureForNpcProfile(FName(TEXT("MARCEL")), EProtoNpcArchetype::HumanOfficer);
		Kyle->ConfigureForNpcProfile(FName(TEXT("KYLE")), EProtoNpcArchetype::KyleSuspect);
		Boss->bEnableEncounterCutscene = false;

		Boss->DispatchBeginPlay();
		Player->DispatchBeginPlay();
		PC->DispatchBeginPlay();
		Marcel->DispatchBeginPlay();
		Kyle->DispatchBeginPlay();
		PC->Possess(Player);

		// 1. Entering RPG dialogue with Marcel activates dialogue state, grants witness flag, and focuses dialogue camera
		TestTrue(TEXT("StartDialogueWithNpc succeeds for Marcel"), PC->StartDialogueWithNpc(Marcel));
		TestTrue(TEXT("Controller enters RPG Dialogue mode"), PC->IsDialogueActive());
		TestTrue(TEXT("Witness interview flag granted"), GS->HasStoryFlag(FName(TEXT("Flag.Interviewed.Marcel"))));
		if (UProtoCameraRigComponent* CamRig = Player->GetCameraRigComponent())
		{
			TestTrue(TEXT("Dialogue camera focus active"), CamRig->IsDialogueCameraActive());
		}

		// 2. Choice [2] (index 1) requires EV-04 (clue index 3) -> MUST be locked before EV-04 is found!
		TestFalse(TEXT("Evidence choice locked before EV-04 collected"), PC->SelectDialogueChoice(1));
		TestFalse(TEXT("Rebuttal flag not granted while locked"), GS->HasStoryFlag(FName(TEXT("Flag.Rebutted.Marcel"))));

		// 3. Collect EV-04 -> Choice [2] unlocks and triggers Marcel's rebuttal!
		GS->RecordClueCollected(3, TEXT("EV-04"), TEXT("Emergency Translator Log"), TEXT("4-species broadcast"), TEXT("Celeste's warning"));
		TestTrue(TEXT("Evidence choice unlocks once EV-04 is collected"), PC->SelectDialogueChoice(1));
		TestTrue(TEXT("Rebuttal flag granted on evidence presentation"), GS->HasStoryFlag(FName(TEXT("Flag.Rebutted.Marcel"))));
		TestEqual(TEXT("Jumped to MARCEL_REBUTTAL node"), PC->GetCurrentDialogueNode().NodeId, FName(TEXT("MARCEL_REBUTTAL")));

		// 4. Ending dialogue restores camera focus cleanly
		PC->EndDialogue();
		TestFalse(TEXT("Dialogue exited cleanly"), PC->IsDialogueActive());
		if (UProtoCameraRigComponent* CamRig = Player->GetCameraRigComponent())
		{
			TestFalse(TEXT("Dialogue camera focus deactivated on exit"), CamRig->IsDialogueCameraActive());
		}

		// 5. Collect remaining clues (0, 1, 2, 4) -> Phase advances to DeductionConfrontation -> Kyle switches to Climax Confrontation!
		GS->RecordClueCollected(0, TEXT("EV-01"), TEXT("Mass Log -84kg"), TEXT("Delta -84kg"), TEXT("Human + rig"));
		GS->RecordClueCollected(1, TEXT("EV-02"), TEXT("Ceiling Mag-Boot"), TEXT("Coolant"), TEXT("Not Belari"));
		GS->RecordClueCollected(2, TEXT("EV-03"), TEXT("45cm Hatch"), TEXT("Fibers"), TEXT("Salvage exit"));
		GS->RecordClueCollected(4, TEXT("EV-05"), TEXT("Star Chart Memo"), TEXT("Do not tell Kyle"), TEXT("Motive"));
		TestEqual(TEXT("Phase reached DeductionConfrontation"), GS->GetMorgueMissionPhase(), EProtoMorgueMissionPhase::DeductionConfrontation);
		TestEqual(TEXT("Story Act reached Act 3"), GS->GetStoryActIndex(), 3);

		// 6. Walk through Kyle Ren's branching RPG Climax Confrontation -> seamlessly launches BossConfrontation!
		TestTrue(TEXT("Kyle Confrontation dialogue starts"), PC->StartDialogueWithNpc(Kyle));
		TestEqual(TEXT("Kyle enters KYLE_CONFRONT_1"), PC->GetCurrentDialogueNode().NodeId, FName(TEXT("KYLE_CONFRONT_1")));
		TestTrue(TEXT("Present EV-04 at Confront 1"), PC->SelectDialogueChoice(0));
		TestEqual(TEXT("Kyle advances to KYLE_CONFRONT_2"), PC->GetCurrentDialogueNode().NodeId, FName(TEXT("KYLE_CONFRONT_2")));
		TestTrue(TEXT("Final Accusation at Confront 2"), PC->SelectDialogueChoice(0));
		TestEqual(TEXT("Kyle reaches KYLE_CONFESSION"), PC->GetCurrentDialogueNode().NodeId, FName(TEXT("KYLE_CONFESSION")));
		TestTrue(TEXT("Engage Boss choice exits dialogue and triggers BossConfrontation"), PC->SelectDialogueChoice(0));
		TestFalse(TEXT("Dialogue closed for boss fight"), PC->IsDialogueActive());
		TestEqual(TEXT("Mission phase transitioned to BossConfrontation"), GS->GetMorgueMissionPhase(), EProtoMorgueMissionPhase::BossConfrontation);
		TestEqual(TEXT("Story Act reached Act 4"), GS->GetStoryActIndex(), 4);
	}

	TestWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

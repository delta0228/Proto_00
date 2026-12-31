# Phase 3 Polish Implementation Plan (Non-Binary Spec — `TASK-003`)

> **Baseline**: `Proto_00` (`UE 5.9`, Option B OVA `45.0° / -52.0° / Arm 2250 cm / TargetOffset (-71,-71,0)`)  
> **ADR Guardrails**: ZERO `WidgetComponent`, ZERO `BehaviorTree`, ZERO `MassEntity`, ZERO `Software Lumen` / `HW RT` / `Motion Blur`.

---

## 1. `NS_DamageNumbers` — Niagara GPU Sprite Emitter Architecture

### 1.1 Niagara System & User Parameters
- **Asset Path**: `/Game/VFX/Combat/NS_DamageNumbers` (`UNiagaraSystem`, GPUComputeSim emitter, **Zero `WidgetComponent`**).
- **Atlas Material**: `M_VFX_DamageDigits_OVA` (Unlit Translucent/Masked 10-column digit SDF/sub-UV sheet `0..9`, crisp 1px dark outline matching Option B OVA cel aesthetic, `ClearRadius` exempt so combat numbers stay legible).
- **Exposed User Parameters**:
  - `User.DamagePositions` (`TArray<FVector>` / Niagara Array DI) — World impact locations (+Z `135 cm` offset above hit capsule).
  - `User.DamageValues` (`TArray<float>`) — Final post-mitigation integer damage (`DamageToES + DamageToHP`).
  - `User.DamageStyleFlags` (`TArray<int32>`) — Bit-packed: bits `0..2` = Damage Type (`0=Phys White, 1=Light Cyan, 2=Cold Ice, 3=Fire Amber, 4=Chaos Violet, 5=Evaded`), bit `3` = `bWasCrit` (`1.45×` scale + golden flash), bit `4` = `bShieldHit` (`ES` cobalt tint).
  - `User.MaxConcurrentNumbers` (`int32 = 64`), `User.LifetimeSec` (`float = 0.85f`), `User.RiseVelocityCmPerSec` (`float = 110.0f`).
- **Frame-Budget EffectType Culling**: Attach `NET_ProtoCombatNumbers` (`UNiagaraEffectType`) with `MaxInstanceCount = 1` (single persistent world-space emitter!) and budget drop when frame time `> 16.6 ms` (drops non-crit sub-15 damage events cleanly).

### 1.2 Runtime Hooks (`ProtoCombat` → `ProtoUI`)
1. **Server (`ProtoCombat` — `UProtoDamageExecution::Execute_Implementation` Stage 8)**:
   - After computing `Result` (`TotalFinalDamage`, `DamageToES`, `bWasCrit`, `bWasEvaded`), pack a lightweight `FProtoDamageNumberEvent` (`FVector_NetQuantize10 WorldPos`, `int32 Amount`, `uint8 StyleFlags`).
   - Route to the instigating player's `AProtoPlayerController::ClientPushDamageNumberEvent(Event)` (Unreliable Client RPC, throttled/batched at 20 Hz max 8 events/packet to prevent net saturation during 50-unit AoE hits).
2. **Client (`ProtoUI` — `UProtoDamageNumberSubsystem` `UWorldSubsystem`)**:
   - Owns the single persistent `UNiagaraComponent` (`NS_DamageNumbers`) per local client world (skipped on dedicated server).
   - Flushes queued `FProtoDamageNumberEvent` batch once per frame into `UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector/Float/Int32` and triggers GPU burst!
3. **Editor Setup Draft**: See [`scripts/ue5_niagara_damage_numbers_draft.py`](../scripts/ue5_niagara_damage_numbers_draft.py).

---

## 2. StateTree Assets (`ST_Enemy_Melee`, `ST_Boss_Warden`)

### 2.1 State Hierarchy (Zero `BehaviorTree`, Zero `MassEntity`)
- **Common Evaluator**: `FProtoSTEvaluator_CombatContext`
  - Reads `AProtoGameStateBase::IsBossIntroCutsceneActive()` & `IsMorgueInvestigationHoldActive()`, locates nearest live `AProtoPlayerCharacter`, writes `TargetActor`, `DistToTargetCm`, `bIsDead`, `bIsCCBlocked`, `bIsBossPhase2`, and updates `SetActorTickInterval(Dist > 2500 ? 0.35f : 0.05f)`.
- **`ST_Enemy_Melee` (`/Game/AI/ST_Enemy_Melee`)**:
  1. `Root`
     - `Dead` (Global Transition: `bIsDead == true` → `Task_StopAndReleaseToken`)
     - `Staggered` (Global Transition: `bIsCCBlocked == true` → `Task_StopAndReleaseToken`, exits when CC clears)
     - `CutsceneOrInvestigationHold` (Global Transition: `bHoldActive == true` → `Task_IdleStandby`)
     - `CombatLoop`
       - `Idle` (`Dist > 1350 cm` → wait)
       - `Chase` (`420 cm < Dist <= 1350 cm` → `Task_ThrottledMoveTo(0.35s / 80cm)`)
       - `OrbitWait` (`Dist <= 420 cm` AND `TokenAcquired == false` → `Task_OrbitPlayer(260..420 cm RVO)` + periodic token check)
       - `Attack` (`TokenAcquired == true` → `Task_RequestCombatToken(Melee, bIsElite)` → `Task_ApproachAndBasicAttack` → `OnExit: ReleaseAttackToken`)
- **`ST_Boss_Warden` (`/Game/AI/ST_Boss_Warden`)**:
  - Inherits `Dead` / `Staggered` / `CutsceneOrInvestigationHold` global transitions (token-exempt: `bIsBoss = true`).
  - `Phase1_Assault` (`bIsBossPhase2 == false`): `Chase (> 396 cm)` ↔ `ExecuteBossPattern (Phase1Attacks pool, 1.0× cooldown)`.
  - `Phase2_Overdrive` (`bIsBossPhase2 == true`): `Chase (> 396 cm)` ↔ `ExecuteBossPattern (Phase2Attacks pool, 0.75× cooldown, Red-Flash Unblockable Slam priority)`.

### 2.2 Non-Breaking Migration from `AProtoEnemyAIController`
- Add `UPROPERTY(VisibleAnywhere) TObjectPtr<UStateTreeAIComponent> StateTreeComponent;` + `UPROPERTY(EditDefaultsOnly) bool bUseStateTreeExecution = false;` on `AProtoEnemyAIController`.
- While `bUseStateTreeExecution == false`, the existing C++ state machine runs identically (preserving 100% of existing 14/14 automation tests); flipping `bUseStateTreeExecution = true` on `BP_ProtoDummySmallEnemy` / `BP_ProtoBossWarden` after authoring `ST_Enemy_Melee` & `ST_Boss_Warden` hands control seamlessly to `StateTreeComponent`!

---

## 3. 2-Player Listen Server 60 FPS Profiling Plan (Phase 3 Done Gate)

### 3.1 Launch & Capture Commands (Windows PowerShell)
```powershell
# 1. Start Listen Server Host (1080p, Unreal Insights trace + live telemetry)
& "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" `
  "C:\Users\delta\.gemini\antigravity\scratch\Proto_00\Proto_00.uproject" `
  "/Game/Maps/L_Phase3_HangarSector?listen" -game -windowed -ResX=1920 -ResY=1080 `
  -trace=default,cpu,gpu,frame,net -NetPktLag=60 -ExecCmds="stat unit; stat gpu; stat rhi"

# 2. Connect 2nd Local Client with synthetic 60 ms latency
& "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" `
  "C:\Users\delta\.gemini\antigravity\scratch\Proto_00\Proto_00.uproject" `
  "127.0.0.1" -game -windowed -ResX=1280 -ResY=720 -NetPktLag=60
```
- **In-Game Stress Procedure (60 seconds)**: Both players engage Boss + 50 hangar drones simultaneously (`LMB` slashes, `RMB` 3D bolts, `Space` dodge rolls, `F1` Telemetry overlay ON, Boss Red-Flash Slam active). Capture CSV (`profilegpu` + `csvprofile start/stop`).

### 3.2 Pass / Fail Sign-Off Matrix
| Metric | Pass Threshold | Measurement Tool |
|---|---|---|
| Average Frame Rate (1080p/1440p) | `>= 60.0 FPS` (`<= 16.6 ms`) | `stat unit` / `F1` Overlay / Insights |
| Worst-Case 50-Unit Brawl Floor | `>= 45.0 FPS` (`<= 22.2 ms`) | CSV Profile 99th percentile |
| Skinning + AI CPU Budget | `< 10.0 ms` | Unreal Insights (`Anim` + `AI` tracks) |
| Triangle Count / Draw Calls | `1.5M–3.0M Tris`, `<= 2,200` Draws | `stat rhi` |
| Translucent Overdraw / VRAM (4K) | `<= 4` layers avg, `<= 6.0 GB` VRAM | `viewmode quadoverdraw`, `r.Streaming.PoolSize` |
| PSO Hitching / Audio Concurrency | `0` shader hitches, max `3` SFX voices, `-8 dB` boss ducking | Packaged build cold run + `stat audio` |

---

## 4. Proposed Minimal Code & Schema Diffs (Before Implementation)

1. **`Source/ProtoAI/ProtoAI.Build.cs`**: Add `"StateTreeModule"`, `"GameplayStateTreeModule"` to `PublicDependencyModuleNames`.
2. **`Source/ProtoAI/Public/ProtoEnemyAIController.h`**: Add `TObjectPtr<UStateTreeAIComponent> StateTreeComponent` and `bool bUseStateTreeExecution = false`.
3. **`Source/ProtoCombat/Public/Combat/ProtoDamageExecution.h` & `ProtoPlayerController.h`**: Add `FProtoDamageNumberEvent` struct + `ClientPushDamageNumberEvent` unreliable RPC (invoked at Stage 8 of `UProtoDamageExecution::Execute_Implementation`).
4. **`Source/ProtoUI/ProtoUI.Build.cs`**: Add `"Niagara"` to `PublicDependencyModuleNames` for `UProtoDamageNumberSubsystem`.
5. **`data/schemas/*.schema.json`**: **Zero breaking changes required** (`validate_ssot.py` 48/48 parity stays green); optional future non-breaking fields: `damage_number_tint` (on `skill_data_asset.schema.json`) and `state_tree_asset_path` (on enemy/boss metadata).

---

## 5. Proposed Execution Order
1. Install `git-lfs` CLI on Windows host (`winget install --id GitHub.GitLFS -e --source winget` + `git lfs install`).
2. Implement `UProtoDamageNumberSubsystem` + `ClientPushDamageNumberEvent` (C++), then run `scripts/ue5_niagara_damage_numbers_draft.py` to create `/Game/VFX/Combat/NS_DamageNumbers`.
3. Implement StateTree C++ Tasks/Evaluator (`ProtoAI`), author `ST_Enemy_Melee` & `ST_Boss_Warden`, flip `bUseStateTreeExecution = true` and verify 14+ automation tests PASS.
4. Execute 2-Player Listen Server 60 FPS Profiling pass and archive Unreal Insights `.utrace` / CSV metrics.

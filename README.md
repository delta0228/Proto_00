# Proto_00 — 쿼터뷰 80~90년대 SF 밀리터리 메카 OVA ARPG (UE 5.9 + Listen Server + GAS)

**Proto_00**은 **Unreal Engine 5.9** · **Listen Server + GAS(Server-Authoritative / Client-Predicted)** 기반의 고정 쿼터뷰(`Pitch -52° / Yaw 45° / FOV 45° / Arm 2250 cm`) 액션 RPG 프로토타입입니다.  
확정 아트 디렉션은 **Option B — 80~90년대 일본 SF 밀리터리 메카 / 스페이스 오페라 OVA 아날로그 애니메이션**(3단 하드 셀 셰이딩 + 1px Sobel 잉크 외곽선, `180 cm` 8.5등신 모빌아머)이며, 모든 기술 제약은 [`docs/RULES.md`](docs/RULES.md) ADR Lock으로 고정되어 있습니다.

- **전체 진행 현황 보고서**: [`docs/PROGRESS.md`](docs/PROGRESS.md)
- **통합 실행 설계서 (Phase 1–3)**: [`docs/EXECUTION_PLAN.md`](docs/EXECUTION_PLAN.md)
- **20초 UE 5.9 실시간 렌더링 데모**: [`docs/media/Proto_00_Demo_20s.mp4`](docs/media/Proto_00_Demo_20s.mp4)

---

## 1. 프로젝트 디렉터리 구조

```text
Proto_00/
├── Proto_00.uproject               # Unreal Engine 5.9 프로젝트 (5개 C++ 모듈 + GAS/EnhancedInput/Python)
├── Config/
│   └── DefaultEngine.ini           # 커스텀 충돌 채널(ECC_GameTraceChannel1~5) 및 ADR 렌더링 락
├── Source/
│   ├── ProtoCore/                  # 공유 타입, GameplayTag, ADR 상수, 카메라 리그, 텔레메트리, 인터페이스
│   ├── ProtoCombat/                # GAS 캐릭터/컨트롤러/무브먼트, 8단계 데미지, 포이즈 CC, 히트박스 SSoT, 보스
│   ├── ProtoAI/                    # 서버 전용 AI 공격 토큰 풀(UCombatTokenSubsystem) & RVO/Significance 제어
│   ├── ProtoWorldGen/              # 16×16 가중 A* + 4회전 안전 ISM 격납고 절차적 던전 생성기
│   └── ProtoUI/                    # WidgetComponent 배제 40슬롯 스크린 투영 체력바 풀, Death Recap, F1 HUD
├── Content/                        # 직렬 UE 5.9 바이너리 에셋 (Blueprints, Data, Input, Maps, Materials/OVA)
├── data/
│   ├── schemas/                    # JSON SSoT 스키마 (hitbox_spec, skill_data_asset, boss_attack_spec)
│   ├── skills/                     # 플레이어 스킬 SSoT JSON (skill_beam_slash.json)
│   ├── bosses/                     # 보스 공격 SSoT JSON (boss_warden_slam.json)
│   └── samples/                    # Phase 1 검증용 샘플 JSON
├── scripts/
│   ├── validate_ssot.py            # JSON↔C++ 48필드 일치, ADR 금지 기술, 카메라/구르기 수학 통합 검증
│   ├── sync_data_json.py           # JSON Schema 검증 → UE 5.9 UDataAsset 자동 반영 + 라운드트립 검증
│   ├── ue5_phase1_setup.py         # Phase 1 OVA 머티리얼, WASD IMC, 블루프린트, L_Phase1_Greybox 자동 조립
│   ├── ue5_phase3_setup.py         # Phase 2B/3 마스터 셰이더, 보스/투사체 BP, L_Phase3_HangarSector 자동 조립
│   ├── ue5_render_demo_20s.py      # UE 5.9 20초(480프레임 @ 24fps) 데모 프레임 렌더러
│   └── build_demo_mp4.py           # 동기화 OVA SFX 합성 및 H.264/AAC MP4 인코더
└── docs/
    ├── MASTER_SPEC.md              # 확정 SSOT 설계서 원문
    ├── RULES.md                    # ADR Lock 확정값 및 금지 기술 목록
    ├── ARCHITECTURE.md             # 5개 모듈 경계 및 데이터 흐름
    ├── EXECUTION_PLAN.md           # Phase 1→2→3 실행 설계서
    ├── PHASE1_TASKS.md             # Phase 1 DoD 체크리스트 (P1-01 ~ P1-10)
    ├── PHASE1_EDITOR_ASSEMBLY.md   # UE 5.9 에디터 조립 절차
    └── PROGRESS.md                 # 전체 진행률·커밋 히스토리·후속 인수 체크리스트
```

---

## 2. 5개 C++ 모듈 역할 요약

의존성은 단방향(`ProtoUI / ProtoWorldGen / ProtoAI → ProtoCombat → ProtoCore`)으로 고정되어 순환 참조를 차단합니다.

| 모듈 | 핵심 책임 및 주요 클래스 | 주요 ADR / 제약 |
|---|---|---|
| **`ProtoCore`** | 공유 `UENUM`/`USTRUCT`(`FProtoHitboxSpec`, `FProtoStatModifier`), `ProtoGameplayTags`, `ProtoADR` 수학 상수, `UProtoCameraRigComponent`, `UProtoTelemetrySubsystem`, `IProtoEquipmentProvider` | `Arm 2250 cm / FOV 45° / TargetOffset (-71,-71,0)`, `MaintainYFOV` |
| **`ProtoCombat`** | `AProtoPlayerState`/`ASC`/`AttributeSet`, `AProtoPlayerCharacter`, `AProtoPlayerController`(3단계 조준·입력버퍼), `UProtoCharacterMovementComponent`(비대칭 구르기), `UProtoDamageExecution`(8단계 수식), `UProtoPoiseComponent`, `UProtoHitboxLibrary`, `AProtoBossCharacter`, `AProtoTelegraphActor`, `AProtoProjectile` | 서버 권위 데미지/포이즈, `State.Combat.Evading [0..0.529]`, 고정 공격 시간 금지 |
| **`ProtoAI`** | `UCombatTokenSubsystem`(근접 4 / 원거리 3 / 정예 2점유 / 보스 면제 / `2.5 s` 타임아웃), `AProtoEnemyAIController`(`260~420 cm` RVO 선회, `2500 cm` 초과 틱 감속) | `BehaviorTree` / `MassEntity` 금지, `NetCullDistance = 3500 cm` |
| **`ProtoWorldGen`** | `AProtoDungeonGenerator` (`16×16` 가중 A* `Entrance→Midpoint→4×4 Boss Super Tile→Exit`, BFS 도달성 검증, 4종 ISM 통합 스폰) | `400×400 cm` 그리드, 음수 스케일 미러링 금지(4회전 안전 ISM) |
| **`ProtoUI`** | `AProtoHUD` (최대 40슬롯 스크린 투영 체력바·보스 포이즈 풀링, 사망 직전 5초 Death Recap, `F1` 6종 텔레메트리 오버레이) | `WidgetComponent` 전면 금지 |

---

## 3. UE 5.9 빌드 · 테스트 · JSON SSoT 자동화 실행 방법

**요구 환경**: Windows 10/11 (Win64), **Unreal Engine 5.9**, Visual Studio 2022 (MSVC C++20), Python 3.10+

### ① C++ 에디터 빌드 (`Proto_00Editor`)
```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" Proto_00Editor Win64 Development "$PWD\Proto_00.uproject" -WaitMutex -FromMsBuild
```

### ② UE 5.9 자동화 테스트 전체 실행 (`11 / 11 PASS`)
```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\Proto_00.uproject" -ExecCmds="Automation RunTests Proto_00; Quit" -nullrhi -unattended -nosplash -stdout -FullStdOutLogOutput
```

### ③ JSON SSoT 검증 및 UE 5.9 `UDataAsset` 원커맨드 반영
```powershell
# 빠른 JSON Schema + ADR 의미 검증
python scripts/sync_data_json.py --validate-only

# 검증 통과 시 /Game/Data/DA_*.uasset 자동 반영 + 1:1 라운드트립 일치 검증
python scripts/sync_data_json.py --sync-ue

# 전체 SSOT(JSON↔C++ 48필드 일치 + 금지 기술 스캔 + 카메라/구르기 수학) 검사
python scripts/validate_ssot.py
```

### ④ UE 5.9 에디터 레벨·에셋 재생성 (선택)
- Phase 1 그레이박스: UE 5.9 `Tools → Execute Python Script` → `scripts/ue5_phase1_setup.py`
- Phase 2B/3 보스 & 50기 격납고 섹터: `scripts/ue5_phase3_setup.py`

---

## 4. Phase 1 DoD 진행률 및 전체 현황

### Phase 1 DoD (`P1-01 ~ P1-10` — **10 / 10 완료, 100%**)

| ID | 항목 | 검증 상태 |
|---|---|---|
| `P1-01` | 5개 C++ 모듈 및 UE 5.9 `Proto_00Editor` 빌드 | 완료 (`ExitCode: 0`) |
| `P1-02` | `DefaultEngine.ini` 충돌 채널 5종 & ADR 렌더링 락 | 완료 (`validate_ssot.py` PASS) |
| `P1-03` | `AProtoPlayerState` GAS `Mixed` + 초기 어트리뷰트 | 완료 |
| `P1-04` | ADR 카메라(`-52°/45°/FOV 45°/Arm 2250 cm`, 21:9 클램프) | 완료 (`Phase1` 테스트 PASS) |
| `P1-05` | 3단계 고저차 조준(`ComputeAimPoint`) & WASD 45° 매핑 | 완료 (`Phase1` 테스트 PASS) |
| `P1-06` | `FProtoInputBuffer (0.20 s)` & Enhanced Input `IMC_ProtoDefault` | 완료 (`Phase1` 테스트 PASS) |
| `P1-07` | 비대칭 회피 구르기(`4.6 m`, `52.9% Evading`) & 질주/강기절 | 완료 (`Phase1` 테스트 PASS) |
| `P1-08` | 벽 투과 SphereTrace(`70 cm`) & `M_Master_OcclusionDither` | 완료 (`L_Phase1_Greybox` 적용) |
| `P1-09` | `F1` 텔레메트리 오버레이 (6종 지표) | 완료 (`ProtoHUD` 통합) |
| `P1-10` | Phase 1 그레이박스 맵 조립 및 검증 캡처 | 완료 (`Phase1_Greybox_52deg.png`) |

### Phase 2 / Phase 3 현황 요약
- **Phase 2A (전투·포이즈·히트박스 SSoT·보스·AI 토큰)**: C++ 구현 + 자동 테스트 **5/5 PASS** + DataAsset/BP 조립 완료
- **Phase 3 (절차적 `16×16` ISM 던전·40슬롯 HUD 풀·마스터 OVA 셰이더·50기 스트레스 맵)**: C++ 구현 + 자동 테스트 **2/2 PASS** (연속 50시드 출구 단절 0회) + `L_Phase3_HangarSector` 조립 완료
- **후속 인수 대기 항목**: Blender 65~85본 공유 리깅/`ABP_ProtoHero` 애니메이션 제작, 오디오 엔진(`MetaSounds` vs `FMOD`) 확정, 2인 Listen Server PIE / 패키징 빌드 60 FPS 실측 튜닝 (상세: [`docs/PROGRESS.md`](docs/PROGRESS.md))

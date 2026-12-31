# Proto_00 개발 진행 현황 보고서 (Progress Report)

> **최종 업데이트**: 2026-12-31  
> **엔진 / 아키텍처**: Unreal Engine 5.9 (`Proto_00Editor`) · Listen Server + GAS (Server-Authoritative / Client-Predicted)  
> **확정 아트 디렉션**: **Option B — 80~90년대 일본 SF 밀리터리 메카 / 스페이스 오페라 OVA 아날로그 애니메이션** (*건담 0083 · 패트레이버 · 마크로스* 톤)

---

## 1. 전체 진행률 요약

| 단계 | 영역 | 코드 / 시스템 | UE 5.9 에셋 / 씬 | 자동 검증 | 상태 |
|---|---|---:|---:|---|---|
| **ADR · SSOT** | 설계서·스키마·카메라/아트 확정 | 100% | 100% | `validate_ssot.py` **6/6 PASS** | 완료 |
| **Phase 1** | 멀티 · GAS · 조작 그레이박스 · OVA 룩뎁 | 100% | 100% (26개 에셋) | UE 5.9 테스트 **4/4 PASS** (`P1-01~10`) | 완료 |
| **Phase 2A** | 전투 수식 · 포이즈 CC · 히트박스 SSoT · 보스 · AI 토큰 | 100% | 100% (DataAsset/BP) | UE 5.9 테스트 **5/5 PASS** | 완료 |
| **Phase 2B** | Blender 공유 리깅(65~85본) · `ABP_ProtoHero` 클립 | 인터페이스/설계 완료 | DCC 제작 대기 | — | 아트 인수 대기 |
| **Phase 3 (코어)** | `16×16` A* 안전 ISM 던전 · 40슬롯 HUD 풀 · 마스터 셰이더 · 50기 스트레스 맵 | 100% | 100% (10개 에셋) | UE 5.9 테스트 **2/2 PASS** (50시드 단절 0회) | 완료 |
| **Phase 3 (마감)** | 2인 Listen Server PIE / 패키징 실측 60 FPS · 오디오 뱅크 | 텔레메트리/설정 준비 | 실측/사운드 제작 대기 | — | 최종 튜닝 대기 |
| **보스 조우 컷신** | `UProtoCutsceneSubsystem` + `LS_BossWarden_Encounter` (6.5s 5컷) | 100% | 100% (`LS_BossWarden_Encounter`) | UE 5.9 테스트 **1/1 PASS** + 멱등성 2회 PASS | 완료 |
| **3D 모르그 통합 미션** | `AProtoClueInteractable` 5종 + `TAB` 수첩/2단계 추리 → `KYLE REN` 보스전 | 100% | 100% (`L_Morgue_Dock07.umap`, LFS) | UE 5.9 테스트 **1/1 PASS** (`14/14` 전체) | 완료 |
| **Phase 3 Polish 설계** | `NS_DamageNumbers` · `StateTree` · 2인 60 FPS 프로파일링 (`TASK-003`) | 설계 100% | [`PHASE3_POLISH_SPEC.md`](PHASE3_POLISH_SPEC.md) | `validate_ssot.py` **8/8 PASS** | 설계 완료 |
| **20초 데모 영상** | UE 5.9 실시간 `gdigrab` (0~6.9s 보스 조우 컷신 → 6.9~20s 실전 전투) | 100% | 100% | 20.00s H.264 실시간 캡처 (후처리 0%) | 완료 |

---

## 2. 확정된 핵심 파라미터 및 기술 제약 (SSOT / ADR)

- **아트 스타일 (Option B 단독 확정)**:
  - 3단 하드 셀 셰이딩 + 1px Sobel Depth/Normal 잉크 외곽선(`M_PP_OVA_AnalogAnime`)
  - 쿨 건메탈-블루 격납고 바닥(평균 명도 `20~35%`), 노랑/검정 해저드 주의 스트라이프(`M_OVA_CautionStripe`), 화이트/코발트/레드 모빌아머 실루엣, 미세 35mm 아날로그 필름 그레인
- **캐릭터 비율 & 고정 쿼터뷰 카메라 ADR**:
  - 캐릭터: **`180 cm` (8~9등신 모빌아머)**, 쿼터뷰 투영 높이 **`10.57%`**
  - 카메라: Perspective, `Pitch = -52.0°`, `Yaw = 45.0°`, `FOV_h = 45.0°` (`FOV_v ≈ 26.23°`), `Arm = 2250 cm`, `TargetOffset = (-71, -71, 0) cm` (하단 15% HUD 세이프존 보정 `+7.55%`), `LagSpeed = 12.0`, `LagMaxDist = 120 cm`, `Maintain Y-Axis FOV` (32:9+ 강제 21:9 레터박스)
- **엄격히 준수된 금지 기술 ADR (`validate_ssot.py` 위반 0건)**:
  - Software Lumen OFF, HW RT OFF, Motion Blur OFF, Auto Exposure Manual 고정(`AEM_MANUAL`), `Bloom ≤ 0.30`, PSO 사전 캐싱 ON
  - `WidgetComponent` / `BehaviorTree` / `MassEntity` / `MotionMatching` 전면 배제

---

## 3. 단계별 완료 상세 내역

### Phase 1 — 멀티 · GAS · 조작 그레이박스 & OVA 룩뎁
- **C++ 구현 (`ProtoCore`, `ProtoCombat`, `ProtoUI`)**:
  - `AProtoPlayerState` (`UProtoAbilitySystemComponent`, `Mixed` 복제, `UProtoAttributeSet`)
  - `AProtoPlayerCharacter` (`38×180 cm` 캡슐, ADR SpringArm/Camera, 벽 투과 SphereTrace `70 cm`)
  - `AProtoPlayerController` (WASD 45° 회전 매핑, `FProtoInputBuffer 0.20 s`, 3단계 고저차 조준 `ComputeAimPoint`, `F1` 텔레메트리)
  - `UProtoCharacterMovementComponent` (`FRootMotionSource_ProtoDodgeRoll`, 구르기 중 `ECC_SmallEnemy = Overlap` + 틱당 수직 외곽 밀어내기 + 종료 전 `40 cm` 방사형 Depenetration)
  - `UGA_ProtoDodgeRoll` (비대칭 커브 `1.65× → 0.35×`, `[0, 0.529]` `State.Combat.Evading`) & `UGA_ProtoSprint` (`0.30 s` 홀드, 피격 시 `3.0 s` `HeavyStun`)
  - UE 5.9 호환 수정: `ProtoTelemetrySubsystem.cpp` (`StreamingMemorySize + NonStreamingMemorySize`) 및 `ProtoCombatGameMode.cpp` (`ProtoHUD` 로드 순서 경고 제거)
- **UE 5.9 직렬 에셋 (`scripts/ue5_phase1_setup.py`, 26개 에셋)**:
  - `MPC_Occlusion`, `M_Master_OcclusionDither` (`140 cm` Bayer 디더), `/Game/Materials/OVA/*` (11종 머티리얼/MI + `M_PP_OVA_AnalogAnime`)
  - `/Game/Input/IMC_ProtoDefault` (WASD + SpaceBar + F1), `BP_ProtoPlayerController`, `BP_ProtoPlayerCharacter`, `BP_ProtoDummySmallEnemy`, `BP_ProtoGameMode`, `/Game/Maps/L_Phase1_Greybox`
- **자동 테스트 (`ProtoPhase1AutomationTests.cpp`)**: **4/4 PASS** (카메라 수학, 구르기 곡선/거리, 3단계 조준, 입력 버퍼)

![Phase 1 Playable Greybox 52deg](media/Phase1_Greybox_52deg.png)

### Phase 2 — 전투 코어 · 포이즈 CC · 히트박스 SSoT · 보스 · 군집 AI
- **전투 엔진 (`ProtoCombat`)**:
  - `UProtoDamageExecution`: 서버 전용 8단계 결정론적 데미지 파이프라인 (`Base×Effectiveness → 단방향 변환 → Inc → More → Evading 0종료 → Crit → Armour/저항 → ES→HP→Poise→Log`)
  - `UProtoPoiseComponent`: LightStun (`0.53 s`), HeavyStun (물리 `1.5×` × 근접 `1.5×`, Primed `40/60/70%`, 종료 직후 임계치 `+500% → 16.5 s` 선형 복귀, `8 s` 미타격 시 초당 `15%` 감쇠), Pin/Freeze/Electrocute (`13/14/15 s`, 보스 최대 3회), Flammability (`4 s`)
  - `UProtoHitboxLibrary`: `Circle / Cone / LineBox / DonutRing` 단일 진실 원천 판정 + `proto.DebugHitbox 1`
  - `UGA_ProtoPrimaryAttack` (공속 스케일링 3단계, Windup 완료 시 마나 정산), `UDA_ProtoTestLoadout` (`IProtoEquipmentProvider` Stub), `AProtoProjectile` (3D `GravityScale = 0.35`), `AProtoBossCharacter` (`HP ≤ 50%` 2페이즈 전이 + 파괴 파츠 분리), `AProtoTelegraphActor`, 플레이어 `5 s` Death Recap 및 자동 리스폰
- **군집 AI (`ProtoAI`)**:
  - `UCombatTokenSubsystem` (근접 4 / 원거리 3 / 정예 2점유 / 보스 면제 / `2.5 s` 타임아웃)
  - `AProtoEnemyAIController` (`260~420 cm` RVO 궤도 선회 + 반경 `2500 cm` 초과 Significance 틱 감속)
- **자동 테스트 (`ProtoPhase2AutomationTests.cpp`, `ProtoAIAutomationTests.cpp`)**: **5/5 PASS**

### Phase 3 — `16×16` 절차적 던전 · 40슬롯 HUD 풀링 · OVA 마스터 셰이더 · 50기 스트레스 맵
- **절차적 던전 (`ProtoWorldGen`)**:
  - `AProtoDungeonGenerator`: `16×16` 가중 A* (`Entrance → Midpoint → 4×4 Boss Super Tile → Exit`), BFS 도달성 검증, 음수 스케일 없는 **4회전(`0/90/180/270°`) 안전 ISM** (`FloorISM`, `BulkheadWallISM`, `CautionTrimISM`, `SouthRailISM`)
- **HUD 풀링 (`ProtoUI`)**:
  - `AProtoHUD`: `WidgetComponent` 전면 배제, **최대 40슬롯 스크린 투영 체력바 풀**(보스 크림슨 + Primed 앰버 포이즈 게이지) + `5 s` Death Recap + `F1` 텔레메트리
- **UE 5.9 직렬 에셋 (`scripts/ue5_phase3_setup.py`, 10개 에셋)**:
  - `M_Master_Env`, `M_Master_Char`, `M_Master_ClearRadiusEffect` (`300 cm` Clear Radius → 불투명도 `0.30`)
  - `DA_Skill_BeamSlash`, `DA_Boss_WardenSlam`, `DA_TestLoadout_OVA`
  - `BP_ProtoBossWarden` (`450 cm` 중장갑 메카 보스), `BP_ProtoProjectile`, `BP_ProtoTelegraphActor`
  - `/Game/Maps/L_Phase3_HangarSector` (Seed `1991` 절차 생성 격납고 + `16×16 m` 보스 아레나 + 보스 1기 + 스트레스 드론 50기)
- **자동 테스트 (`ProtoPhase3AutomationTests.cpp`, `ProtoUIAutomationTests.cpp`)**: **2/2 PASS** (**연속 50개 시드 `1001..1050` 출구 단절 0회**, HUD 40슬롯 상한 검증)

![Phase 3 Hangar Sector 52deg](media/Phase3_HangarSector_52deg.png)

---

## 4. 20초 UE 5.9 실시간 게임플레이 + 보스 조우 컷신 녹화 영상 (후처리 합성 없음)

- **영상 파일**: [`docs/media/Proto_00_Demo_20s.mp4`](media/Proto_00_Demo_20s.mp4) (`1280×720`, `~30 fps`, `20.00 s`, H.264, `4.74 MB`)
  > **제작 방식 명시 (100% 실시간 실행·무후처리)**: 실제 UE 5.9 Listen Server 게임 창(`/Game/Maps/L_Phase3_HangarSector?listen -game`)을 띄워 `0.0~6.9s` 구간에는 인게임 `UProtoCutsceneSubsystem`이 `/Game/Cinematics/LS_BossWarden_Encounter` 5컷 시퀀스(단일 `2.39:1` Canvas 레터박스 + OVA 보스 타이틀 플레이트 + AI 동결/무적 게이트)를 실시간 재생하고, `6.9s` 시점에 `SetViewTargetWithBlend(0.45s, VTBlend_Cubic)`로 고정 `-52°` 쿼터뷰로 매끄럽게 전환된 뒤 `6.9~20.0s` 동안 실시간 반응형 OS 입력 봇([`scripts/live_bot_record_20s.py`](../scripts/live_bot_record_20s.py))이 실제 Windows `SendInput`으로 전투를 수행하는 화면을 FFmpeg `gdigrab`으로 후처리 합성 없이 그대로 20초 녹화했습니다.
- **재현 명령어**:
  ```powershell
  python scripts/live_bot_record_20s.py
  ```
- **녹화된 실제 인게임 흐름 (20초 중 실측)**:
  - `0.0~6.9s`: 보스 조우 컷신 5컷(`C1 30mm OTS` → `C2 24mm Low-Angle` → `C3 85mm Mono-Eye Silence Beat` → `C4 26mm Standoff + HEAVY MOBILE UNIT // MECHA WARDEN 타이틀` → `C5 43.46mm Quarter-View Match Pull-Back`)
  - `6.9~20.0s`: 실시간 OS 입력(비대칭 구르기 `10회`, 빔 사벨 `25회`, 3D 빔 볼트 `21회`), 보스 자율 `! UNBLOCKABLE RED-FLASH SLAM !` 텔레그래프 전개 및 회피, `UGE_ProtoDamage` ES→HP 감소 및 40슬롯 인게임 체력바 풀링

---

## 5. 빌드 및 자동 검증 요약

| 검증 항목 | 결과 | 비고 |
|---|---|---|
| `Proto_00Editor` UE 5.9 Win64 빌드 | **PASS (`ExitCode: 0`)** | 5개 C++ 모듈 에러/경고 0건 |
| UE 5.9 Automation Suite (`Proto_00`) | **14 / 14 PASS** | Phase 1 (4) + Phase 2 (6) + Phase 3 (2) + Cinematics (1) + Morgue 3D Integration (1) |
| `scripts/validate_ssot.py` | **8 / 8 PASS** | JSON 4종 자동 검증, JSON↔C++ 48/48 필드 일치, ADR 위반 0건 |

---

## 6. 주요 커밋 히스토리 (`origin/main`)

| 커밋 | 계층 | 주요 내용 |
|---|---|---|
| `4f1adea` | 텍스트 | Phase 1 C++ 모듈 뼈대, 설정, SSOT 검증기, 초기 에디터 셋업 스크립트 |
| `8d7b222` | 텍스트 | 통합 실행 설계서(`docs/EXECUTION_PLAN.md`), Option B OVA 아트/카메라 ADR, UE 5.9 빌드 수정 |
| `adb7776` | 바이너리 | Phase 1 UE 5.9 직렬 에셋 26종 (`BPs`, `IMC_ProtoDefault`, `OcclusionDither`, `OVA` 셰이더, `L_Phase1_Greybox`) |
| `e5ba333` | 텍스트 | Phase 1 UE 5.9 자동 테스트 4종(`4/4 PASS`) 및 `PHASE1_TASKS.md` 전체 완료 처리 |
| `44bbd20` | 텍스트 | Phase 2 8단계 데미지·포이즈 CC·히트박스 SSoT·스킬·보스·AI 토큰 및 자동 테스트 5종(`9/9 PASS`) |
| `6bf637d` | 텍스트 | Phase 3 `16×16` A* 안전 ISM 생성기, 40슬롯 HUD 풀 + Death Recap, 자동 테스트 2종(`11/11 PASS`), `ue5_phase3_setup.py` |
| `c3617c7` | 바이너리 | Phase 2B/3 UE 5.9 직렬 에셋 10종 (`BP_ProtoBossWarden`, 마스터 OVA 셰이더, DataAssets, `L_Phase3_HangarSector`) |

---

## 7. 남은 후속 작업 (Next Steps / 인수 체크리스트)

- [ ] **Phase 2B (아트/리깅)**: Blender `65~85` 본 공유 휴머노이드/메카 리깅(소켓 6+4종) FBX 익스포트 및 `ABP_ProtoHero` 상·하체 분리(`spine_01` ±60~75° 클램프 + Orientation/Stride Warping) 애니메이션 클립 제작
- [ ] **오디오 파이프라인 확정**: `MetaSounds`(UE5 내장) vs `FMOD` 최종 결정 후 Sound Concurrency 3개 상한 및 보스 붉은 섬광 `-8 dB` Sidechain Ducking 에셋 연결
- [ ] **2인 Listen Server PIE 실플레이 검증**: `PktLag = 60 ms` 환경에서 호스트·클라이언트 구르기/질주/투사체 동기화 및 벽 끼임 0회 체감 확인
- [ ] **패키징 빌드 60 FPS 스트레스 실측**: `L_Phase3_HangarSector` 50기 난전 + Niagara GPU VFX 10종 기준 평균 60 FPS(최소 45 FPS+), VRAM 6.0 GB 이하, PSO 프리캐시 히치 0건 최종 계측

# Proto_00 통합 실행 설계서 — Phase 1 → Phase 2 → Phase 3 (`EXECUTION_PLAN.md`)

> **기준 문서**: `docs/MASTER_SPEC.md`, `docs/RULES.md`, `docs/ARCHITECTURE.md` (UE 5.9 + Blender + Listen Server GAS)
> **확정 아트 디렉션 (안 B)**: **공상과학 · 80~90년대 일본 밀리터리 메카 / 스페이스 오페라 OVA 아날로그 애니메이션** (*건담 0083 · 패트레이버 · 마크로스* 계열), **캐릭터 8~9등신 (`180 cm`)**, **줌아웃 망원 쿼터뷰 (`Pitch -52° / Yaw 45° / FOV_h 45° / Arm 2250 cm / TargetOffset (-71,-71,0)`)**

---

## Phase 1: 멀티 · GAS · 조작 그레이박스 (2 ~ 3주)

**단계 목표**: 완성 아트 에셋 없이도 2인 Listen Server 환경에서 고정 쿼터뷰 시야(`10.6%` 8~9등신 스케일), 3단계 고저차 패럴랙스 보정 조준, 비대칭 회피 구르기·질주, 벽 가림 디더 투과가 러버밴딩과 벽 끼임 없이 작동하는 조작 코어를 확정합니다.

### 1.1 프로젝트 뼈대 · 설정 파일 (`Config/DefaultEngine.ini` / `ProtoGameplayTags`)
- **C++ 모듈**: `ProtoCore`, `ProtoCombat`, `ProtoAI`, `ProtoWorldGen`, `ProtoUI`
- **필수 플러그인**: `GameplayAbilities`, `EnhancedInput`, `StateTree`, `GameplayStateTree`, `Niagara`, `SignificanceManager`, (에디터 조립용 `PythonScriptPlugin`, `EditorScriptingUtilities`)
- **커스텀 충돌 채널 (`Config/DefaultEngine.ini`)**:
  - `ECC_GameTraceChannel1` → `ECC_AimGround` (Trace, Ignore 기본, 보행 바닥·경사로·플랫폼만 Block)
  - `ECC_GameTraceChannel2` → `ECC_EnemyTarget` (Trace, Ignore 기본, 적 피격 캡슐만 Block)
  - `ECC_GameTraceChannel3` → `ECC_CameraOcclusion` (Trace, Ignore 기본, 벽·기둥·격벽만 Block)
  - `ECC_GameTraceChannel4` → `ECC_SmallEnemy` (Object, 플레이어 기본 Block / 구르기 중 Overlap)
  - `ECC_GameTraceChannel5` → `ECC_BossHitbox` (Object, 플레이어 Overlap)
- **고정 GameplayTags (`ProtoGameplayTags.h/.cpp`)**:
  - 상태: `State.Combat.DodgeRolling`, `State.Combat.Evading`, `State.Combat.Sprinting`, `State.Combat.HeavyStun`, `State.Combat.LightStun`, `State.Combat.Guarding`
  - 어빌리티/입력: `Ability.Movement.DodgeRoll`, `Ability.Movement.Sprint`, `Ability.Combat.Primary` (Phase 2 확장 시 `State.Cancel.AllowDodge`, `State.Cancel.AllowMove` 추가)
  - 데미지 타입: `Damage.Physical`, `Damage.Lightning`, `Damage.Cold`, `Damage.Fire`, `Damage.Chaos`

### 1.2 핵심 구현 대상 (C++ 클래스 · 블루프린트 · 에셋)

| 클래스 / 에셋 | 구현 명세 및 확정 파라미터 | 네트워크 처리 |
| :--- | :--- | :--- |
| **`AProtoPlayerState`** | `UProtoAbilitySystemComponent` 소유(`ReplicationMode = Mixed`). `UProtoAttributeSet` 초기 어트리뷰트(`HP`, `MaxHP`, `Mana`, `MaxMana`, `Spirit`, `MoveSpeed = 400.0`, `ActionSpeed = 1.0`, `DodgeSpeedBonus`, `DodgeAddDistM`) | 서버 권위 복제(`OnRep_*`), 클라이언트 로컬 예측 |
| **`AProtoPlayerCharacter`** | 캡슐 반경 `38 cm` / 높이 `180 cm` (**8~9등신**). `SpringArm`: `bUsePawnControlRotation = false`, `bInheritPitch/Yaw/Roll = false`, `bDoCollisionTest = false`, `Rotation = (-52°, 45°, 0°)`, **`Arm = 2250 cm`**, **`TargetOffset = (-71, -71, 0) cm`**, `LagSpeed = 12.0`, `LagMaxDist = 120 cm`. `Camera`: **`FOV_h = 45.0°`**, `AspectRatio_MaintainYFOV`, 32:9+ 시 21:9(`2.333:1`) 강제 레터박스 | Local Controller 소유 캐릭터만 카메라·트레이스 활성 |
| **`AProtoPlayerController`** | `IMC_ProtoDefault` WASD (`W=Swizzle +Y`, `S=Swizzle+Negate -Y`, `D=+X`, `A=Negate -X`)를 카메라 `Yaw 45°` 기준 월드 변환. `0.20 s` 입력 버퍼, 3단계 조준 `QueryCurrentAim()`, `F1` 텔레메트리 토글, `ProtoHostListenServer` / `ProtoJoinServer` 세션 콘솔 명령 | 조준 좌표는 로컬 계산 후 `FGameplayAbilityTargetData`로 서버 전달 |
| **`UProtoCharacterMovementComponent`** | 기본 속도 `400 cm/s`. 커스텀 **`FRootMotionSource_ProtoDodgeRoll`**로 비대칭 속도(`u∈[0,0.35]` `1.65x=660 cm/s` → 선형 감속 → `u∈[0.65,1.0]` `0.35x=140 cm/s`, 적분 `460 cm`) 직접 평가. 구르기 중 `ECC_SmallEnemy`만 `Overlap` 전환(`WorldStatic 38 cm` Block 유지), **서버 권위** `250 cm/s` 수직 외곽 밀어내기 + 종료 직전 `40 cm` 방사형 Depenetration 후 Block 복원 | `FSavedMove_Proto` + Root Motion Source 서버 보정 |
| **`UGA_ProtoDodgeRoll` & `UGA_ProtoSprint`** | 기본 `D = 4.6 m`, `T = 1.15 s` (Phase 2 스탯 확장: $D = \frac{\lfloor(4.6+A)\sqrt{M}\cdot 10\rfloor}{10}$, $T = \frac{1.15}{\sqrt{M\cdot R}\cdot S}$). 정규화 구간 `[0.000, 0.529]`에 `State.Combat.Evading` 부여. `Space` `0.30 s` 홀드 시 `Sprint` 전이(`600 cm/s`), 질주 중 피격 시 `3.0 s HeavyStun` | `LocalPredicted` 실행, 태그·피격 강기절은 서버 확정 |
| **`MPC_Occlusion` & `M_Master_OcclusionDither`** | `0.05 s` 주기로 카메라→가슴 `SphereTrace`(반경 `70 cm`, `ECC_CameraOcclusion`) 실행. `M_Master_OcclusionDither` (`Masked`, `SphereMask 140 cm` + `DitherTemporalAA` → `Opacity Mask`)를 `Occlusion_TestWall`에 적용, 남쪽 외벽 `150 cm` 분리 난간 유지 | Local Client 전용 시각 처리 |
| **Phase 1 직렬 에셋 (`/Game/`)** | `BP_ProtoPlayerController`, `BP_ProtoPlayerCharacter`, `BP_ProtoDummySmallEnemy`, `BP_ProtoGameMode`, `IMC_ProtoDefault`, `IA_*`, `M_Master_OcclusionDither`, `M_PP_OVA_AnalogAnime`, `L_Phase1_Greybox` | 단일 오너 직렬 조립 |

### 1.3 3단계 고저차 조준 규칙
1. **`CursorPlane` 1순위 (`ECC_EnemyTarget`)**: 명중 시 `(X_hit, Y_hit, Z_enemy + 115 cm)`
2. **2순위 (`ECC_AimGround`, `GroundPlane` 1순위)**: `GroundPlane`은 `P_ground` 그대로, `CursorPlane`은 `Clamp(Z_ground + 115, Z_char - 250, Z_char + 250)`
3. **3순위 폴백**: 카메라 광선과 캐릭터 가슴 수평면 `Z_aim = Z_char + 115 cm` 교차점

### 1.4 Phase 1 검증 게이트 (Done Criteria)
테스트 환경: `L_Phase1_Greybox` (경사로·플랫폼·격벽·남쪽 난간·`M_Master_OcclusionDither` 엄폐벽·`BP_ProtoDummySmallEnemy` 3~5기), PIE 2인 Listen Server + `PktLag = 60 ms`.

| 검증 항목 | 통과 기준 (Pass Condition) |
| :--- | :--- |
| **카메라 · 8~9등신 비율** | 1080p에서 `180 cm` 8.5등신 캐릭터가 **~114 px (`10.6%`)**, 하단 15% HUD 기준선 위 가용 화면 정중앙(`TargetOffset (-71,-71,0)`) 정렬. 32:9 창 조절 시 21:9 블랙 바 정상 출력 |
| **3단계 조준 정확도** | `proto.DebugAim 1` 기준 평지·경사로·더미 위 조준 시 높은 기둥을 스쳐도 하늘로 튀지 않고 100% 커서 중심 통과 |
| **구르기 물리 · 속도 균형** | 구르기 10회 연속 이동 시간과 일반 걷기 동일 거리 오차 3% 이내, 더미 통과 후 벽 끼임·맵 이탈 0회 |
| **52.9% 회피 & 질주 페널티** | 구르기 초반 `0.608 s` 이내 `Strike`/`Projectile` 회피, `GroundAoE` 피격. `0.30 s` 홀드 질주 중 피격 시 즉시 `3.0 s HeavyStun` |
| **2인 멀티 동기화 & 접속** | `ProtoHostListenServer` / `ProtoJoinServer` 및 PIE 2인에서 구르기·질주 시 러버밴딩 없음, `F1` 텔레메트리 6개 지표 실시간 갱신 |

---

## Phase 2: 전투 계약 · 리깅 · AI 토큰 · 보스 1종 (분할 실행 권장: 2A + 2B)

> **일정 리스크 대응**: 애니메이션 70~108클립 제작과 전투/AI C++ 구현이 3~4주에 몰리지 않도록 **2A(전투·AI 코어 + MVP 20~25클립)**와 **2B(보스 2페이즈·파괴 파츠 + 풀 클립)**로 게이트를 분리합니다.

### 2.1 Blender → UE5 공유 리깅 & 8~9등신 메카/아머 상·하체 분리 AnimGraph
- **Blender 규격**: Metric `0.01` (cm) / `Apply Scalings = FBX All`, `Armature` 고정, DirectX `-Y` Normal.
- **공유 본(65~85본)**: `root` → `pelvis` → `spine_01..03` → `neck_01` → `head`, 좌/우 사지, `ik_foot_l/r`, `ik_hand_l/r`.
  - **8~9등신 하드서피스 체크**: 어깨 장갑·스커트·무릎 파츠 강체 웨이트(1.0) 분리, `SetLeaderPoseComponent` + UV 마스크 절단.
- **소켓 표준**: `socket_weapon_r/l`, `socket_back_weapon`, `socket_vfx_chest/head`, `socket_ground_aura`, 보스 전용 `socket_weakpoint_01`, `socket_vfx_breath`, `socket_slam_impact`, `socket_phase_core`.
- **`ABP_ProtoHero` 그래프**:
  - 하체: 2D BlendSpace(조준-이동 사잇각 $\theta \in [-180^\circ, 180^\circ]$) + Orientation/Stride Warping.
  - 상체: `Layered Blend Per Bone` (`spine_01`, `Mesh Space Rotation Blend = true`), **상체 회전 ±60~75° 클램프 + 초과 시 하체 Turn-in-Place**로 메카 관절 클리핑 차단.
  - 노티파이: `ANS_HitWindow`, `ANS_CancelWindow`, `AN_AudioFootstep`, `AN_AudioSwing`.
- **클립 분할**:
  - **Phase 2A MVP**: 플레이어 12~15클립 + 일반 드론 5~6클립 + 보스 8~10클립 (총 25~31클립으로 전투 루프 조기 검증)
  - **Phase 2B 풀셋**: 플레이어 32~47 + 일반 8~12 + 정예 10~14 + 보스 20~35클립 완성

### 2.2 전투 엔진 코어 (`ProtoCombat`) & 네트워크 투사체 · 사망/리스폰
- **`UProtoDamageExecution`**: 서버 전용 8단계 고정 파이프라인 (`Base+Flat → Conversion(Phys→Light→Cold→Fire→Chaos) → Increased → More → Evading(Strike/Proj=0) → Crit(0.05~1.0, 2.0x) → Armour A/(A+10D) max 0.90 & Resist 75%/max 90% → ES→HP→Poise→OnDamageApplied`).
- **`UProtoPoiseComponent`**: Light Stun(`0.53 s`), Heavy Stun(`2.25x`, Primed 40/60/70%, 일반 `2 s`/보스 `6 s`/플레이어 `3 s`, `+500%/16.5 s` 복귀, `8 s` 미타격 시 `15%/s` 감쇠), Pin/Freeze/Electrocute(`13/14/15 s`, 보스 최대 3회 소비), Flammability(`4 s` 누적).
- **스킬 3단계 & 장비 Stub**: 공속 스케일링($T = \frac{T_{\text{weapon}} + T_{\text{added}}}{\text{Speed}}$), 캔슬 우선순위(`HeavyStun > DodgeRoll > Guard/Parry > Combo > Move`), Windup 완료 시 마나 정산, Hitstop `0.03/0.06 s`, 카메라 쉐이크 `≤ 8 cm`, `IProtoEquipmentProvider` Stub.
- **네트워크 투사체 & 사망/리스폰**: 서버 권위 투사체 판정(`ProjectileMovement` + 3D `BlockAllDynamic`) + 클라이언트 예측 비주얼 스폰, `proto.DebugHitbox 1` 디버그 시각화, 플레이어 사망 → 5초 Death Recap → 체크포인트 리스폰 루프.
- **오디오 엔진 결정 게이트 (Phase 2A 시작 시 확정)**: **UE5 내장 MetaSounds** (외부 의존성 없음, 빠른 패키징) vs **FMOD Studio** (샘플 JSON `event:/...` 호환) 중 단일 스택 잠금. 두 경우 모두 `Sound Concurrency = 3` (`Stop Quietest`) + 보스 Unblockable `-8 dB` Sidechain Ducking 강제.

### 2.3 군집 AI (`ProtoAI`) & 단일 진실 원천 보스
- **`UCombatTokenSubsystem` (Server Only)**: 근접 4 / 원거리 3 토큰(정예 2슬롯, 보스 면제), `260~420 cm` RVO 궤도 선회, `2.5 s` 타임아웃 회수.
- **UE5 StateTree**: `Idle → Chase → OrbitWait → Attack → Staggered → Dead` (보스 HP 50% 이하 파괴 파츠 분리 + 2페이즈 패턴).
- **`UDA_BossAttackSpec` & `FProtoHitboxSpec`**: `UProtoHitboxLibrary::EvaluateHitbox` 4종(`Circle`, `Cone`, `LineBox`, `DonutRing`)을 서버 판정과 텔레그래프 데칼/Niagara에 1:1 단일 주입.

### 2.4 Phase 2 검증 게이트
- WASD 상·하체 분리 ±2° 유지 및 메카 관절 클리핑 0건
- 공속 +50% 장비 주입 시 Windup/Recovery `1/1.5` 정확 단축, 캔슬 시 마나 미차감
- Automation Test 8단계 데미지 오차 `< 0.01%`, 보스 강기절 `+500% / 16.5 s` 복귀 검증
- 텔레그래프 경계선 안쪽 `5 cm` 100% 피격 / 바깥쪽 `5 cm` 100% 미피격 (오차 `0 cm`)
- 일반 10기 어그로 시 동시 근접 공격 `≤ 4기`, 나머지 궤도 선회

---

## Phase 3: SF 격납고 환경 모듈 · OVA 가독성 · 60 FPS 스트레스 (2 ~ 3주)

### 3.1 `400 × 400 cm` 군용 격납고 모듈 & 절차적 섹터 생성 (`ProtoWorldGen`)
- **아트 모듈 규격 (안 B — 궤도 격납고/군용 섹터 타일셋)**:
  - `400 × 400 cm` 건메탈-블루 강판 바닥 3종(기본/그레이팅/패널 손상) + `25 cm` 하단 스커트.
  - `50 cm` 외곽 돌출 강화 격벽(직선 2종, 내각, 외각, 블래스트 도어/게이트) + 황/흑 경고 스트라이프 + `150 cm` 남쪽 데크 난간 + 경사로/캣워크 + 매끄러운 `UCX_` 콜리전.
  - 2K 타일링 + 2K 트림시트(`5.12 ~ 10.24 px/cm`), `LOD0(0.12+) / LOD1(0.05~0.12) / LOD2(<0.05)`.
- **`AProtoDungeonGenerator` (UE 5.9 안전 규칙 반영)**:
  - `16 × 16` 격자 A* 가중 최단경로 (`Entrance → Midpoint → Boss → Exit`, 단절 0%).
  - **ISM 4회전 안전 규칙**: `UInstancedStaticMeshComponent`에는 **0° / 90° / 180° / 270° 양수 스케일 회전만 사용**(음수 스케일 반전 금지 — 노멀/Chaos 콜리전 깨짐 방지). 비대칭 미러 타일은 별도 스태틱 메쉬 에셋으로 등록.
  - 보스 아레나(`16 × 16 m ~ 24 × 24 m`)는 수제작 Level Instance (`Super Tile`) 통째 삽입.

### 3.2 안 B OVA 조명 · 마스터 머티리얼 · 가독성 4계층 (UE 5.9 보완)
- **고정 조명 & 포스트프로세스**:
  - `DirectionalLight` 1개(하드 키 그림자 ON) + `SkyLight`(큐브맵 기반 쿨 스틸 앰비언트) + 로컬 `PointLight`(동적 그림자 OFF).
  - **UE 5.9 SSGI 대응**: UE 5.8+에서 SSGI가 Deprecated이므로, 안 B 3단 하드 셀 룩에서는 **Dynamic GI OFF (`0`) + 큐브맵 `SkyLight` + GTAO** 전환을 공식 권장(성능 향상 + 셀 면 정리). Software Lumen · HW RT · Motion Blur 영구 OFF.
  - `ADR_PostProcessVolume`: 수동 노출(`AEM_MANUAL`, `AutoExposureApplyPhysicalCameraExposure = False`, `Bias = 0.0`), `Bloom ≤ 0.30` (아날로그 미세 할레이션), **`M_PP_OVA_AnalogAnime`** (Depth+Normal Sobel 1px 잉크 외곽선 + 3단 셀 계조 + 미세 35mm 필름 그레인).
- **통합 마스터 머티리얼 (`_BC / _N(DirectX -Y) / _ORM / _E / _M`)**:
  - `M_Master_Env`: 건메탈 바닥 명도 **20~35%** 억제. 버텍스 컬러 `R=오일/젖음`, `G=그을음/배기`, `B=장갑 스크래치·패널 마모`, `A=반복 완화`.
  - `M_Master_Char`: 3단 하드 셀 + 림 하이라이트 + 피격 플래시 + 사망 디졸브 + `_M` 마스크(`R=정예 부대 도장`, `G=피탄 그을음`, `B=센서/코어 발광`).
  - `MF_ClearRadius`: `MPC_Occlusion.PlayerWorldPos` 기준 반경 `300 cm` 내 장판·연기 불투명도 `0.30` 감쇠.

### 3.3 50마리 난전 60 FPS 최적화 & 최종 검증 게이트
- **최적화**: `Animation Budget Allocator` + `URO` + `Significance Manager`(`> 2500 cm` 감속) + `NetCullDistance = 3500 cm`, Niagara GPU Simulation + 16.6 ms 초과 시 잔류 파티클 컬링, `UProtoHealthBarPoolWidget`(최대 40슬롯, `WidgetComponent` 금지) + `NS_DamageNumbers`, `r.Streaming.PoolSize` 5~6 GB 이내, PSO 사전 캐싱.
- **최종 Done Gate (패키징 빌드 2인 Listen Server + 50기 난전)**:
  - 1080p/1440p 평균 **60 FPS** (최악 난전 **45 FPS+**), 스키닝·AI CPU **`< 10 ms`**, `M_PP_OVA_AnalogAnime` GPU **`< 0.5 ms`**
  - `1.5~3.0M Tris`, Draw Calls `≤ 2,200`, Overdraw `≤ 3~4겹`, 4K VRAM `≤ 6.0 GB`
  - **8~9등신 `10.6%` 실루엣 + 1px 잉크 외곽선**이 50기 난전·장판 중첩에서도 1초 내 식별 가능 (`Clear Radius 300 cm` 정상 작동)
  - 시드 50회 연속 생성 단절 `0회`, 빛샘 `0회`, 패키징 빌드 첫 진입 셰이더 히치 없음

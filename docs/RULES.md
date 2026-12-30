# UE5 프로젝트 절대 규칙 및 금지사항 (`RULES.md`)

이 문서는 `docs/MASTER_SPEC.md` Section 1(ADR — Single Source Lock) 및 Section 2~4를 강제하는 **절대 준수 규칙**입니다.
모든 수치와 아키텍처 결정은 단일 확정안(SSOT)으로 잠겨 있으며, 사람(PD)의 명시적 ADR 변경 승인 없이 임의 수정할 수 없습니다.

## 1. 엔진 · 좌표계 · 네트워크 확정값 (ADR Lock)
- **엔진 / 좌표계**: Unreal Engine 5 (C++ / BP), **Z-Up**, **+X Forward**, **1 m = 100 cm**, **DirectX (-Y) Normal**, **16:9 수평 FOV_h**.
- **네트워크 구조**: Day 1부터 **Listen Server + GAS 서버 권한(Server-Authoritative) + 클라이언트 예측**.
- **네트워크 복제**: UE5 기본 Relevancy (`NetCullDistance = 3500 cm`) + 거리별 빈도 차등 (확장 시 Iris 전환).
- **성능 예산**: 1080p/1440p **60 FPS 고정** (50마리 난전 최소 45 FPS 이상), 4K 최고 VRAM **5~6 GB 상한**, Draw Calls 1,500~2,200, 1.5~3.0M Tris, 50마리 스키닝 CPU `< 10 ms`, Overdraw **3~4겹 상한**.

## 2. 월드 척도 · 카메라 리그 · 화면 비율
- **플레이어 척도**: 신장 **180 cm** (**8~9등신** 80~90년대 애니 비례, 화면 세로 약 **10.6%** 축소 스케일), 캡슐 반경 **38 cm** (높이 180 cm), 기본 이동 속도 **400 cm/s**.
- **타일 · 아레나 규격**: 기본 타일 **400 × 400 cm**, 외벽 두께 **50 cm 외곽 돌출(Exterior Extrusion)**, 하단 스커트 25 cm, 남쪽 난간 150 cm, 보스(450 cm) **16×16 m 이상** 전용 Super Tile 아레나.
- **고정 카메라 리그**: Perspective, **Pitch = -52.0°**, **Yaw = 45.0°**, **FOV_h = 45.0°** (FOV_v ≈ 26.23°), **Arm = 2250 cm**, **LagSpeed = 12.0**, **LagMaxDist = 120 cm**.
- **화면 비율 · HUD 오프셋**: `Maintain Y-Axis FOV` (21:9 확장, 32:9 이상 21:9 강제 레터박스), 하단 HUD 점유 15%, 캡슐 중심(Z=90 cm) 기준 **`TargetOffset = (-71, -71, 0) cm`**.

## 3. 아트 디렉션 · 조명 · 렌더링 · 가독성 규칙
- **확정 아트스타일**: **공상과학 · 80~90년대 일본 밀리터리 메카 / 스페이스 오페라 OVA 아날로그 애니메이션** (*건담 0083 · 패트레이버 · 마크로스* 계열). 3단 하드 셀 셰이딩 + 날카로운 잉크 패널라인/외곽선 + 쿨 건메탈 격납고/황·흑 경고 마킹 + 미세 35mm 아날로그 필름 그레인.
- **허용 GI/조명**: 고정 방향성 라이트 1개(하드 키 그림자) + `SkyLight` + 로컬 포인트 라이트(동적 그림자 OFF) + **SSGI**.
- **필수 고정/제한**: **Bloom ≤ 0.30** (아날로그 미세 할레이션 포함), **노출(Exposure) 수동 고정**, **PSO 사전 캐싱**.
- **Clear Radius · 바닥 명도**: Clear Radius **300 cm** (알파 0.30), 바닥 명도 **20~35%** (건메탈-블루 강판 기준, `_BC` sRGB min 35~40, 가독성 4계층 유지).
- **Blender → UE5 규격**: Metric 0.01 / FBX All, Armature 고정, Apply All, DirectX -Y Normal, `_BC / _N / _ORM(R=AO, G=Rough, B=Metal) / _E / _M`, 텍셀 밀도 5.12~10.24 px/cm (±20%), `LOD0(0.12+) / LOD1(0.05~0.12) / LOD2(<0.05)`.

## 4. 전투 · 조준 · 회피 · 오디오 절대 규칙
- **3단계 고저차 조준 필수**:
  1. `ECC_EnemyTarget` 가슴(`+115 cm`)
  2. `ECC_AimGround` (`GroundPlane` 그대로, `CursorPlane` `+115 cm` 및 `±250 cm` 클램프)
  3. 수평 평면 `Z_char + 115 cm` 폴백
- **비대칭 Dodge Roll**: 기본 `D = 4.6 m`, `T = 1.15 s`, 평균 `4.0 m/s`. `u ∈ [0, 0.35]` 1.65x(`660 cm/s`) → `(0.35, 0.65)` 선형 감속 → `[0.65, 1.0]` 0.35x(`140 cm/s`). `FRootMotionSource_MoveToForce` 사용. **`52.9%` (`[0.000, 0.529]`)** `Strike`/`Projectile` 회피, `WorldStatic` 38 cm Block 유지, `ECC_SmallEnemy` Overlap + `250 cm/s` 수직 밀어내기 + 종료 직전 40 cm Depenetration.
- **Sprint**: `0.30s` 홀드, `+50%` (`600 cm/s`), 피격 시 `3.0s` HeavyStun.
- **고정 공격 시간 금지**: 스킬 3단계 상태 머신은 공속 스케일링을 적용하고 입력 버퍼 `0.20s`, 캔슬 우선순위(`HeavyStun → DodgeRoll → Guard/Parry → Combo → 이동`)를 따른다.
- **오디오**: `Sound Concurrency` 상한 **3** (`Stop Quietest`), 보스 Unblockable **`-8 dB` Sidechain Ducking**.

## 5. 명시적 제외 · 금지 기술 (Strictly Forbidden)
| 금지 항목 | 확정 대체 스펙 |
| :--- | :--- |
| **Software Lumen / HW RT / Motion Blur** | 고정 Directional Light 1 + SkyLight + 로컬 Point Light(그림자 OFF) + SSGI |
| **Motion Matching** | 2D BlendSpace + Orientation/Stride Warping + Layered Blend Per Bone (`spine_01`) |
| **Behavior Tree (BT) / Mass Entity** | UE5 StateTree + 중앙 `UCombatTokenSubsystem` (근접 4 / 원거리 3) |
| **WidgetComponent (월드 UI)** | 스크린 투영 Slate/UMG 풀링(체력바 최대 40슬롯) + Niagara GPU 스프라이트(데미지 숫자) |
| **고정 공격 시간 하드코딩** | 공속 스케일링 기반 3단계 스킬 상태 머신 (`UProtoSkillDataAsset`) |
| **바닥 `Z=0` 직접 조준 / 선형 구르기** | 3단계 고저차 조준(`+115 cm`) / 비대칭 커브 `FRootMotionSource_MoveToForce` |
| **수동 히트박스–VFX 이중 하드코딩** | `UDA_BossAttackSpec` + `FProtoHitboxSpec` 단일 진실 원천 |
| **`.uasset` / `.umap` 병렬 수정** | 단일 오너 직렬 잠금(1회 1담당) |
| **`docs/MASTER_SPEC.md` 임의 수정 / `--force` 푸시** | ADR 변경 요청 및 사람 승인 후 갱신 |

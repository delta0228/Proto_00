# Phase 1 로컬 UE 5.9 에디터 직렬 조립 및 PIE 검증 가이드

> **역할 분리 (`docs/ARCHITECTURE.md` §4):**
> - **병렬 텍스트 계층 (완료):** `Proto_00.uproject` (UE 5.9), 5개 C++ 모듈(`Source/`), `Config/Default*.ini`, `data/samples/`, `scripts/validate_ssot.py`, `scripts/ue5_phase1_setup.py`
> - **직렬 바이너리 계층 (본 문서 대상):** 로컬 UE 5.9 에디터에서 단일 오너가 C++ 빌드 후 `.uasset`/`.umap` 조립 및 PIE 2인 테스트 수행

---

## 1. UE 5.9 C++ 빌드 (5분)

1. `Proto_00.uproject` 우클릭 → **Generate Visual Studio project files** (또는 Rider로 `.uproject` 직접 열기).
2. `Proto_00Editor` (`Development Editor`) 빌드 후 에디터 실행.
3. **Project Settings → Collision**에서 5개 커스텀 채널(`ECC_AimGround`, `ECC_EnemyTarget`, `ECC_CameraOcclusion`, `ECC_SmallEnemy`, `ECC_BossHitbox`)이 `Config/DefaultEngine.ini`대로 로드되었는지 확인 (`P1-05`).

## 2. 자동 조립 Python 스크립트 실행 (2분)

UE 5.9 에디터 상단 메뉴 **Tools → Execute Python Script**에서 `scripts/ue5_phase1_setup.py`를 실행합니다.
자동 생성 항목:
- `/Game/Materials/Occlusion/MPC_Occlusion` (`PlayerWorldPos`, `CameraWorldPos`)
- `/Game/Input/` (`IA_Move`, `IA_DodgeSprint`, `IA_ToggleTelemetry`, `IMC_ProtoDefault`)
- `/Game/Materials/OVA/` (`M_PP_OVA_AnalogAnime` 포스트프로세스 잉크 외곽선·3단 셀·35mm 필름 그레인, 격납고/기체/경고색 베이스 머티리얼)
- `/Game/Maps/L_Phase1_Greybox` (`400×400 cm` 건메탈 격납고 바닥 4×4, `50 cm` 외곽 돌출 격벽+경고 스트라이프, `150 cm` 남쪽 분리 난간, 경사로, 가림 벽체, `180 cm` 8.5등신 모빌아머 더미 & 드론 3기, ADR 하드 조명·수동 노출·`Bloom 0.25`·`Motion Blur 0`)
- `-52° / 45° / FOV 45° / Arm 2250 cm / TargetOffset(-71,-71,0)` 검증 스크린샷 자동 캡처 (`Saved/Screenshots/Phase1_Greybox_52deg.png`)

## 3. 직렬 수동 마무리 3단계 (`.uasset` 단일 오너)

1. **`IMC_ProtoDefault` WASD 축 바인딩:**
   - `IA_Move`에 `W(+Y Swizzle)`, `S(-Y Swizzle+Negate)`, `D(+X)`, `A(-X Negate)` 매핑 (`ProtoPlayerController::HandleMoveInput`의 `MoveAxis.Y = 화면 상/하`, `MoveAxis.X = 화면 좌/우`와 1:1 일치).
2. **`M_Master_OcclusionDither` 머티리얼 (`P1-08`):**
   - `Blend Mode = Masked`, `MPC_Occlusion.PlayerWorldPos` / `CameraWorldPos` → 카메라-플레이어 선분 거리 계산 → `SphereMask (Radius = 140 cm)` → `DitherTemporalAA` → `Opacity Mask`.
   - `Occlusion_TestWall` 메쉬에 적용하고 `ECC_CameraOcclusion` 응답을 `Block`으로 설정.
3. **Blueprint 조립:**
   - `BP_ProtoPlayerController` (`AProtoPlayerController` 상속): `DefaultMappingContext`, `MoveAction`, `DodgeSprintAction`, `ToggleTelemetryAction` 연결.
   - `BP_ProtoPlayerCharacter` (`AProtoPlayerCharacter` 상속): `180 cm` 마네킹 스켈레탈 메쉬 지정, `CameraRigComponent.OcclusionMPC = MPC_Occlusion` 확인.
   - `BP_ProtoDummySmallEnemy` (`AProtoEnemyCharacter` 상속): `L_Phase1_Greybox`에 3~5기 배치.
   - `BP_ProtoGameMode` (`AProtoCombatGameMode` 상속): 위 BP 클래스 연결 후 `World Settings → GameMode Override` 지정.

## 4. PIE 2인 Listen Server DoD 통과 테스트 (`P1-01` ~ `P1-10`)

- **PIE 설정:** `Number of Players = 2`, `Net Mode = Play As Listen Server`.
- **검증 콘솔 명령어:**
  - `F1`: 텔레메트리 오버레이 토글 (`CPU ms`, `GPU ms`, `VRAM MB`, `Active Enemies`, `Active Particles`, `Ping ms`) (`P1-09`)
  - `proto.DebugAim 1`: 3단계 고저차 조준 디버그 라인 (빨강=적 가슴, 초록=지면+115cm/±250클램프, 노랑=수평 폴백) (`P1-04`)
  - `proto.DebugHudSafeZone 1`: 하단 15% HUD 안전 영역 붉은 가이드 밴드 표시 (`P1-03`)
- **조작 체크:**
  - `Space` 짧게 탭(`< 0.30s`): 비대칭 Dodge Roll (`4.6 m / 1.15 s`), 소형 더미 통과 + `250 cm/s` 밀어내기 + 벽(`WorldStatic 38 cm`) 슬라이딩 (`P1-06`)
  - `Space` 길게 홀드(`>= 0.30s`): Sprint (`600 cm/s`), `NotifyServerDamageTaken` 호출 시 `3.0s HeavyStun` (`P1-07`)

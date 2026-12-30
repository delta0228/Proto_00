# Phase 1 실행 체크리스트 및 통과 게이트 (`PHASE1_TASKS.md`)

**단계**: **Phase 1 — 멀티 · GAS · 조작 그레이박스 (2~3주)**
**기준 문서**: `docs/MASTER_SPEC.md` (Section 1~3, 5), `docs/RULES.md`, `docs/ARCHITECTURE.md`

> 구현 전 반드시 이 체크리스트와 파일 수정 계획(병렬 C++/JSON 영역 vs 직렬 `.uasset`/`.umap` 영역)에 대해 사용자 승인을 받습니다.

## Phase 1 작업 목록 및 완료 기준(DoD)

| ID | 항목 | 작업 영역 | 확정 스펙 (SSOT) | 통과(Done) 검증 게이트 | 상태 |
| :--- | :--- | :--- | :--- | :--- | :---: |
| P1-01 | **Listen Server 2인 세션** | C++ (`ProtoCore`) + 직렬 설정 | Day 1 Listen Server, 서버 권한 + 클라이언트 예측, `NetCullDistance = 3500 cm` | 호스트(Listen Server) + 클라이언트 2인 접속·이동 동기화·지연 보정 확인, `Ping ms` 정상 출력 | [ ] |
| P1-02 | **`PlayerState` 소유 GAS (`Mixed`)** | C++ (`ProtoCombat`) | `AProtoPlayerState` ASC(`Mixed`), `AProtoEnemyCharacter` ASC(`Minimal`), 기본 어트리뷰트·Spirit(`100+장비`) Stub | 2인 세션에서 어빌리티 실행·복제·서버 권한 검증 로그 확인 | [ ] |
| P1-03 | **고정 카메라 리그 & HUD 오프셋** | C++ (`ProtoCore`/`ProtoCombat`) | Pitch **`-52.0°`**, Yaw **`45.0°`**, FOV_h **`45.0°`**, Arm **`2250 cm`**, LagSpeed `12.0`, LagMaxDist `120 cm`, **`TargetOffset = (-71, -71, 0) cm`**, `Maintain Y-Axis FOV` (32:9+ 21:9 레터박스) | 16:9 / 21:9 / 32:9 화면비에서 FOV·레터박스·하단 HUD 15% 여백, 8~9등신 10.6% 스케일 및 캡슐 중심(Z=90 cm) 정렬 검증 | [ ] |
| P1-04 | **3단계 고저차 조준** | C++ (`ProtoCombat`) | 1단계 `ECC_EnemyTarget` 가슴(`+115 cm`) / 2단계 `ECC_AimGround`(`GroundPlane` 그대로, `CursorPlane` `+115 cm` 및 `±250 cm` 클램프) / 3단계 수평 평면 `Z_char+115 cm` 폴백 | 평지·계단·경사·더미 적 대상 3단계 폴백 및 클램프(`±250 cm`)가 디버그 라인으로 일치 검증됨 | [ ] |
| P1-05 | **커스텀 충돌 채널 구성** | Config/C++ (직렬 반영) | `ECC_AimGround`, `ECC_EnemyTarget`, `ECC_CameraOcclusion`(`0.05s`/`70 cm`), `ECC_SmallEnemy`, `ECC_BossHitbox` | DefaultEngine.ini 채널 매핑 완료 및 각 채널 트레이스/오버랩 단위 검증 통과 | [ ] |
| P1-06 | **비대칭 Dodge Roll & 소형 적 밀어내기** | C++ (`UProtoCharacterMovementComponent`) | `D=4.6 m`, `T=1.15 s`, `u∈[0,0.35]` `660 cm/s`→`(0.35,0.65)` 선형 감속→`[0.65,1.0]` `140 cm/s`, `FRootMotionSource_MoveToForce`, **`52.9%`(`[0.000,0.529]`)** `Strike`/`Projectile` 회피, `WorldStatic` 38 cm Block, **`ECC_SmallEnemy` Overlap + `250 cm/s` 수직 밀어내기 + 종료 직전 `40 cm` Depenetration** | 클라이언트 예측 포함 2인 세션에서 구르기 거리·속도 커브·무적 구간·소형 더미 밀어내기/겹침 해소 검증 | [ ] |
| P1-07 | **Sprint (질주)** | C++ (`UProtoCharacterMovementComponent`) | **`0.30s` 홀드**, `+50%`(**`600 cm/s`**), 피격 시 **`3.0s` HeavyStun** | 홀드 판정·속도 전환·피격 시 HeavyStun 전이 확인 | [ ] |
| P1-08 | **벽 디더 투과 (Occlusion)** | C++ + 직렬 Material(`.uasset`) | `MPC_Occlusion`(`PlayerWorldPos`, `CameraWorldPos`), `SphereMask 140 cm` + `DitherTemporalAA`, 남쪽 외벽 난간(`150 cm`) 분리 | `ECC_CameraOcclusion`(`0.05s`/`70 cm`) 감지로 벽 뒤 플레이어 실루엣 즉시 확보 | [ ] |
| P1-09 | **`F1` 텔레메트리 오버레이** | C++ (`ProtoUI`/`ProtoCore`) | `CPU ms`, `GPU ms`, `VRAM MB`, `Active Enemies`, `Active Particles`, `Ping ms` (스크린 투영 UI, `WidgetComponent` 미사용) | `F1` 토글 시 6개 지표 실시간 갱신 확인 | [ ] |
| P1-10 | **그레이박스 테스트 맵** | 직렬 레벨(`.umap`) | 180 cm 8~9등신 마네킹(반경 38 cm), 400×400 cm 격납고 타일, 50 cm 외곽 돌출 격벽, 고저차 경사로, `ECC_SmallEnemy` 드론 더미, 가림 벽체, `M_PP_OVA_AnalogAnime`(잉크 외곽선·3단 셀·필름 그레인), Bloom ≤ 0.30, 수동 노출, Lumen/HW RT/Motion Blur OFF | ADR 조명·OVA 아날로그 룩뎁·치수 검증 완료 및 사람(-52° 시인성·손맛) 검수 통과 | [ ] |

## Phase 1 보고 템플릿
작업 완료 시마다 아래 항목을 표로 보고합니다.
- 변경된 파일 목록 (텍스트 병렬 파일 vs 직렬 `.uasset`/`.umap` 파일)
- 충족한 DoD ID 및 검증 결과(수치/로그)
- ADR 위반 여부 (0건 확인) 및 미결/질문 사항

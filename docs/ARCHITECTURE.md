# UE5 아키텍처 및 하이브리드 개발 원칙 (`ARCHITECTURE.md`)

`docs/MASTER_SPEC.md` Section 2(UE5 소프트웨어 아키텍처 및 모듈 계약)와 병렬/직렬 하이브리드 협업 구조를 정의합니다.

## 1. C++ 모듈 구조 (`Source/`)
| 모듈명 | 핵심 책임 (100% C++ 대상) |
| :--- | :--- |
| **`ProtoCore`** | 공통 타입·데이터 계약(`EProtoHitboxShape`, `EProtoDamageCategory`, `EProtoTargetingPlane`, `FProtoHitboxSpec`, `FProtoStatModifier`, `IProtoEquipmentProvider`), 네트워크 복제 기반, `F1` 텔레메트리 수집 |
| **`ProtoCombat`** | GAS 어빌리티·어트리뷰트·8단계 `ExecCalc`, 커스텀 `UProtoCharacterMovementComponent`(Dodge Roll / Sprint), 3단계 고저차 조준, `UProtoSkillDataAsset`, `UDA_BossAttackSpec`, Poise CC 상태 |
| **`ProtoAI`** | 중앙 `UCombatTokenSubsystem` (Server Only), RVO 선회·슬롯 반납, Significance Manager 감속 + URO 연동 |
| **`ProtoWorldGen`** | 16×16 A* + 8방위 Tile Key + ISM + Super Tile(16~24 m) 조립 규칙, 2D NavMesh + 3D `ProjectileMovement`(중력 0.3~0.5) 지원 |
| **`ProtoUI`** | 스크린 투영 Slate/UMG 풀링(체력바 최대 40슬롯), Niagara GPU 스프라이트 데미지 숫자 연동 (`WidgetComponent` 사용 금지) |

- **Blueprint / 에셋 조립 영역**: `UDataAsset`, `AnimBlueprint`, `Niagara VFX`, `UMG` 레이아웃, `Material` (`M_Master_Env`, `M_PP_OVA_AnalogAnime`, `MPC_Occlusion`), `StateTree`.

## 2. 핵심 클래스 소유권 매트릭스
| 클래스 | 권한 / 존재 위치 | 핵심 역할 및 스펙 |
| :--- | :--- | :--- |
| **`AProtoPlayerController`** | **Local Only** | 입력 수집, 입력 버퍼(0.20s), 3단계 고저차 조준 레이캐스트, `F1` 텔레메트리 토글 |
| **`AProtoPlayerState`** | Replicated (Server Auth) | **ASC 소유 (`Mixed` 복제 모드)**, 어트리뷰트·스탯·Spirit(100+장비) 관리 |
| **`AProtoPlayerCharacter`** | Server Auth + Client Predict | 캡슐 38×180 cm (8~9등신), `UProtoCharacterMovementComponent`(400 cm/s, Dodge Roll, Sprint), 카메라 리그(Pitch -52°, Yaw 45°, FOV_h 45°, Arm 2250 cm, `TargetOffset(-71,-71,0)`) |
| **`AProtoEnemyCharacter`** | Server Auth | **ASC 소유 (`Minimal` 복제 모드)**, `NetCullDistance = 3500 cm`, UE5 StateTree 구동, Significance Manager(>2500 cm 시 0.25~0.50s 감속 + URO) |
| **`UCombatTokenSubsystem`** | **Server Only** | 동시 근접 공격 슬롯 최대 **4개**, 원거리 최대 **3개** 관리 (정예 2슬롯 소모, 보스 면제), 260~420 cm 궤도 RVO 선회, **2.5초 자동 반납** |

## 3. 커스텀 충돌 채널 및 가림 투과(Occlusion)
| 채널명 | 타입 | 용도 및 핵심 파라미터 |
| :--- | :--- | :--- |
| **`ECC_AimGround`** | Trace | 2단계 지면 조준 (`GroundPlane` 그대로, `CursorPlane` `+115 cm` 및 `±250 cm` 클램프) |
| **`ECC_EnemyTarget`** | Trace | 1단계 적 타기팅 조준 (가슴 `+115 cm` 보정) |
| **`ECC_CameraOcclusion`** | Trace | 카메라 차폐 감지 (`0.05s` 주기 / `70 cm` 반경) |
| **`ECC_SmallEnemy`** | Object | Dodge Roll 중 Overlap 전환 + `250 cm/s` 수직 밀어내기 + 종료 직전 `40 cm` Depenetration |
| **`ECC_BossHitbox`** | Object | `UDA_BossAttackSpec` / `FProtoHitboxSpec` 기반 보스 공격 판정 |

- **Occlusion 머티리얼 계약**: `MPC_Occlusion` (`PlayerWorldPos`, `CameraWorldPos`), `SphereMask 140 cm` + `DitherTemporalAA`, 남쪽 외벽 상단/하단 난간(`150 cm`) 분리.
- **Audio & 텔레메트리**: `Sound Concurrency` 상한 3 (`Stop Quietest`), 보스 Unblockable `-8 dB` Sidechain Ducking. `F1` 텔레메트리는 `CPU ms`, `GPU ms`, `VRAM MB`, `Active Enemies`, `Active Particles`, `Ping ms` 출력.

## 4. 하이브리드 병렬 / 직렬 / 사람 검수 구조
| 계층 | 담당 | 대상 | 실행 방식 | 원칙 |
| :--- | :--- | :--- | :--- | :--- |
| **병렬 AI 작업** | 다중 AI 에이전트 | `Source/` C++ 코드, `data/` JSON 스키마·원본 데이터, 자동 검증 스크립트, `docs/` | **병렬 실행** | 파일당 쓰기 오너 1개, SSoT 계약 준수 |
| **직렬 UE5 조립** | 단일 통합 담당 | `.uasset`, `.umap` (`UDataAsset`, `AnimBP`, `Material`, `StateTree`, `UMG`, 레벨) | **직렬 (단일 오너 잠금)** | 바이너리 병합 불가 → 순차 조립만 허용 |
| **사람 최종 검수** | PD / 디렉터 | -52° 80~90년대 SF OVA 셀·윤곽선·가독성(바닥 명도 20~35%, Clear Radius 300 cm, 8~9등신 스케일), 리깅·클리핑(`spine_01`), 타격감·재미 | Phase 게이트 검수 | 수치 자동 검증 외 감각 요소 직접 승인 |

## 5. 3단계 로드맵 통합 게이트
- **Phase 1 (2~3주)**: 멀티 · GAS · 조작 그레이박스 (`docs/PHASE1_TASKS.md`)
- **Phase 2 (3~4주)**: 전투 계약 · 리깅 · 보스 1종 (`ExecCalc` 8단계, Poise CC, `UDA_BossAttackSpec`, 공유 리그 65~85본)
- **Phase 3 (2~3주)**: 환경 모듈 · 가독성 · 60 FPS 스트레스 (`400×400 cm` 타일, `16×16` A*, 50마리 난전 45 FPS+ / 평균 60 FPS, PSO 사전 캐싱)

# Proto_00 쿼터뷰 80~90년대 SF 밀리터리 메카 OVA 아날로그 애니메이션 ARPG 실전 개발 스펙 (SSOT Technical Blueprint)
> 문서 성격: Path of Exile 2(PoE 2) 1.0 전투·조작 벤치마크 구조 위에 **80~90년대 일본 밀리터리 메카 · 스페이스 오페라 OVA 아날로그 애니메이션(건담 0083 · 패트레이버 · 마크로스 계열)** 아트 디렉션을 결합한 단일 진실 원천(SSOT)입니다. UE5 + Blender + Listen Server(GAS) 기준의 단일 확정 스펙과 데이터 계약(Schema)만 명시합니다.

## 1. 확정 아키텍처 의사결정 (ADR — Single Source Lock)
- 엔진 · 좌표계: Unreal Engine 5 (C++ / BP), Z-Up, +X Forward, 1 m = 100 cm, DirectX (-Y) Normal, 16:9 수평 FOV_h
- 네트워크 구조: Day 1부터 Listen Server + GAS 서버 권한(Server-Authoritative) + 클라이언트 예측
- 타깃 성능 예산: 1080p/1440p 60 FPS 고정(50마리 난전 최소 45 FPS 이상), 4K 최고 VRAM 5~6 GB 상한
- 월드 척도(Metric): 플레이어 신장 180 cm, 캡슐 반경 38 cm(높이 180 cm), 기본 이동 속도 400 cm/s
- 타일 · 통로 규격: 기본 타일 400 × 400 cm, 외벽 두께 50 cm 외곽 돌출(Exterior Extrusion), 보스(450 cm) 16×16 m 이상 전용 Super Tile 아레나
- 카메라 리그: Perspective, Pitch = -52.0°, Yaw = 45.0°, FOV_h = 45.0° (FOV_v ≈ 26.23°), Arm = 2250 cm, LagSpeed = 12.0, LagMaxDist = 120 cm (180 cm 캐릭터 화면 세로 약 10.6%, 8~9등신 쿼터뷰 원근 왜곡 억제)
- 화면 비율 · HUD 오프셋: Maintain Y-Axis FOV(21:9 확장, 32:9 이상 21:9 강제 레터박스); 하단 HUD 점유 15%, 캡슐 중심(Z=90 cm) 기준 TargetOffset = (-71, -71, 0) cm
- 아트 · 조명 · 셰이딩: 80~90년대 일본 밀리터리 메카·스페이스 오페라 OVA 아날로그 애니메이션 (캐릭터·기체 3단 하드 셀 + 날카로운 잉크 윤곽선/패널라인 / 배경 건메탈·강판 매트 텍스처 + 황·흑 경고 마킹 / 35mm 필름 그레인). 고정 방향성 라이트 1개(하드 키 그림자) + SkyLight + 로컬 포인트 라이트(동적 그림자 OFF) + SSGI (Software Lumen·HW RT·Motion Blur OFF, Bloom 0.30 이하, 노출 수동 고정)
- 로코모션: 2D BlendSpace + Orientation/Stride Warping + Layered Blend Per Bone (spine_01) (Motion Matching 제외)
- 몬스터 AI · 군집: UE5 StateTree + 중앙 UCombatTokenSubsystem(동시 근접 공격 슬롯 최대 4개, 원거리 3개) (BT·Mass Entity 제외)
- HUD · 데미지 숫자: 스크린 투영 Slate/UMG 풀링(체력바 최대 40슬롯) + Niagara GPU 스프라이트(데미지 숫자) (WidgetComponent 금지)
- 네트워크 복제: UE5 기본 Relevancy (NetCullDistance = 3500 cm) + 거리별 빈도 차등 → 확장 시 Iris 전환
- Proto_00 범위: 조작·전투·멀티 코어 + 보스 1종 + 일반/정예 각 1종 + 4×4 m 궤도 격납고/군용 섹터 1타일셋 (인벤토리·크래프팅·드롭·세이브는 Stub 인터페이스)

## 2. UE5 소프트웨어 아키텍처 및 모듈 계약
- Source/: ProtoCore, ProtoCombat, ProtoAI, ProtoWorldGen, ProtoUI
- 100% C++: GAS 어빌리티·어트리뷰트·ExecCalc, 커스텀 UProtoCharacterMovementComponent, 3단계 고저차 조준, UCombatTokenSubsystem, UI 체력바 풀링, 네트워크 복제
- Blueprint/에셋: UDataAsset, AnimBlueprint, Niagara VFX, UMG 레이아웃, Material, StateTree 조립
- 핵심 클래스: AProtoPlayerController(Local Only), AProtoPlayerState(ASC Mixed), AProtoPlayerCharacter, AProtoEnemyCharacter(ASC Minimal, NetCullDistance 3500 cm), UCombatTokenSubsystem(Server Only)
- 충돌 채널: ECC_AimGround(Trace), ECC_EnemyTarget(Trace), ECC_CameraOcclusion(Trace, 0.05s/70cm), ECC_SmallEnemy(Object), ECC_BossHitbox(Object)
- Occlusion: MPC_Occlusion(PlayerWorldPos, CameraWorldPos), SphereMask 140 cm + DitherTemporalAA, 남쪽 외벽 상단/하단 난간(150 cm) 분리
- AI/군집: 근접 4/원거리 3 토큰(정예 2슬롯, 보스 면제), 260~420 cm 궤도 RVO 선회, 2.5초 자동 반납, Significance Manager 2500 cm 초과 0.25~0.50s 감속+URO
- 오디오: Sound Concurrency 상한 3(Stop Quietest), 보스 Unblockable -8 dB Sidechain Ducking
- F1 텔레메트리: CPU ms, GPU ms, VRAM MB, Active Enemies, Active Particles, Ping ms

## 3. 전투 시스템, 수식 파이프라인 및 데이터 계약 (SSOT)
- 3단계 고저차 조준: 1단계 ECC_EnemyTarget 가슴(+115 cm) / 2단계 ECC_AimGround(GroundPlane 그대로, CursorPlane +115 cm 및 ±250 cm 클램프) / 3단계 수평 평면 Z_char+115 cm 폴백
- Dodge Roll: 기본 D=4.6 m, T=1.15 s, 평균 4.0 m/s. u∈[0,0.35] 1.65x(660 cm/s), (0.35,0.65) 선형 감속, [0.65,1.0] 0.35x(140 cm/s). FRootMotionSource_MoveToForce. 52.9%([0.000,0.529]) Strike/Projectile 회피, WorldStatic 38 cm Block 유지, ECC_SmallEnemy Overlap+250 cm/s 수직 밀어내기+종료 직전 40 cm Depenetration.
- Sprint: 0.30초 홀드, +50%(600 cm/s), 피격 시 3.0s HeavyStun.
- 스킬 3단계: 고정 공격 시간 금지, 입력 버퍼 0.20s, 캔슬 우선순위(HeavyStun→DodgeRoll→Guard/Parry→Combo→이동), Windup 마나 점진 정산, Spirit(100+장비), 무기 스왑 0.0s, Hitstop 0.03s/0.06s, 카메라 쉐이크 0.12~0.25s(진폭≤8 cm).
- 데미지 8단계 ExecCalc: Base+Flat → Conversion(Phys→Light→Cold→Fire→Chaos) → Increased → More → Evading(Strike/Proj=0) → Crit(0.05~1.0, 기본 2.0x) → Armour(A/(A+10D), max 0.90) & 저항(75%/max 90%) → ES→HP→Poise→OnDamageApplied.
- Poise CC: Light Stun(0.53s, 15% 미만 무시), Heavy Stun(물리1.5×근접1.5=2.25x, 일반2.0s/보스6.0s/플레이어3.0s, +500%/16.5s 복귀, 8s 미타격 시 15%/s 감쇠), Primed(40/60/70%), Pin(3.0s/2.0s, 13s 복귀), Freeze/Electrocute(4.0s, 14s/15s, 보스 최대 3회 소비), Flammability(4.0s 누적 0~100%).
- C++ 데이터 계약: EProtoHitboxShape{Circle,Cone,LineBox,DonutRing}, EProtoDamageCategory{Strike,Projectile,GroundAoE,Slam,DoT}, EProtoTargetingPlane{CursorPlane,GroundPlane}, FProtoHitboxSpec, UProtoSkillDataAsset, UDA_BossAttackSpec, FProtoStatModifier, IProtoEquipmentProvider.

## 4. 아트·리깅·환경·최적화
- Blender→UE5: Metric 0.01/FBX All, Armature 고정, Apply All, DirectX -Y Normal, PBR _BC(sRGB, min 35~40)/_N/_ORM(R=AO,G=Rough,B=Metal)/_E/_M, 텍셀 밀도 5.12~10.24 px/cm(±20%), LOD0(0.12+)/LOD1(0.05~0.12)/LOD2(<0.05).
- 가독성 4계층, Clear Radius 300 cm(알파 0.30), 바닥 명도 20~35%(건메탈-블루 강판 대비 화이트·코발트·레드 기체 실루엣 강조), 캐릭터 **8~9등신(8.0~9.0 heads)** 180 cm(슬림한 80~90년대 애니 비례, 과장된 대두 금지, 샤프한 어깨 장갑·무장 실루엣 중심), 공유 리그 65~85본, spine_01 Mesh Space Rotation Blend, SetLeaderPoseComponent+UV 마스크 절단.
- 예산: 플레이어 40~70k Tris(65~85본), 일반 6~15k(30~45본), 정예 15~30k(45~65본), 보스 45~90k(80~130본), 프롭 0.8~3.5k/타일 1.5~6k. 클립: 플레이어 32~47, 일반 8~12, 보스 20~35.
- 모듈: 400×400 cm, 외벽 50 cm 외곽 돌출, 하단 스커트 25 cm, 남쪽 난간 150 cm, M_Master_Env 버텍스(R=오일/젖음,G=그을음/배기,B=장갑 스크래치·패널 마모,A=반복완화), M_PP_OVA_AnalogAnime 포스트프로세스(Depth/Normal Sobel 잉크 외곽선 + 3단 셀 계조 + 미세 35mm 필름 그레인), 16×16 A* + 8방위 Tile Key + ISM + Super Tile(16~24m), 2D NavMesh + 3D ProjectileMovement(중력 0.3~0.5).
- 60 FPS 예산: 1.5~3.0M Tris, 1,500~2,200 Draw Calls, Overdraw 3~4겹, 50마리 스키닝 CPU<10 ms, VRAM 5~6 GB, PSO 사전 캐싱.

## 5. 3단계 로드맵
- Phase 1 (2~3주): 멀티 · GAS · 조작 그레이박스
- Phase 2 (3~4주): 전투 계약 · 리깅 · 보스 1종
- Phase 3 (2~3주): 환경 모듈 · 가독성 · 60 FPS 스트레스

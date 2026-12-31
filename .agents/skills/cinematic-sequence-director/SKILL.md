---
name: cinematic-sequence-director
description: >-
  Directs, designs, implements, and hands off non-interactive real-time cinematic
  sequences (linear cutscenes, boss introductions, chapter openings, seamless
  camera handoffs) in game engines such as Unreal Engine 5.9. Use when the user
  asks to plan, storyboard, script, build runtime cutscene control, create
  Sequencer skeletons, or audit a real-time linear cutscene workflow.
---

# Cinematic Sequence Director

실시간 게임 엔진에서 **비대화식 선형 컷신(Real-Time Linear Cutscene)**을 **1단계(탐색·연출 설계)**와 **2단계(런타임 제어·에디터 자동화·수동 핸드오프)**로 나누어 설계·구현하는 전문 워크플로우 스킬입니다.

### 적용 범위 및 제외 대상 (Scope & Non-Goals)
- **적용 대상:** 보스 등장 인트로, 챕터 오프닝/엔딩, 레벨 이벤트 연출, 게임플레이 ↔ 시퀀스 카메라 핸드오프, 런타임 재생·스킵·상태 복구 래퍼, 에디터 시퀀스 스켈레톤 자동화.
- **제외 대상(별도 시스템으로 분리):** 분기형 대화 선택지(Dialogue Tree), 인터랙티브 QTE 연출, 오프라인 프리렌더 전용 배치 영상 제작(Movie Render Queue 단독 파이프라인).

---

## 1. 작업 모드 및 단계 전환 규칙

- **엔진별 참조 로드:** 대상 엔진이 Unreal Engine 5.9인 경우, 탐색·설계·구현 전에 반드시 [references/ue5-9-sequencer.md](./references/ue5-9-sequencer.md)를 함께 읽어 버전 검증 규칙, 파라미터 매핑, 런타임/에디터 경계 체크리스트를 적용합니다.
- **1단계(읽기 전용 탐색·설계) → 명시적 승인 → 2단계(구현) 하드 게이트:** 사용자가 1단계 설계서를 승인하거나 명시적으로 "바로 2단계 진행"을 지시하기 전에는 소스 코드, 설정 파일, 에셋을 수정하지 않습니다.
- **프로젝트 ADR 우선 원칙:** 프로젝트에 기술 아키텍처 제약(예: `docs/RULES.md`의 `Lumen OFF`, `Motion Blur OFF`, `Manual Exposure`, `WidgetComponent 금지`, 멀티플레이어 서버 권한 등)이 존재하면, 모든 컷신 연출·카메라·라이팅·UI 설계는 프로젝트 ADR을 최우선으로 준수합니다.
- **API 추측 금지:** 엔진 버전별 C++/Python API, 클래스명, 프로퍼티, CVar는 로컬 `.uproject`, `Build.cs`, 엔진 헤더를 직접 확인해 작성하고, 확인하지 못한 항목은 반드시 `[UE 5.9 API 확인 필요]`로 표기합니다.

---

## 2. 영화적 연출 기준 (Cinematic Directing Rules)

모든 1단계 설계서와 2단계 핸드오프 표는 추상적 형용사("웅장하게", "빠르게") 대신 아래 영화 문법과 엔진 수치로 기술합니다.

1. **긴장·감정 비트 구조 (5-Beat Arc)**
   - **도입(Establishing):** 공간 규모와 주체(플레이어/적/환경)의 위치 관계 확립
   - **고조(Escalation):** 렌즈 초점거리 변화·앵글 이동·사운드 레이어 누적으로 긴장감 상승
   - **정적 비트(Silence Beat):** 절정 직전 `0.3s ~ 0.8s` 동안 BGM/배경음을 걷어내거나 컷 리듬을 멈춰 임팩트 대비 극대화
   - **절정(Climax / Reveal):** 보스 실루엣·핵심 위협·결정적 액션 제시
   - **핸드오프(Seamless Handoff):** 마지막 컷의 시선·방향·구도를 실제 게임플레이 카메라와 연속되도록 정렬해 1프레임 튀김 없이 전투로 인계
2. **공간 연속성 (Spatial Continuity)**
   - **180도 진행 방향 축(180-Degree Rule):** 플레이어↔보스(또는 진행 축)의 좌·우 방향성을 컷 전환 중 임의로 뒤집지 않습니다. 축을 넘어야 하면 카메라 이동 컷이나 중립 컷을 사이에 둡니다.
   - **3분할 구도(Rule of Thirds) & 시선 여백(Lead Room):** 피사체 시선 방향과 이동 방향 앞에 여백을 확보합니다.
3. **카메라·렌즈·리듬 규칙**
   - 모든 컷에 **초점거리(mm) + Filmback 기준**, **포커스 방식(`Manual` 거리 / 피사체 추적)**, **이동 동기(레일/크레인/고정/핸드헬드 쉐이크)**, **커브 가감속 의도**를 명시합니다.
   - 노출·색온도·종횡비(레터박스 방식)는 컷마다 출렁이지 않게 전 구간 통일합니다.
4. **오디오 브리지 (J-Cut / L-Cut)**
   - **J-Cut (`-0.5s ~ -1.0s`):** 다음 컷의 핵심 음향(기계 구동음, 경보, 발소리 등)이 시각 컷 전환보다 먼저 진입
   - **L-Cut (`+0.5s ~ +1.0s`):** 이전 컷의 여운·대사·잔향이 다음 컷으로 자연스럽게 이어짐

---

## 3. 1단계: 프로젝트 탐색 및 컷신 설계서 (읽기 전용)

### 3-1. 선행 탐색 (Read-Only Audit)
엔진별 참조 문서([references/ue5-9-sequencer.md](./references/ue5-9-sequencer.md) Section 1)의 체크리스트에 따라 플러그인, 모듈 경계, 입력(IMC/PlayerController), HUD/레터박스, 카메라/포스트프로세스, 오디오, 멀티플레이어 구조, 그리고 프로젝트 ADR 문서를 먼저 확인합니다.

### 3-2. 1단계 필수 산출물 (설계서 템플릿)
탐색 결과를 바탕으로 아래 5개 섹션을 포함한 설계서를 작성하고 사용자 승인을 요청합니다.

1. **시퀀스 개요 및 제약 확인**
   - 시퀀스 ID/경로, 총 길이(초), Display Rate(`24fps`/`30fps`), 종횡비·레터박스 단일화 정책, 프로젝트 ADR 대조 결과
2. **타임코드 기반 샷 리스트 표**
   | Cut | Timecode | Beat | Shot / Lens (Filmback) | Camera Move & Focus | Lighting / Post | Audio (J/L-Cut · Silence) | Gameplay / VFX Event |
   | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
3. **상태 복구 매트릭스 (`Keep State` vs `Restore State`)**
   - 카메라, 플레이어 위치/회전, 보스/NPC 위치/포즈, 라이팅, 포스트프로세스(노출/LUT/DoF), 입력/IMC/커서, HUD/레터박스, 오디오 믹스/덕킹, `Time Dilation` 각각에 대해 **진입 시 변경값**과 **종료/스킵 시 처리(`Keep State` 또는 `Restore State`)**를 표로 고정합니다.
4. **스킵 · 예외 · 멀티플레이어 정책**
   - 스킵 입력 유예(`0.3~0.5s`) 또는 Hold 시간(설정 필드화), 조기 스킵 시 `Stop()` vs `GoToEndAndStop()` 선택 근거
   - 멀티플레이어(Listen/Dedicated Server)인 경우: **트리거 동기화**, **스킵 합의 정책(방장/전원/개별)**, **서버 보스 AI 시작 및 피격 무적 해제 경계**를 반드시 확정합니다.
5. **리스크 및 승인 질문**
   - 미확정 에셋/바인딩·성능(첫 프레임 PSO/스트리밍 히치) 리스크를 요약하고, 2단계 구현 진행 승인을 요청합니다.

---

## 4. 2단계: 런타임 제어 · 에디터 자동화 · 수동 핸드오프

1단계가 승인된 뒤에만 아래 **3종 산출물**을 구현·제출합니다.

### 산출물 ①: 런타임 시퀀스 제어 래퍼
- **스냅샷 기반 상태 전환:** 시퀀스 재생기의 내장 플래그에만 의존하지 않고, 진입 직전 상태(활성 IMC, 입력 모드, 마우스 커서, HUD 가시성, 레터박스, 오디오 덕킹, Time Dilation)를 구조체 스냅샷으로 저장한 뒤 컷신 상태로 전환합니다.
- **단일 멱등 클린업 계약 (Idempotent Cleanup Guard):** 아래 5가지 종료 경로가 모두 **동일한 단일 클린업 함수**를 호출해 어떤 경우에도 입력 잠금·커서·덕킹·타임 스케일이 남지 않게 보장합니다.
  1. 정상 종료 (`OnFinished`)
  2. 사용자 조기 스킵 (`Skip` 입력)
  3. 중복 트리거 차단/교체
  4. 빈 에셋·바인딩 누락·재생 실패
  5. 레벨 언로드 / 액터 파괴 (`EndPlay`)
- **카메라 핸드오프 & 이중 레터박스 방지:** `SetViewTargetWithBlend` 블렌드 시간·곡선은 하드코딩하지 않고 설정 필드로 노출하며, `Keep/Restore State` 순서로 1프레임 튀김을 차단하고, 카메라 `Constrain Aspect Ratio`와 UI 레터박스 중 단 하나만 활성화합니다.
- **모듈 경계 준수:** 에디터 전용 헤더/모듈(`UnrealEd`, `SequencerScripting` 등)은 런타임 `Build.cs`에 절대 포함하지 않습니다.

### 산출물 ②: 멱등 에디터 스켈레톤 자동화 스크립트
- **자동화 범위 제한:** 빈 시퀀스 에셋 생성, Display Rate / Playback Range 설정, 표준 폴더·트랙(Camera Cuts, Audio, Fade, Event, Binding 폴더) 스켈레톤 구성까지만 스크립트로 작성합니다.
- **멱등성 & 경로 분리:** 재실행 시 중복 트랙/바인딩이 생기지 않도록 기존 항목을 조회 후 생성하며, 런타임 패키징 경로와 분리된 에디터 스크립트 경로(`scripts/` 또는 `Content/Python/`)에 배치합니다.

### 산출물 ③: 수동 에디터 작업용 핸드오프 표
스크립트로 대체할 수 없는 아티스트·레벨 디자이너 수동 작업(카메라 블로킹, 3분할 미세 조정, 랙 포커스 키프레임, Curve Editor 탄젠트, 라이팅/볼류메트릭/LUT 룩데브, Niagara/Cloth/접지 보정)을 아래 형식으로 인계합니다.

| Cut | Timecode | Camera Blocking & 3분할 목표 | Focus / Curve Editor 가이드 | Lighting / Lookdev | VFX / Cloth / 접지 점검 |
| :--- | :--- | :--- | :--- | :--- | :--- |

---

## 5. 완료 검증 게이트

2단계 완료 보고 전 반드시 아래 항목을 확인하고 근거(빌드/테스트/체크 결과)를 함께 제출합니다.

1. **엔진 빌드 & 미확인 API 0건:** 런타임/에디터 타깃 빌드가 통과하며, 실제 컴파일된 코드 내에 미검증 `[UE 5.9 API 확인 필요]` 가정이 남지 않았는가?
2. **엔진별 체크리스트 전수 점검:** [references/ue5-9-sequencer.md](./references/ue5-9-sequencer.md) Section 5의 8개 실무 점검 항목(에셋 누락 가드, 모듈 분리, 상태 복구, 1프레임 튀김, 이중 레터박스, 첫 프레임 히치, 연출 기준, 멀티플레이어 동기화)을 모두 검증했는가?
3. **프로젝트 ADR 회귀 없음:** 프로젝트 검증 스크립트(예: `scripts/validate_ssot.py`) 및 기존 자동화 테스트에 위반·회귀가 없는가?

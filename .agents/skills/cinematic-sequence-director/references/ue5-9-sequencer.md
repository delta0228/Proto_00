# Unreal Engine 5.9 Sequencer & Cinematic Reference

대상 스킬: `cinematic-sequence-director`
용도: UE 5.9 프로젝트에서 비대화식 실시간 영화 시퀀스(선형 컷신)를 설계(1단계)하고 구현·핸드오프(2단계)할 때 참고하는 엔진 전용 체크포인트입니다.

> **버전 검증 원칙:** UE 5.9 환경에서 변경·추가·폐기되었을 수 있는 C++/Python API, 클래스명, 프로퍼티, 콘솔 변수(CVar)는 기억으로 가정하지 마세요. 작성 전 반드시 로컬 프로젝트의 `.uproject`, `Build.cs`, 엔진 헤더 또는 에디터 API 문서를 확인하고, 확인되지 않은 항목은 `[UE 5.9 API 확인 필요]`로 표기합니다.

---

## 1. 1단계 프로젝트 선행 탐색 체크리스트

코드나 설계서를 쓰기 전에 워크스페이스에서 아래 항목을 읽기 전용으로 확인합니다.

- **프로젝트·플러그인 구성 (`.uproject` / `*.Build.cs`)**
  - 활성 플러그인 확인: `LevelSequence`, `SequencerScripting`, `PythonScriptPlugin`, `EnhancedInput`, `CommonUI`, `MovieRenderPipeline` 등 실제 사용 목록
  - 빌드 모듈 경계 확인: 런타임 모듈 vs 에디터 전용 모듈(`Editor`, `UncookedOnly` 등) 분리 구조
- **입력 및 플레이어 제어 구조**
  - `PlayerController` 커스텀 클래스, `Enhanced Input` Mapping Context(IMC) 등록·제거 지점
  - 입력 모드 전환 패턴(`GameOnly` / `UIOnly` / `GameAndUI`) 및 기존 일시정지·컷신 잠금 플래그 유무
- **UI / HUD 및 레터박스**
  - UMG `UserWidget` 직접 관리 vs `CommonUI` Activatable Widget 스택 여부
  - 기존 레터박스·페이드(Black Fade)·스킵 UI 위젯 및 Viewport Z-Order 규칙
- **카메라 및 렌더링 세팅**
  - 플레이어 카메라 구조(`PlayerCameraManager`, `SpringArmComponent`, `CameraComponent`, 커스텀 카메라 매니저 등)
  - 글로벌 `PostProcessVolume` 존재 여부, 자동 노출(Auto Exposure)·색온도·LUT·Lumen·Volumetric Fog 프로젝트 기본값
- **오디오 구조**
  - `SoundClass` / `SoundMix` / `Submix` / `MetaSound` 중 실제 사용하는 BGM·SFX 덕킹 및 볼륨 제어 방식
- **네트워크 / 멀티플레이 여부**
  - 싱글플레이 전용인지, 리플리케이션(서버 권한, 컷신 트리거 동기화, 플레이어별 재생/스킵 정책)을 고려해야 하는지 확인
- **기존 시퀀스·데이터 규칙**
  - 기존 `LevelSequence` 에셋 폴더 네이밍, 시퀀스 설정용 `DataAsset`/`DataTable` 사용 여부

---

## 2. 영화적 기법 → UE 시퀀서 파라미터 매핑

설계서(1단계)와 핸드오프 표(2단계) 작성 시 추상적 표현 대신 아래 UE 파라미터 기준으로 수치를 적습니다.

| 영화적 요소 | UE 시퀀서 / 컴포넌트 대응 항목 | 실무 주의사항 |
| :--- | :--- | :--- |
| **렌즈 화각 · 왜곡** | `CineCameraActor` / `CineCameraComponent` → `Current Focal Length`, `Filmback` | 24mm/35mm/50mm/85mm 등 컷별 초점거리 의도를 `Filmback`(센서 크기) 기준과 함께 명시 |
| **피사계 심도 · 랙 포커스** | `Focus Settings` → `Manual Focus Distance`, `Current Aperture`, `Focus Method` | 움직이는 피사체 추적 vs `Manual` 거리 키프레임 전환 시 포커스 튐 방지 |
| **구도 · 앵글 · 무빙** | `Transform Track` + `Camera Rig Rail` / `Camera Rig Crane` | 로우/하이/더치 앵글(Roll)과 이동 궤적을 분리해 수정하기 쉽게 유지 |
| **움직임 가감속** | 시퀀서 Curve Editor (`Cubic`, `Auto`, `Weighted Tangent` 등) | 급출발/급정지가 부자연스러운 경우 Ease-in/out 또는 핸드헬드용 `Camera Shake` 트랙 별도 분리 |
| **조명 · 역광 · 볼류메트릭** | `Light` (Spawnable/Possessable), `DirectionalLight`, `ExponentialHeightFog` (`Volumetric Fog`) | 기존 레벨 라이팅과 충돌하지 않도록 오버라이드 범위·복구 상태(`Restore State`) 명확화 |
| **색채 · 노출 · 후처리** | `PostProcessVolume` (또는 카메라 `Post Process Settings`) — Exposure, Color Grading/LUT, Lens Flare, Film Grain | 컷마다 자동 노출(Auto Exposure)이 출렁이지 않도록 전 구간 노출 기준·색온도 고정 |
| **편집 · 전환 · 리듬** | `Camera Cuts Track`, `Fade Track`, `Audio Track`, `Time Dilation Track`(슬로모션 시) | `Time Dilation` 사용 시 오디오 피치·VFX 속도·스킵 복구 시 타임스케일 원복 확인 |
| **오디오 브리지 (J/L-Cut)** | `Audio Track` 클립 시작/종료 타임코드 오프셋 | 시각 컷 전환 기준 `-0.5s ~ -1.0s`(J-Cut) 또는 `+0.5s ~ +1.0s`(L-Cut) 수치를 표로 고정 |

---

## 3. 2단계 런타임 시퀀스 제어 패턴 및 주의사항

> 아래 클래스·함수·프로퍼티명은 일반적인 UE 5 기준 체크포인트이며, 프로젝트의 **UE 5.9 헤더에서 실제 시그니처를 확인**해 사용합니다. `[UE 5.9 API 확인 필요]`

### 3-1. 재생·종료·스킵 제어 (`ULevelSequencePlayer` / `ALevelSequenceActor`)
- **종료 델리게이트 정리:** `OnFinished`, `OnStop`, `OnPause` 바인딩이 중복 등록되거나 객체 파괴 후 호출되지 않도록 재생 시작 전 정리·종료 시 언바인딩합니다.
- **`Stop()` vs `GoToEndAndStop()` 구분:** 스킵 시 마지막 프레임의 트랜스폼/이벤트 상태를 반영해야 하는지, 즉시 원복해야 하는지에 따라 종료 방식을 명시합니다.
- **`Restore State` vs `Keep State`:** 시퀀서 섹션별 Completion Mode 및 플레이백의 `bRestoreState` 설정은 카메라·라이트·캐릭터 위치 잔류 또는 1프레임 원위치 튀김의 흔한 원인입니다. 특히 보스 등장처럼 컷신 끝 포즈가 그대로 전투 시작으로 이어져야 하는 경우, 어떤 트랙을 `Keep State`로 두고 어떤 트랙(라이팅/포스트 프로세스/FOV 등)을 복구할지 분리합니다.
- **내장 Playback Settings 주의:** `FMovieSceneSequencePlaybackSettings`의 입력 잠금·HUD 숨김 기본 옵션(`bDisableMovementInput`, `bDisableLookInput`, `bHideHud`, `bHidePlayer` 등)은 `Enhanced Input` 또는 커스텀 HUD/CommonUI 구조와 어긋날 수 있습니다. 보통은 시퀀스 재생기 기본 옵션에만 의존하지 말고 **프로젝트 전용 제어 래퍼(스냅샷 저장 → 변경 → 복원)**로 일원화하는 편이 안전합니다. `[UE 5.9 API 확인 필요]`

### 3-2. 입력 잠금 & 스킵 처리
- `Enhanced Input` 사용 시 컷신 진입 직전 활성 `IMC` 및 입력 모드를 스냅샷으로 저장하고, 컷신 전용 `IMC`(스킵 입력만 허용)로 교체하거나 우선순위를 덮어씁니다.
- 오입력을 막기 위한 **스킵 입력 유예(예: 진입 후 0.3~0.5초)** 또는 **Hold-to-skip** 시간은 하드코딩하지 않고 설정 필드로 노출합니다.
- 스킵/정상 종료/레벨 언로드/재생 실패 시 모두 동일한 **멱등 클린업 함수**를 타게 해 마우스 커서, 입력 잠금, 타임 스케일(`Global Time Dilation`)이 남지 않게 합니다.

### 3-3. 카메라 핸드오프 & 이중 레터박스 방지
- 시퀀스 종료 시 `SetViewTargetWithBlend` 등으로 플레이어 카메라에 복귀할 때, 블렌드 시간·곡선(Blend Func / Blend Exp)을 설정값으로 분리합니다. `[UE 5.9 API 확인 필요]`
- **1프레임 튀김 방지:** 마지막 컷이 끝나는 순간 `Camera Cuts`가 먼저 해제되며 이전 위치가 스치듯 보이지 않도록, 핸드오프 시점과 `Restore State` 순서를 맞춥니다.
- **이중 블랙바 방지:** `CineCameraComponent`의 `Constrain Aspect Ratio`(`2.39:1` 등)와 UMG 레터박스 위젯을 동시에 켜면 비율에 따라 검은 띠가 겹치거나 잘림이 생깁니다. 둘 중 한 방식으로 통일하고, 16:9 및 울트라와이드(21:9/32:9) 해상도 대응 정책을 명시합니다.

### 3-4. 오디오 정리 · 프리로딩 · 물리 안정화
- **오디오 잔류 방지:** 컷신 중 적용한 `SoundMix` 덕킹, 루프 앰비언스, 미종료 J-Cut/L-Cut SFX는 스킵 시 반드시 페이드 아웃 또는 해제합니다.
- **첫 프레임 끊김 방지:** 텍스처 스트리밍, 쉐이더 컴파일(PSO), 나이아가라(Niagara), 애니메이션 에셋 로딩으로 초반 프레임이 튈 수 있으므로, 진입 직전 비동기 프리로드 훅이나 짧은 암전(페이드 인) 여유 구간을 둡니다.
- **캐릭터·물리 정합성:** 시퀀스 중 루트 모션/트랜스폼 이동이 끝난 뒤 플레이어·보스 캡슐 위치와 메시가 어긋나지 않는지 확인하고, 천(Cloth)/헤어 시뮬레이션이나 VFX가 첫 프레임에서 튀면 `Warm-up` 구간 또는 물리 리셋(Teleport Physics) 처리를 점검합니다.

### 3-5. 멀티플레이어 시퀀스 추가 점검 (해당 시)
- 컷신은 시각 연출이므로 각 클라이언트에서 로컬 재생하되, **진입 트리거, 보스 AI 활성화 시점, 무적/피격 판정 유예, 스킵 정책(전원 스킵 vs 방장 스킵 vs 개별 스킵)**은 서버 권한 기준으로 설계합니다.
- 컷신 종료 시점이 클라이언트마다 다를 때 캐릭터 위치/상태가 어긋나지 않도록 서버 동기화 경계를 명시합니다.

---

## 4. 에디터 자동화 스크립트 경계 (Python / Editor Utility)

- **자동화 적합 영역** (`PythonScriptPlugin` / `SequencerScripting` 활성화 확인 후 작성 `[UE 5.9 API 확인 필요]`)
  - 빈 `LevelSequence` 에셋 생성 및 `Display Rate`(예: 24fps/30fps), `Playback Range` 초기 설정
  - 표준 트랙/폴더 구조(카메라 컷, 오디오, 페이드, 이벤트, 바인딩 폴더) 스켈레톤 생성
  - 에셋 네이밍·폴더 정리·메타데이터 점검 스크립트
- **에디터 수동 작업 영역 (핸드오프 표로 이관)**
  - `CineCameraActor` 블로킹·3분할 구도 조정·랙 포커스 거리 키프레임
  - Curve Editor 베지어 탄젠트·가감속 리듬 미세 조정
  - 라이팅, Volumetric Fog, LUT/컬러 그레이딩 룩데브, Niagara 타이밍, Cloth/접지 보정
- **스크립트 안전 원칙**
  - 재실행해도 중복 트랙·바인딩이 생기지 않도록 **기존 항목 조회 후 생성(멱등성)**합니다.
  - Undo 가능한 트랜잭션 래퍼 사용을 권장하고, 런타임 패키징 모듈과 완전히 분리된 경로(`Content/Python/` 또는 에디터 전용 모듈)에 둡니다. `[UE 5.9 API 확인 필요]`

---

## 5. UE 5.9 실무 점검 체크리스트

- [ ] **에셋/바인딩 누락 가드:** `LevelSequence` 에셋이 비어 있거나 Spawnable/Possessable 바인딩 액터가 유효하지 않아도 입력 잠금이 영구 잔류하지 않는가?
- [ ] **모듈 분리/패키징:** 에디터 전용 헤더·모듈(`UnrealEd`, `SequencerScripting` 등)이 런타임 타깃 빌드(`Build.cs`)에 섞이지 않았는가?
- [ ] **상태 복구 완벽성:** 정상 종료·조기 스킵·중복 트리거·강제 중단 후 입력 모드, IMC, 커서, HUD, 레터박스, FOV, DoF, 노출, 오디오 덕킹, Time Dilation이 모두 진입 전 상태로 돌아오는가?
- [ ] **카메라·톤 연속성:** `Keep State` / `Restore State` 경계에서 1프레임 튀김이 없는가? 자동 노출·색온도·종횡비가 전 컷에서 일정한가?
- [ ] **이중 레터박스 여부:** `Constrain Aspect Ratio`와 UI 레터박스가 중복 적용되지 않았는가?
- [ ] **첫 프레임 히치:** Standalone / 패키징 빌드(또는 쉐이더 미캐시 상태)에서 컷신 시작 순간 프레임 끊김이 허용 범위 안인가?
- [ ] **연출 기준 충족:** 180도 진행 방향 축, J-Cut/L-Cut 오프셋, 클라이맥스 직전 정적(Silence Beat)이 실제 재생 타이밍과 일치하는가?
- [ ] **멀티플레이 동기화(해당 시):** 클라이언트가 스킵하거나 프레임 드랍이 발생해도 서버 게임플레이 상태(AI 시작, 무적 해제, 위치)가 꼬이지 않는가?

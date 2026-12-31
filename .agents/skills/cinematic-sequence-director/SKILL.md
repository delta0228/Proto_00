---
name: cinematic-sequence-director
description: >-
  Guides the design, runtime playback control, editor automation boundaries, and handoff
  for non-interactive real-time cinematic sequences (linear cutscenes, boss intros, camera
  handoffs) in game engines such as Unreal Engine 5.9. Use when the user asks to plan,
  direct, implement, script, or audit a cutscene or Sequencer workflow.
---

# Cinematic Sequence Director

실시간 게임 엔진에서 비대화식 선형 컷신(보스 등장, 챕터 인트로, 이벤트 시퀀스 등)을 **1단계(탐색·설계)**와 **2단계(런타임 제어·에디터 자동화·핸드오프)**로 분리해 일관되게 설계·구현하는 스킬입니다.

## 1. 작업 모드 및 단계 전환 규칙

- **엔진별 참조 로드:** 대상 엔진이 Unreal Engine 5.9인 경우, 탐색·설계·구현 전에 반드시 [references/ue5-9-sequencer.md](./references/ue5-9-sequencer.md)를 함께 읽어 버전 검증 규칙, 파라미터 매핑, 런타임/에디터 경계 체크리스트를 적용합니다.
- **1단계(설계 우선) → 승인 → 2단계(구현) 원칙:** 코드·에셋을 수정하기 전에 먼저 프로젝트 구조를 읽기 전용으로 탐색하고, 컷별 타임코드·카메라/조명/오디오 파라미터·런타임 상태 복구 설계서를 확정합니다.
- **API 추측 금지:** 엔진 버전별로 변경·폐기될 수 있는 C++/Python 시그니처, 프로퍼티, CVar는 반드시 로컬 프로젝트의 `.uproject`, `Build.cs`, 엔진 헤더를 확인하고, 미확인 항목은 `[UE 5.9 API 확인 필요]`로 남깁니다.

## 2. 1단계: 프로젝트 탐색 및 시퀀스 설계

1. 대상 프로젝트의 플러그인, 입력(IMC/PlayerController), UI/HUD, 카메라/포스트프로세스, 오디오, 멀티플레이어 구조를 읽기 전용으로 확인합니다.
2. 추상적 연출 묘사 대신 엔진 파라미터 기준으로 샷 리스트(렌즈 초점거리·Filmback·포커스 거리·카메라 무빙·노출/색온도·J/L-Cut 오프셋·Silence Beat)를 표로 정리합니다.
3. 컷신 진입/종료 시 `Keep State`와 `Restore State` 경계, 스킵 정책, 멀티플레이어 서버 권한 경계(해당 시)를 명시합니다.

## 3. 2단계: 런타임 제어 · 에디터 자동화 · 수동 핸드오프

1. **런타임 제어 래퍼:** 입력 잠금(스냅샷 저장→교체→복원), 스킵 유예/홀드, 멱등 클린업(정상 종료·조기 스킵·실패·레벨 언로드 공통 경로), 카메라 블렌드 복귀, 이중 레터박스 방지, 오디오 덕킹 해제를 일원화해 구현합니다.
2. **에디터 자동화 경계:** 빈 시퀀스 생성·Display Rate/Playback Range·표준 트랙/폴더 스켈레톤만 멱등 스크립트로 자동화하고, 런타임 모듈과 에디터 전용 모듈(`Build.cs`)을 엄격히 분리합니다.
3. **수동 에디터 핸드오프:** 카메라 블로킹·Curve Editor 탄젠트·라이팅/룩데브·VFX/Cloth 접지 미세 조정 항목은 수치와 함께 핸드오프 표로 인계합니다.

## 4. 완료 검증

- 엔진별 참조 문서([references/ue5-9-sequencer.md](./references/ue5-9-sequencer.md) Section 5)의 체크리스트(에셋 누락 가드, 모듈 분리, 상태 복구, 1프레임 튀김, 이중 레터박스, 첫 프레임 히치, 멀티플레이어 동기화)를 전 항목 점검한 뒤 결과를 보고합니다.

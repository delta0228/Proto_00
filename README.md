# Proto_00 — 쿼터뷰 80~90년대 SF 밀리터리 메카 OVA ARPG (UE5 + Listen Server + GAS)

`docs/MASTER_SPEC.md`(SSOT Technical Blueprint)를 단일 진실 원천으로 삼는 **Proto_00** 개발 패키지입니다.
폐기된 대안(Unity, 4단계 로드맵, Motion Matching, Behavior Tree, Mass Entity, Software Lumen, `WidgetComponent`)은 모두 제거되었으며, 확정 단일 스펙만 수록되어 있습니다.

## 디렉터리 구조

```text
Proto_00/
├── README.md
├── ANTIGRAVITY_PROMPT.md
├── docs/
│   ├── MASTER_SPEC.md              # 확정 SSOT 원문 (임의 수정 금지)
│   ├── RULES.md                    # ADR Lock 확정값 및 절대 금지사항
│   ├── ARCHITECTURE.md             # 5개 C++ 모듈, 클래스 소유권, 충돌 채널, 하이브리드 원칙
│   └── PHASE1_TASKS.md             # Phase 1 (2~3주) 체크리스트 및 DoD 게이트
└── data/
    ├── README.md                   # JSON SSoT 운영 규칙
    └── schemas/
        ├── hitbox_spec.schema.json
        ├── skill_data_asset.schema.json
        └── boss_attack_spec.schema.json
```

## 저장소 루트 압축 해제 및 푸시 방법

```bash
# 1) 저장소 복제 및 기존 상태 확인
git clone https://github.com/delta0228/Proto_00.git
cd Proto_00
git branch -a
ls -la

# 2) 기존 README.md가 있으면 백업 후 확인/병합
[ -f README.md ] && cp README.md README.md.bak

# 3) v2 패키지 압축 해제 (저장소 루트 기준)
unzip -o /path/to/Proto_00_antigravity_pack_v2.zip -d .

# 4) 변경 확인 후 커밋·푸시 (--force 미사용)
git status
git add README.md ANTIGRAVITY_PROMPT.md docs/ data/
git commit -m "Update Proto_00 SSOT blueprint v2, rules, architecture, Phase 1 tasks, and schemas"
git push origin HEAD
```

## Google Antigravity 시작 순서
1. 위 절차로 저장소에 파일을 반영합니다.
2. Google Antigravity에서 저장소 루트를 열고 `ANTIGRAVITY_PROMPT.md` 내용을 첫 메시지로 붙여 넣습니다.
3. 에이전트가 제시한 `docs/PHASE1_TASKS.md` 기반 구현 계획(병렬 C++/JSON vs 직렬 `.uasset`/`.umap`)을 승인한 뒤 구현을 시작합니다.

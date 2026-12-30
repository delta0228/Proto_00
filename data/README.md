# `data/` 디렉터리 및 SSoT JSON 스키마 · 자동 반영 파이프라인

이 디렉터리는 `docs/MASTER_SPEC.md` Section 3의 C++ 데이터 계약을 JSON으로 검증·관리하는 단일 진실 원천(SSoT) 저장소입니다.  
JSON을 수정하면 `scripts/sync_data_json.py` 한 번으로 **JSON Schema 검증 → ADR 의미 검증 → UE 5.9 `UDataAsset` 반영 → 라운드트립 일치 확인**까지 자동으로 수행됩니다.

## 디렉터리 구성
- `schemas/hitbox_spec.schema.json` — `EProtoHitboxShape`, `EProtoDamageCategory`, `EProtoTargetingPlane`, `FProtoHitboxSpec`
- `schemas/skill_data_asset.schema.json` — `UProtoSkillDataAsset`, `FProtoStatModifier`
- `schemas/boss_attack_spec.schema.json` — `UDA_BossAttackSpec` (`hitbox_spec.schema.json` 참조)
- `skills/` — 플레이어 스킬 SSoT JSON (예: `skill_beam_slash.json` → `/Game/Data/DA_Skill_BeamSlash`)
- `bosses/` — 보스 공격 패턴 SSoT JSON (예: `boss_warden_slam.json` → `/Game/Data/DA_Boss_WardenSlam`)
- `samples/` — Phase 1 기본 검증 샘플 JSON (`skill_phase1_slash.json`, `boss_phase1_dummy_slam.json`)

## 검증 및 UE 5.9 에셋 반영 실행 방법

```powershell
# 1) 빠른 JSON Schema + ADR 규칙 검증 (UE5 실행 없이 즉시 검사)
python scripts/sync_data_json.py --validate-only

# 2) 검증 통과 시 UE 5.9 헤드리스(-nullrhi)로 /Game/Data/DA_*.uasset 자동 반영 + 라운드트립 검증
python scripts/sync_data_json.py --sync-ue

# 3) 전체 SSOT + C++ 1:1 계약 + ADR 금지 기술 통합 검사
python scripts/validate_ssot.py
```

## C++ · ADR 준수 원칙
- `Source/ProtoCore/` 및 `Source/ProtoCombat/`에 정의된 `UENUM` / `USTRUCT` / `UDataAsset`의 필드명·열거형·기본값은 `data/schemas/`와 1:1로 유지합니다.
- 스키마 위반·중복 ID·고정 공격 시간(`UseAttackSpeedScaling=false`)·방어불가 보스 덕킹(`-8.0 dB`) 위반이 1건이라도 감지되면 `.uasset` 반영 전 즉시 중단됩니다.

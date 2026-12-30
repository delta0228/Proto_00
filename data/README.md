# `data/` 디렉터리 및 SSoT JSON 스키마

이 디렉터리는 `docs/MASTER_SPEC.md` Section 3의 C++ 데이터 계약을 JSON으로 검증·관리하는 단일 진실 원천(SSoT) 스키마를 보관합니다.
병렬 AI 에이전트는 `.uasset`을 직접 수정하지 않고 이 스키마에 맞는 JSON 데이터를 작성·검증하며, 직렬 통합 담당이 UE5 `UDataAsset`으로 임포트합니다.

## 포함 스키마 (Section 3.6 1:1 매칭)
- `schemas/hitbox_spec.schema.json`
  - `EProtoHitboxShape`: `Circle`, `Cone`, `LineBox`, `DonutRing`
  - `EProtoDamageCategory`: `Strike`, `Projectile`, `GroundAoE`, `Slam`, `DoT`
  - `EProtoTargetingPlane`: `CursorPlane`, `GroundPlane`
  - `FProtoHitboxSpec`
- `schemas/skill_data_asset.schema.json`
  - `UProtoSkillDataAsset`
  - `FProtoStatModifier`
- `schemas/boss_attack_spec.schema.json`
  - `UDA_BossAttackSpec` (`hitbox_spec.schema.json` 참조)

## C++ 구현 원칙
- `Source/ProtoCore/` 및 `Source/ProtoCombat/`에 정의되는 `UENUM` / `USTRUCT` / `UDataAsset`의 필드명·열거형·기본값은 본 JSON 스키마와 1:1로 유지합니다.
- 고정 공격 시간 필드나 `WidgetComponent` 기반 월드 UI 참조 필드는 추가할 수 없습니다(`docs/RULES.md`).

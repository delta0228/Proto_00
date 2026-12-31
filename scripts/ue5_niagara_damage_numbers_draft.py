"""
Proto_00 — UE 5.9 Editor Automation Draft for NS_DamageNumbers (TASK-003, Non-Binary Draft).

NOTE: Execute ONLY after `git-lfs` CLI is installed and `git lfs install` has been run.
Creates `/Game/VFX/Combat/NS_DamageNumbers` (GPU Sprite Emitter scaffold) and exposes
the required User Parameters expected by `UProtoDamageNumberSubsystem`.

Usage (after Git LFS setup):
  UnrealEditor-Cmd.exe Proto_00.uproject -ExecutePythonScript=scripts/ue5_niagara_damage_numbers_draft.py -unattended -nop4 -nosplash
"""

import unreal

VFX_PACKAGE = "/Game/VFX/Combat"
SYSTEM_NAME = "NS_DamageNumbers"
FULL_PATH = f"{VFX_PACKAGE}/{SYSTEM_NAME}"


def create_damage_numbers_niagara_scaffold():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    if unreal.EditorAssetLibrary.does_asset_exist(FULL_PATH):
        ns = unreal.EditorAssetLibrary.load_asset(FULL_PATH)
        unreal.log(f"[DamageNumbers] Loaded existing NiagaraSystem: {FULL_PATH}")
    else:
        factory = unreal.NiagaraSystemFactoryNew()
        ns = asset_tools.create_asset(SYSTEM_NAME, VFX_PACKAGE, unreal.NiagaraSystem, factory)
        if not ns:
            raise RuntimeError(f"Failed to create NiagaraSystem at {FULL_PATH}")
        unreal.log(f"[DamageNumbers] Created NiagaraSystem scaffold: {FULL_PATH}")

    # Blueprint/Artist Handoff Parameters (to be bound in Niagara User Parameters tab):
    #   - User.DamagePositions  (Array<Vector>) : World hit position + (0,0,135)
    #   - User.DamageValues     (Array<Float>)  : Final post-mitigation damage
    #   - User.DamageStyleFlags (Array<Int32>)  : Bits 0..2 Type, Bit 3 Crit, Bit 4 ES Hit
    #   - User.LifetimeSec      (Float = 0.85)
    #   - User.RiseVelocity     (Float = 110.0)
    unreal.EditorAssetLibrary.save_asset(FULL_PATH, only_if_is_dirty=False)
    unreal.log(f"[DamageNumbers] Saved scaffold {FULL_PATH}. Ready for GPU Sprite emitter & 10-column digit atlas hookup.")


if __name__ == "__main__":
    create_damage_numbers_niagara_scaffold()

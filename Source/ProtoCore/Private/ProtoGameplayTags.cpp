// Copyright Proto_00. All Rights Reserved.

#include "ProtoGameplayTags.h"

namespace ProtoGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_DodgeRolling, "State.Combat.DodgeRolling", "Active during asymmetric Dodge Roll (T=1.15s).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_Evading, "State.Combat.Evading", "Active during [0.000, 0.529] of Dodge Roll; evades Strike/Projectile.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_Sprinting, "State.Combat.Sprinting", "Active after 0.30s hold (+50% move speed, 600 cm/s).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_HeavyStun, "State.Combat.HeavyStun", "Heavy Stun CC (3.0s player / 2.0s normal / 6.0s boss).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_LightStun, "State.Combat.LightStun", "Light Stun CC (0.53s).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_Guarding, "State.Combat.Guarding", "Active while guarding or parrying.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_Frozen, "State.Combat.Frozen", "Freeze CC (4.0s, 14s recovery, boss max 3 consumes).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_Electrocuted, "State.Combat.Electrocuted", "Electrocute CC (4.0s, 15s recovery, boss max 3 consumes).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_Pinned, "State.Combat.Pinned", "Pin CC (3.0s normal / 2.0s boss, 13s recovery).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_Ignited, "State.Combat.Ignited", "Ignite DoT from Flammability accumulation.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_Primed, "State.Combat.Primed", "Primed for Heavy Stun (40% normal / 60% elite / 70% boss).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Combat_Dead, "State.Combat.Dead", "Actor is dead awaiting respawn or cleanup.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Cancel_AllowDodge, "State.Cancel.AllowDodge", "Cancel window allowing Dodge Roll override.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Cancel_AllowMove, "State.Cancel.AllowMove", "Cancel window allowing Move override.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Boss_Phase2, "State.Boss.Phase2", "Boss HP <= 50% Phase 2 state (destructible parts detached).");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Movement_DodgeRoll, "Ability.Movement.DodgeRoll", "Asymmetric Dodge Roll ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Movement_Sprint, "Ability.Movement.Sprint", "0.30s hold Sprint ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Combat_Primary, "Ability.Combat.Primary", "Primary attack ability.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Physical, "Damage.Physical", "Physical damage type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Lightning, "Damage.Lightning", "Lightning damage type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Cold, "Damage.Cold", "Cold damage type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Fire, "Damage.Fire", "Fire damage type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Chaos, "Damage.Chaos", "Chaos damage type.");
}

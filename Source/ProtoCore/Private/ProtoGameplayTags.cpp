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

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Movement_DodgeRoll, "Ability.Movement.DodgeRoll", "Asymmetric Dodge Roll ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Movement_Sprint, "Ability.Movement.Sprint", "0.30s hold Sprint ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Combat_Primary, "Ability.Combat.Primary", "Primary attack ability.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Physical, "Damage.Physical", "Physical damage type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Lightning, "Damage.Lightning", "Lightning damage type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Cold, "Damage.Cold", "Cold damage type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Fire, "Damage.Fire", "Fire damage type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Chaos, "Damage.Chaos", "Chaos damage type.");
}

// Copyright Proto_00. All Rights Reserved.

#include "ProtoCombatModule.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogProtoCombat);

void FProtoCombatModule::StartupModule()
{
	UE_LOG(LogProtoCombat, Log, TEXT("ProtoCombat module started (GAS + DodgeRoll + 3-Stage Aim)."));
}

void FProtoCombatModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FProtoCombatModule, ProtoCombat);

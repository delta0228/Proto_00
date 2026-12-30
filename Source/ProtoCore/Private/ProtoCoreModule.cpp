// Copyright Proto_00. All Rights Reserved.

#include "ProtoCoreModule.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogProtoCore);

void FProtoCoreModule::StartupModule()
{
	UE_LOG(LogProtoCore, Log, TEXT("ProtoCore module started (UE 5.9 SSOT Phase 1)."));
}

void FProtoCoreModule::ShutdownModule()
{
}

IMPLEMENT_PRIMARY_GAME_MODULE(FProtoCoreModule, ProtoCore, "Proto_00");

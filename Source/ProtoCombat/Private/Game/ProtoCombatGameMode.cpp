// Copyright Proto_00. All Rights Reserved.

#include "Game/ProtoCombatGameMode.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Character/ProtoPlayerController.h"
#include "Character/ProtoPlayerState.h"
#include "Game/ProtoGameStateBase.h"
#include "GameFramework/HUD.h"
#include "UObject/SoftObjectPath.h"

AProtoCombatGameMode::AProtoCombatGameMode()
{
	DefaultPawnClass = AProtoPlayerCharacter::StaticClass();
	PlayerControllerClass = AProtoPlayerController::StaticClass();
	PlayerStateClass = AProtoPlayerState::StaticClass();
	GameStateClass = AProtoGameStateBase::StaticClass();

	if (UClass* ProtoHudClass = FSoftClassPath(TEXT("/Script/ProtoUI.ProtoHUD")).TryLoadClass<AHUD>())
	{
		HUDClass = ProtoHudClass;
	}
}

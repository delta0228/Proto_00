// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ProtoCombatGameMode.generated.h"

/**
 * Default Listen Server GameMode wiring Phase 1 PlayerCharacter, PlayerController,
 * PlayerState (GAS Mixed), and GameStateBase.
 */
UCLASS()
class PROTOCOMBAT_API AProtoCombatGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AProtoCombatGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
};

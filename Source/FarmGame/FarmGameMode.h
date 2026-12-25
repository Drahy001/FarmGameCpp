// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FarmGameMode.generated.h"

/**
 *  GameMode for the farm game.
 *  Uses the C++ first person farm character and C++ HUD.
 */
UCLASS()
class FARMGAME_API AFarmGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFarmGameMode();
};

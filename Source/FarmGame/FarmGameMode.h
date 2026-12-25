// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FarmGameMode.generated.h"

class AFarmPlot;

/**
 *  GameMode for the farm game.
 *  - Spawns the C++ first person farm character and the Slate HUD
 *  - Assigns each joining player their own farm plot (Player 1 -> plot 0, Player 2 -> plot 1)
 *    and teleports them in front of it
 */
UCLASS()
class FARMGAME_API AFarmGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFarmGameMode();

	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	/** Collects all AFarmPlot actors in the level, sorted by PlotIndex */
	void CollectFarmPlots();

	UPROPERTY()
	TArray<TObjectPtr<AFarmPlot>> FarmPlots;

	/** Index of the farm plot to give to the next joining player */
	int32 NextPlayerSlot = 0;
};

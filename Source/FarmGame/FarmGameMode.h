// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FarmSaveGame.h"
#include "FarmGameMode.generated.h"

class AFarmPlot;
class AFarmCharacter;

/**
 *  GameMode for the farm game.
 *  - Spawns the C++ first person farm character and the Slate HUD
 *  - Assigns each joining player their own farm plot (Player 1 -> plot 0, Player 2 -> plot 1)
 *    and teleports them in front of it (or to their saved position when a save is loaded)
 *  - Save / load (host authoritative): saves day/time, planted crops and each player's
 *    money/inventory/position to Saved/SaveGames/FarmSave.sav. Autosaves periodically, on sleep
 *    and on exit. If a save exists at startup, the host chooses "Devam et" or "Yeni oyun".
 */
UCLASS()
class FARMGAME_API AFarmGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFarmGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Logout(AController* Exiting) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	/** Real seconds between automatic saves (0 = only on sleep and exit). Override with -FarmAutoSave=N */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Farm|Save")
	float AutoSaveIntervalSeconds = 60.f;

	/** True while the host has to choose between loading the existing save and starting fresh */
	UFUNCTION(BlueprintPure, Category = "Farm|Save")
	bool IsWaitingForSaveChoice() const { return bWaitingForSaveChoice; }

	/** One-line description of the save waiting for the host's choice (e.g. "Gun 3  06:12 - 12 bitki, 2 oyuncu") */
	UFUNCTION(BlueprintPure, Category = "Farm|Save")
	FString GetPendingSaveSummary() const;

	/** Host UI: load the existing save ("Devam et") */
	UFUNCTION(BlueprintCallable, Category = "Farm|Save")
	void RequestContinueGame();

	/** Host UI: discard the existing save and start a fresh farm ("Yeni oyun") */
	UFUNCTION(BlueprintCallable, Category = "Farm|Save")
	void RequestNewGame();

	/** Server only: write the current day/time, crops and connected players to the save slot. Returns true on success. */
	UFUNCTION(BlueprintCallable, Category = "Farm|Save")
	bool SaveGame();

	/**
	 *  Server only: returns this player slot's unlocked extra plot (PlotIndex = 2 + PlayerSlot),
	 *  spawning it on the east/west side of the farm on first use. Used by the workshop "Yeni tarla ac"
	 *  recipe and by save loading.
	 */
	AFarmPlot* EnsureExtraPlot(int32 PlayerSlot);

	/** Server only: finds a farm plot (main or extra) by its PlotIndex, or nullptr */
	AFarmPlot* FindPlotByIndex(int32 PlotIndex) const;

	/** Server only: remembers the current state of one player in the save buffer (called by SaveGame and when a player leaves) */
	void StorePlayerState(const AFarmCharacter* Character);

private:
	/** Collects all AFarmPlot actors in the level, sorted by PlotIndex */
	void CollectFarmPlots();

	/** Applies a loaded save to the world and to every player who is already connected */
	void ApplySaveGame(UFarmSaveGame* Save);

	/** Restores one player character from saved data */
	void ApplyPlayerSave(AFarmCharacter* Character, const FFarmPlayerSaveData& Data);

	/** Captures the current state of one player character for saving */
	FFarmPlayerSaveData CapturePlayerSave(const AFarmCharacter* Character) const;

	/** Spawns one saved plant at its plot cell */
	void SpawnSavedPlant(const FFarmPlantSaveData& Data);

	/** Destroys every plant actor in the level */
	void DestroyAllPlants();

	/** Destroys the runtime spawned extra plots (PlotIndex >= 2) and removes them from FarmPlots */
	void DestroyExtraPlots();

	/** Resets every resource node to full hits / visible (used by "Yeni oyun") */
	void ResetResourceNodes();

	/** Destroys every player-built prop (tables, chairs, fences, crates, lamps) */
	void DestroyPlacedProps();

	/** Shows/hides the mouse cursor and switches the host controller between UI-only and game input */
	void SetHostChoiceInputMode(bool bChoosing);

	/** Toast message to every connected player */
	void NotifyAllPlayers(const FString& Message, FLinearColor Color);

	/** Periodic autosave timer callback */
	void AutoSaveTick();

	/** Dev launch option: -FarmScreenshot=<file> (+ -FarmScreenshotDelay=N, -FarmShotYaw=deg, -FarmShotPitch=deg, -FarmScreenshotQuit) */
	void TakeDevScreenshot();
	void QuitAfterDevScreenshot();

	UPROPERTY()
	TArray<TObjectPtr<AFarmPlot>> FarmPlots;

	/** Index of the farm plot to give to the next joining player */
	int32 NextPlayerSlot = 0;

	/** Save loaded at BeginPlay, waiting for the host's Continue / New game choice */
	UPROPERTY()
	TObjectPtr<UFarmSaveGame> PendingSave;

	bool bWaitingForSaveChoice = false;

	/** Saved data per player slot: loaded from disk, kept up to date on every save */
	UPROPERTY()
	TArray<FFarmPlayerSaveData> PlayerData;

	FTimerHandle AutoSaveTimerHandle;

	/** Seconds accumulated for the periodic capture of connected players into the save buffer */
	float PlayerStateSyncAccumulator = 0.f;

	FTimerHandle DevScreenshotTimerHandle;
	FString DevScreenshotPath;
	bool bQuitAfterDevScreenshot = false;
};

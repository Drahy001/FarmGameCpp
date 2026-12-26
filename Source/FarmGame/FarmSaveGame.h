// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "InventoryComponent.h"
#include "Plant/Plant.h"
#include "FarmSaveGame.generated.h"

/** Saved state of one planted crop */
USTRUCT()
struct FFarmPlantSaveData
{
	GENERATED_BODY()

	/** Plant class to spawn again (e.g. ARose) */
	UPROPERTY()
	TSubclassOf<APlant> PlantClass;

	/** Plot index the plant sits on (AFarmPlot::PlotIndex) */
	UPROPERTY()
	int32 PlotIndex = 0;

	/** Grid cell on that plot */
	UPROPERTY()
	FIntPoint Cell = FIntPoint::ZeroValue;

	/** PlayerSlot of the planter (-1 = no owner) */
	UPROPERTY()
	int32 PlanterSlot = -1;

	UPROPERTY()
	int32 GrowthStage = 0;

	UPROPERTY()
	bool bHarvested = false;

	UPROPERTY()
	int32 StageDays = 0;

	UPROPERTY()
	int32 HarvestedDays = 0;

	UPROPERTY()
	int32 LastSeenDay = 0;

	/** Workshop tool upgrades active on the plant's planter when saved */
	UPROPERTY()
	bool bFastGrowth = false;

	UPROPERTY()
	bool bAutoHarvest = false;

	/** Watering state: watered since the last new day / thirsty (grows every other day) */
	UPROPERTY()
	bool bWatered = true;

	UPROPERTY()
	bool bThirsty = false;
};

/** Saved state of one resource node (trees / rocks) */
USTRUCT()
struct FResourceNodeSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	int32 NodeIndex = 0;

	UPROPERTY()
	int32 HitsRemaining = 0;

	UPROPERTY()
	bool bDepleted = false;

	UPROPERTY()
	int32 DepletedDay = 0;
};

/** Saved state of one player slot (money, inventory, hotbar, position) */
USTRUCT()
struct FFarmPlayerSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	int32 PlayerSlot = 0;

	UPROPERTY()
	int32 Money = 0;

	UPROPERTY()
	TArray<FInventoryItem> Inventory;

	UPROPERTY()
	int32 SelectedHotbarSlot = 0;

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	FRotator ControlRotation = FRotator::ZeroRotator;

	UPROPERTY()
	bool bHasLocation = false;

	/** Main plot upgrades (PlotIndex == PlayerSlot) */
	UPROPERTY()
	bool bFenced = false;

	UPROPERTY()
	int32 PlotLevel = 0;

	/** Workshop tool upgrades / extra plot unlocked by this player */
	UPROPERTY()
	bool bFastGrowth = false;

	UPROPERTY()
	bool bAutoHarvest = false;

	UPROPERTY()
	bool bHasExtraPlot = false;

	/** Water units left in the tank */
	UPROPERTY()
	int32 WaterTank = 10;

	/** Farm experience and harvests (level = 1 + XP / 100) */
	UPROPERTY()
	int32 FarmXP = 0;

	UPROPERTY()
	int32 HarvestCount = 0;
};

/** Saved state of one player-built prop (table, chair, fence, crate, lamp) */
USTRUCT()
struct FFarmPlacedPropSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	FName PropId;

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	FRotator Rotation = FRotator::ZeroRotator;

	/** Lamp switch state (lamps only) */
	UPROPERTY()
	bool bLampOn = true;

	/** Items inside a crate */
	UPROPERTY()
	TArray<FInventoryItem> Storage;
};

/**
 *  The farm save game written by the host (listen server) to Saved/SaveGames/FarmSave.sav.
 *  Holds the shared day/time, every planted crop, the built props and the per-player state.
 */
UCLASS()
class FARMGAME_API UFarmSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 4;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	int32 Day = 1;

	UPROPERTY()
	float TimeOfDay = 8.f;

	UPROPERTY()
	TArray<FFarmPlantSaveData> Plants;

	UPROPERTY()
	TArray<FFarmPlayerSaveData> Players;

	UPROPERTY()
	TArray<FResourceNodeSaveData> Nodes;

	UPROPERTY()
	TArray<FFarmPlacedPropSaveData> PlacedProps;

	/** Day of the saved co-op order and whether it was already delivered */
	UPROPERTY()
	int32 OrderDay = 0;

	UPROPERTY()
	bool bOrderDone = false;
};

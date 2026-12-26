// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Plant.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A plant that grows through stage meshes and can be harvested once ripe.
 *  Growth is tied to the in-game day counter (AFarmGameState::Day): the server watches the
 *  day and advances the plant when a new day starts (midnight or sleeping in a bed).
 *  All growth and harvest state is server authoritative and replicated;
 *  the mesh is refreshed locally on every client through OnRep_VisualState.
 */
UCLASS()
class FARMGAME_API APlant : public AActor
{
	GENERATED_BODY()

public:
	APlant();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Meshes for each growth stage, from seedling (0) to ripe (last) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Plant|Meshes")
	TArray<TObjectPtr<UStaticMesh>> StageMeshes;

	/** Meshes shown while the plant is harvested / regrowing */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Plant|Meshes")
	TArray<TObjectPtr<UStaticMesh>> HarvestedMeshes;

	/** In-game days needed to advance one growth stage (1 = one stage per new day) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant|Growth")
	int32 DaysPerStage = 1;

	/** In-game days until a harvested plant is ripe again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant|Growth")
	int32 RegrowDays = 1;

	/** Inventory item added to the planter when the plant is harvested (e.g. Rose, Wheat) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant|Growth")
	FName HarvestItemName = FName("Rose");

	/** Server only: the player watered this plant today. Unwatered plants are thirsty and grow every other day. */
	void Water();
	bool IsThirsty() const { return bThirsty; }
	bool IsWatered() const { return bWatered; }

	/** Server only: restore the saved watering state */
	void RestoreWaterState(bool bInWatered, bool bInThirsty);

	/** True when the plant reached its last stage and is not harvested */
	UFUNCTION(BlueprintPure, Category = "Plant")
	bool IsRipe() const;

	/** Only the actor that planted this plant may harvest it. Wild plants (no planter) are free for all. */
	UFUNCTION(BlueprintPure, Category = "Plant")
	bool CanBeHarvestedBy(const AActor* Harvester) const;

	/** Server only: harvest the plant if ripe. Returns true on success. */
	bool Harvest();

	/** Server only: set the planter actor and its player slot (slot < 0 = no planter) */
	void SetPlanter(AActor* InPlanter, int32 InPlanterSlot);

	/** Server only: set only the planter slot (used when restoring a saved plant before the player joins) */
	void SetPlanterSlot(int32 InPlanterSlot);

	/** Server only: remember which plot cell this plant lives on (used by save/load) */
	void SetPlotCell(int32 InPlotIndex, const FIntPoint& InCell);

	int32 GetPlotIndex() const { return PlotIndex; }
	FIntPoint GetCell() const { return Cell; }
	int32 GetPlanterSlot() const { return PlanterSlot; }
	int32 GetGrowthStage() const { return GrowthStage; }
	bool IsHarvested() const { return bHarvested; }
	int32 GetStageDays() const { return StageDays; }
	int32 GetHarvestedDays() const { return HarvestedDays; }
	int32 GetLastSeenDay() const { return LastSeenDay; }

	/** Server only: advance through every day passed since LastSeenDay (also called by Tick and before saving) */
	void SyncToCurrentDay();

	/** Server only: restore a saved plant state */
	void RestoreState(int32 InGrowthStage, bool bInHarvested, int32 InStageDays, int32 InHarvestedDays, int32 InLastSeenDay);

	/** Server only: workshop upgrades owned by the planter. Fast growth advances two steps per day. */
	void SetFastGrowth(bool bInFastGrowth) { bFastGrowth = bInFastGrowth; }
	void SetAutoHarvest(bool bInAutoHarvest) { bAutoHarvest = bInAutoHarvest; }
	bool HasFastGrowth() const { return bFastGrowth; }
	bool HasAutoHarvest() const { return bAutoHarvest; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plant")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(ReplicatedUsing = OnRep_VisualState)
	int32 GrowthStage = 0;

	UPROPERTY(ReplicatedUsing = OnRep_VisualState)
	bool bHarvested = false;

	/** PlayerSlot of the player who planted this plant (-1 = wild / unowned); replicated for the HUD and harvest checks */
	UPROPERTY(Replicated)
	int32 PlanterSlot = -1;

	/** True when the plant went a whole day without water (replicated for the HUD) */
	UPROPERTY(Replicated)
	bool bThirsty = false;

	/** Plot index and grid cell of this plant (server only, used by save/load) */
	int32 PlotIndex = -1;
	FIntPoint Cell = FIntPoint::ZeroValue;

	UFUNCTION()
	void OnRep_VisualState();

	/** Server only: called once for every new in-game day */
	void OnNewDay();

	/** Current in-game day from the GameState (0 if there is none) */
	int32 GetCurrentDay() const;

	void ApplyMesh();

	/** Last in-game day this plant has processed (server only) */
	int32 LastSeenDay = 0;

	/** Days accumulated toward the next growth stage (server only) */
	int32 StageDays = 0;

	/** Days passed since the last harvest (server only) */
	int32 HarvestedDays = 0;

	/** Planter watered this plant since the last new day (server only) */
	bool bWatered = true;

	/** Planter's "Guberli toprak" upgrade: growth and regrowth move twice as fast (server only) */
	bool bFastGrowth = false;

	/** Planter's "Otomatik hasat" upgrade: ripe plants are harvested at dawn into the planter's inventory */
	bool bAutoHarvest = false;
};

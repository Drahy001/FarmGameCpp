// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FarmPlot.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A player's own farm plot: a soil slab tagged "Soil" with its own local grid
 *  (50 x 100 cm) and its own occupied-cell list. The actor location is the center
 *  of the soil surface (top of the slab).
 *  The GameMode assigns one plot to each player (PlotIndex 0 -> Player 1, 1 -> Player 2);
 *  players can unlock an extra plot (PlotIndex 2/3) through the workshop.
 *  Plot upgrades: SetPlotSize (taller soil bed, 1000 -> 1400 cm) and SetFenced (wooden fence
 *  around the plot). Both visuals are replicated.
 */
UCLASS()
class FARMGAME_API AFarmPlot : public AActor
{
	GENERATED_BODY()

public:
	AFarmPlot();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 0 = Player 1's plot, 1 = Player 2's plot, 2/3 = extra plots owned by slot 0/1 */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadOnly, Category = "Farm")
	int32 PlotIndex = 0;

	/** Player slot that owns this plot (-1 = not assigned yet); server authoritative */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm")
	int32 OwnerSlot = -1;

	/** Grid cell width on X axis (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm|Grid")
	float GridSizeX = 50.f;

	/** Grid cell width on Y axis (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm|Grid")
	float GridSizeY = 100.f;

	/** Length of one side of the square soil slab (cm) - replicated so the expanded plot shows on clients */
	UPROPERTY(ReplicatedUsing = OnRep_Visual, EditAnywhere, BlueprintReadOnly, Category = "Farm|Grid")
	float PlotSize = 1000.f;

	/** True when the wooden fence upgrade was bought for this plot (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_Visual, BlueprintReadOnly, Category = "Farm")
	bool bFenced = false;

	/** Converts a world location to a grid cell relative to this plot */
	FIntPoint WorldToCell(const FVector& WorldLocation) const;

	/** Converts a grid cell to a world location on this plot (SurfaceZ = Z of the hit) */
	FVector CellToWorld(const FIntPoint& Cell, float SurfaceZ) const;

	/** Server only: is there already a plant on this cell? */
	bool IsCellOccupied(const FIntPoint& Cell) const;

	/** Server only: marks the cell as occupied */
	void OccupyCell(const FIntPoint& Cell);

	/** Server only: forget every occupied cell (used when loading a save or starting a new game) */
	void ResetOccupancy();

	/** Server only: the player slot that owns this plot (-1 = unassigned) */
	void SetOwnerSlot(int32 InSlot) { OwnerSlot = InSlot; }

	/** Server only: change the soil slab length (plot expansion upgrade) */
	void SetPlotSize(float NewSize);

	/** Server only: show/hide the wooden fence around the plot */
	void SetFenced(bool bInFenced);

	/** Server only: back to a fresh 1000 x 1000 unfenced plot */
	void ResetUpgrades();

	bool CanBeUsedBy(int32 InPlayerSlot) const { return OwnerSlot == InPlayerSlot; }
	bool IsFenced() const { return bFenced; }
	float GetPlotSize() const { return PlotSize; }
	int32 GetOwnerSlot() const { return OwnerSlot; }

protected:
	/** Soil slab visual + collision (tagged "Soil" in the constructor) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm")
	TObjectPtr<UStaticMeshComponent> SoilMesh;

	/** Fence segments created at runtime when bFenced is true */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FenceComponents;

	/** Server only: cells that already have a plant */
	TSet<FIntPoint> OccupiedCells;

	UFUNCTION()
	void OnRep_Visual();

	/** Refreshes the soil slab scale for the current PlotSize */
	void ApplySoilScale();

	/** Creates / positions / shows or hides the fence segments around the current PlotSize */
	void ApplyFenceVisual();
};

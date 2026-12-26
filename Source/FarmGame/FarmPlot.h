// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FarmPlot.generated.h"

class UStaticMeshComponent;

/**
 *  A player's own farm plot: a soil slab tagged "Soil" with its own local grid
 *  (50 x 100 cm) and its own occupied-cell list. The actor location is the center
 *  of the soil surface (top of the slab).
 *  The GameMode assigns one plot to each player (PlotIndex 0 -> Player 1, 1 -> Player 2).
 */
UCLASS()
class FARMGAME_API AFarmPlot : public AActor
{
	GENERATED_BODY()

public:
	AFarmPlot();

	virtual void BeginPlay() override;

	/** 0 = Player 1's plot, 1 = Player 2's plot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm")
	int32 PlotIndex = 0;

	/** Grid cell width on X axis (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm|Grid")
	float GridSizeX = 50.f;

	/** Grid cell width on Y axis (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm|Grid")
	float GridSizeY = 100.f;

	/** Length of one side of the square soil slab (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm|Grid")
	float PlotSize = 1000.f;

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

protected:
	/** Soil slab visual + collision (tagged "Soil" in the constructor) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm")
	TObjectPtr<UStaticMeshComponent> SoilMesh;

	/** Server only: cells that already have a plant */
	TSet<FIntPoint> OccupiedCells;
};

// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmPlot.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AFarmPlot::AFarmPlot()
{
	SoilMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SoilMesh"));
	RootComponent = SoilMesh;

	// 10 x 10 x 0.04 of the engine 100 cm cube -> 1000 x 1000 x 4 cm soil slab.
	// The top surface of the slab sits exactly at the actor location (Z = 0 relative).
	SoilMesh->SetRelativeLocation(FVector(0.f, 0.f, -2.f));
	SoilMesh->SetRelativeScale3D(FVector(10.f, 10.f, 0.04f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		SoilMesh->SetStaticMesh(CubeMesh.Object);
	}

	// Tilled soil look from the Ultimate Farming pack (darkened + tiled smaller in BeginPlay).
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SoilMaterial(TEXT("/Game/UltimateFarming/Materials/MI_FertileGround.MI_FertileGround"));
	if (SoilMaterial.Succeeded())
	{
		SoilMesh->SetMaterial(0, SoilMaterial.Object);
	}

	SoilMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	SoilMesh->SetCollisionResponseToAllChannels(ECR_Block);

	// The planter raycast only plants on actors tagged "Soil".
	Tags.Add(FName("Soil"));

	bReplicates = true;
}

void AFarmPlot::BeginPlay()
{
	Super::BeginPlay();

	// Make the plot read as dark tilled soil on the lighter straw ground: same material as
	// the Ultimate Farming fertile ground, but darker and tiled more tightly.
	if (SoilMesh)
	{
		if (UMaterialInterface* BaseMaterial = SoilMesh->GetMaterial(0))
		{
			if (UMaterialInstanceDynamic* SoilMID = UMaterialInstanceDynamic::Create(BaseMaterial, this))
			{
				SoilMID->SetScalarParameterValue(TEXT("Brightness"), 0.32f);
				SoilMID->SetScalarParameterValue(TEXT("UV"), 9.f);
				SoilMesh->SetMaterial(0, SoilMID);
			}
		}
	}
}

FIntPoint AFarmPlot::WorldToCell(const FVector& WorldLocation) const
{
	const FVector Origin = GetActorLocation();

	// Keep snapped plants one cell inside the slab edges.
	const int32 MaxX = FMath::Max(0, FMath::FloorToInt(PlotSize * 0.5f / GridSizeX) - 1);
	const int32 MaxY = FMath::Max(0, FMath::FloorToInt(PlotSize * 0.5f / GridSizeY) - 1);

	return FIntPoint(
		FMath::Clamp(FMath::RoundToInt((WorldLocation.X - Origin.X) / GridSizeX), -MaxX, MaxX),
		FMath::Clamp(FMath::RoundToInt((WorldLocation.Y - Origin.Y) / GridSizeY), -MaxY, MaxY));
}

FVector AFarmPlot::CellToWorld(const FIntPoint& Cell, float SurfaceZ) const
{
	const FVector Origin = GetActorLocation();
	return FVector(
		Origin.X + Cell.X * GridSizeX,
		Origin.Y + Cell.Y * GridSizeY,
		SurfaceZ);
}

bool AFarmPlot::IsCellOccupied(const FIntPoint& Cell) const
{
	return OccupiedCells.Contains(Cell);
}

void AFarmPlot::OccupyCell(const FIntPoint& Cell)
{
	OccupiedCells.Add(Cell);
}

void AFarmPlot::ResetOccupancy()
{
	OccupiedCells.Reset();
}

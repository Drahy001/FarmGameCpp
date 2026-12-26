// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmPlot.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** SM_Fence is ~144 cm long (X), ~7 cm thick (Y), ~82 cm tall (Z) at scale 1 */
	const float FenceMeshLength = 144.f;
	const float FenceMeshBottom = -1.8f;
	const float FenceScaleY = 1.5f;
	const float FenceScaleZ = 1.2f;
}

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

void AFarmPlot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFarmPlot, PlotIndex);
	DOREPLIFETIME(AFarmPlot, OwnerSlot);
	DOREPLIFETIME(AFarmPlot, PlotSize);
	DOREPLIFETIME(AFarmPlot, bFenced);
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

	ApplySoilScale();
	ApplyFenceVisual();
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

void AFarmPlot::SetPlotSize(float NewSize)
{
	if (!HasAuthority())
	{
		return;
	}

	PlotSize = FMath::Clamp(NewSize, 400.f, 1600.f);
	ApplySoilScale();
	ApplyFenceVisual();
}

void AFarmPlot::SetFenced(bool bInFenced)
{
	if (!HasAuthority())
	{
		return;
	}

	bFenced = bInFenced;
	ApplyFenceVisual();
}

void AFarmPlot::ResetUpgrades()
{
	if (!HasAuthority())
	{
		return;
	}

	PlotSize = 1000.f;
	bFenced = false;
	ApplySoilScale();
	ApplyFenceVisual();
}

void AFarmPlot::OnRep_Visual()
{
	ApplySoilScale();
	ApplyFenceVisual();
}

void AFarmPlot::ApplySoilScale()
{
	if (SoilMesh)
	{
		// Keep the slab 1000 cm wide on X; PlotSize stretches it along Y (1000 -> 1400).
		SoilMesh->SetRelativeScale3D(FVector(10.f, PlotSize / 100.f, 0.04f));
	}
}

void AFarmPlot::ApplyFenceVisual()
{
	UStaticMesh* FenceMesh = nullptr;
	if (bFenced)
	{
		FenceMesh = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/UltimateFarming/Meshes/SM_Fence.SM_Fence")));
	}

	if (!bFenced || !FenceMesh)
	{
		for (UStaticMeshComponent* Segment : FenceComponents)
		{
			if (Segment)
			{
				Segment->DestroyComponent();
			}
		}
		FenceComponents.Reset();
		return;
	}

	// Rebuild the segments for the current soil size (the plot may have grown since last time).
	for (UStaticMeshComponent* Segment : FenceComponents)
	{
		if (Segment)
		{
			Segment->DestroyComponent();
		}
	}
	FenceComponents.Reset();

	const int32 PerSide = FMath::Max(2, FMath::RoundToInt(PlotSize / 170.f));
	const float Half = PlotSize * 0.5f + 10.f;
	const float SegLen = (PlotSize + 20.f) / PerSide;
	const float ScaleX = (SegLen * 1.04f) / FenceMeshLength;

	auto AddSegment = [this, FenceMesh](const FVector& WorldLocation, float Yaw, float InScaleX)
	{
		UStaticMeshComponent* Segment = NewObject<UStaticMeshComponent>(this);
		if (!Segment)
		{
			return;
		}

		Segment->SetMobility(EComponentMobility::Movable);
		Segment->SetStaticMesh(FenceMesh);
		Segment->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Segment->SetGenerateOverlapEvents(false);
		Segment->SetCanEverAffectNavigation(false);
		// Attach to the (scaled) soil slab but keep world-space transforms so the slab's
		// 10x scale does not stretch or offset the fence segments.
		Segment->AttachToComponent(SoilMesh, FAttachmentTransformRules::KeepWorldTransform);
		Segment->RegisterComponent();
		Segment->SetWorldLocationAndRotation(WorldLocation, FRotator(0.f, Yaw, 0.f));
		Segment->SetWorldScale3D(FVector(InScaleX, FenceScaleY, FenceScaleZ));
		FenceComponents.Add(Segment);
	};

	const FVector Origin = GetActorLocation();
	// Fence bottom rests on the ground (Z = 0).
	const float FenceCenterZ = (-FenceMeshBottom) * FenceScaleZ;
	for (int32 i = 0; i < PerSide; ++i)
	{
		const float Along = -Half + (i + 0.5f) * SegLen;
		// North (+Y) and south (-Y) sides, fence runs along X
		AddSegment(FVector(Origin.X + Along, Origin.Y + Half, FenceCenterZ), 0.f, ScaleX);
		AddSegment(FVector(Origin.X + Along, Origin.Y - Half, FenceCenterZ), 0.f, ScaleX);
		// East (+X) and west (-X) sides, fence runs along Y
		AddSegment(FVector(Origin.X + Half, Origin.Y + Along, FenceCenterZ), 90.f, ScaleX);
		AddSegment(FVector(Origin.X - Half, Origin.Y + Along, FenceCenterZ), 90.f, ScaleX);
	}
}

// Copyright Epic Games, Inc. All Rights Reserved.

#include "Rose.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ARose::ARose()
{
	// Growth stages: starter -> B -> harvested C (leafy bush, no roses yet) -> C (ripe with roses).
	// The flowerless harvested mesh is shown for one day before the roses bloom, so a plant does
	// not jump straight from green growth to red flowers.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StarterMesh(TEXT("/Game/UltimateFarming/Meshes/SM_Rose_Starter.SM_Rose_Starter"));
	if (StarterMesh.Succeeded())
	{
		StageMeshes.Add(StarterMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> StageBMesh(TEXT("/Game/UltimateFarming/Meshes/SM_Rose_B.SM_Rose_B"));
	if (StageBMesh.Succeeded())
	{
		StageMeshes.Add(StageBMesh.Object);
	}

	// Harvested C mesh: the leafy, flowerless stage right before blooming, and the look while regrowing.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HarvestedCMesh(TEXT("/Game/UltimateFarming/Meshes/SM_Rose_C_Harvested.SM_Rose_C_Harvested"));
	if (HarvestedCMesh.Succeeded())
	{
		StageMeshes.Add(HarvestedCMesh.Object);
		HarvestedMeshes.Add(HarvestedCMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> StageCMesh(TEXT("/Game/UltimateFarming/Meshes/SM_Rose_C.SM_Rose_C"));
	if (StageCMesh.Succeeded())
	{
		StageMeshes.Add(StageCMesh.Object);
	}

	// Alternate harvested mesh (ApplyMesh uses HarvestedMeshes[0], kept for future plant variants).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HarvestedAMesh(TEXT("/Game/UltimateFarming/Meshes/SM_Rose_A_Harvested.SM_Rose_A_Harvested"));
	if (HarvestedAMesh.Succeeded())
	{
		HarvestedMeshes.Add(HarvestedAMesh.Object);
	}
}

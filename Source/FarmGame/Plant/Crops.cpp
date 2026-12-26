// Copyright Epic Games, Inc. All Rights Reserved.

#include "Crops.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Adds one UltimateFarming stage mesh (asset name without path, e.g. SM_Wheat_A) to a plant */
	void AddCropMesh(TArray<TObjectPtr<UStaticMesh>>& Meshes, const TCHAR* AssetName)
	{
		ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(*FString::Printf(TEXT("/Game/UltimateFarming/Meshes/%s.%s"), AssetName, AssetName));
		if (Finder.Succeeded())
		{
			Meshes.Add(Finder.Object);
		}
	}
}

AWheatPlant::AWheatPlant()
{
	AddCropMesh(StageMeshes, TEXT("SM_Wheat_Starter"));
	AddCropMesh(StageMeshes, TEXT("SM_Wheat_A"));
	AddCropMesh(StageMeshes, TEXT("SM_Wheat_B"));
	AddCropMesh(StageMeshes, TEXT("SM_Wheat_C"));
	AddCropMesh(HarvestedMeshes, TEXT("SM_Wheat_C_Harvested"));
	DaysPerStage = 1;
	RegrowDays = 2;
	HarvestItemName = FName("Wheat");
}

ACornPlant::ACornPlant()
{
	AddCropMesh(StageMeshes, TEXT("SM_Corn_Starter"));
	AddCropMesh(StageMeshes, TEXT("SM_Corn_A"));
	AddCropMesh(StageMeshes, TEXT("SM_Corn_B"));
	AddCropMesh(StageMeshes, TEXT("SM_Corn_C"));
	AddCropMesh(HarvestedMeshes, TEXT("SM_Corn_C_Harvested"));
	DaysPerStage = 2;
	RegrowDays = 2;
	HarvestItemName = FName("Corn");
}

ATomatoPlant::ATomatoPlant()
{
	AddCropMesh(StageMeshes, TEXT("SM_Tomatoes_Starter"));
	AddCropMesh(StageMeshes, TEXT("SM_Tomatoes_A"));
	AddCropMesh(StageMeshes, TEXT("SM_Tomatoes_B"));
	AddCropMesh(StageMeshes, TEXT("SM_Tomatoes_C"));
	AddCropMesh(HarvestedMeshes, TEXT("SM_Tomatoes_C_Harvested"));
	DaysPerStage = 1;
	RegrowDays = 2;
	HarvestItemName = FName("Tomato");
}

AStrawberryPlant::AStrawberryPlant()
{
	AddCropMesh(StageMeshes, TEXT("SM_Strawberry_Starter"));
	AddCropMesh(StageMeshes, TEXT("SM_Strawberry_A"));
	AddCropMesh(StageMeshes, TEXT("SM_Strawberry_B"));
	AddCropMesh(StageMeshes, TEXT("SM_Strawberry_C"));
	AddCropMesh(HarvestedMeshes, TEXT("SM_Strawberry_C_Harvested"));
	DaysPerStage = 1;
	RegrowDays = 1;
	HarvestItemName = FName("Strawberry");
}

APumpkinPlant::APumpkinPlant()
{
	AddCropMesh(StageMeshes, TEXT("SM_Pumpkin"));
	AddCropMesh(StageMeshes, TEXT("SM_Pumpkin_A"));
	AddCropMesh(HarvestedMeshes, TEXT("SM_Pumpkin_A_Harvested"));
	DaysPerStage = 2;
	RegrowDays = 3;
	HarvestItemName = FName("Pumpkin");
}

ASunflowerPlant::ASunflowerPlant()
{
	AddCropMesh(StageMeshes, TEXT("SM_Sunflower_Starter"));
	AddCropMesh(StageMeshes, TEXT("SM_Sunflower_A"));
	AddCropMesh(StageMeshes, TEXT("SM_Sunflower_B"));
	AddCropMesh(StageMeshes, TEXT("SM_Sunflower_C"));
	AddCropMesh(HarvestedMeshes, TEXT("SM_Sunflower_C_Harvested"));
	DaysPerStage = 2;
	RegrowDays = 2;
	HarvestItemName = FName("Sunflower");
}

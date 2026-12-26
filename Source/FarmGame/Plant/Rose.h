// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Plant.h"
#include "Rose.generated.h"

/**
 *  Rose plant: data only subclass of APlant that fills in the rose stage meshes.
 *  Starter -> B -> leafy C (harvested mesh, no roses) -> C (blooming/ripe) -> harvested C -> ripe again after RegrowDays.
 */
UCLASS()
class FARMGAME_API ARose : public APlant
{
	GENERATED_BODY()

public:
	ARose();
};

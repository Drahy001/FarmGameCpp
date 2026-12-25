// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Plant.h"
#include "Rose.generated.h"

/**
 *  Rose plant: data only subclass of APlant that fills in the rose stage meshes.
 *  Starter -> B -> C (ripe) -> harvested C -> ripe again after RegrowDelay.
 */
UCLASS()
class FARMGAME_API ARose : public APlant
{
	GENERATED_BODY()

public:
	ARose();
};

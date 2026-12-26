// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Plant.h"
#include "Crops.generated.h"

/** Wheat: starter -> A -> B -> ripe C. Quick to grow and regrow. */
UCLASS()
class FARMGAME_API AWheatPlant : public APlant
{
	GENERATED_BODY()

public:
	AWheatPlant();
};

/** Corn: slow to grow, regrows every two days. */
UCLASS()
class FARMGAME_API ACornPlant : public APlant
{
	GENERATED_BODY()

public:
	ACornPlant();
};

/** Tomato: quick growth, regrows every two days. */
UCLASS()
class FARMGAME_API ATomatoPlant : public APlant
{
	GENERATED_BODY()

public:
	ATomatoPlant();
};

/** Strawberry: quick growth and regrowth. */
UCLASS()
class FARMGAME_API AStrawberryPlant : public APlant
{
	GENERATED_BODY()

public:
	AStrawberryPlant();
};

/** Pumpkin: two visible stages, slow to grow, long regrowth. */
UCLASS()
class FARMGAME_API APumpkinPlant : public APlant
{
	GENERATED_BODY()

public:
	APumpkinPlant();
};

/** Sunflower: slow to grow, regrows every two days. */
UCLASS()
class FARMGAME_API ASunflowerPlant : public APlant
{
	GENERATED_BODY()

public:
	ASunflowerPlant();
};

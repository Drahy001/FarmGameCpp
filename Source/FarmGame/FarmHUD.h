// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FarmHUD.generated.h"

/**
 *  Minimal C++ HUD: shows seed count and harvested count.
 */
UCLASS()
class FARMGAME_API AFarmHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};

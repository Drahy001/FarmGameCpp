// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FarmHUD.generated.h"

class SFarmHudWidget;

/**
 *  Hosts the pure C++ Slate HUD widget (SFarmHudWidget) in the local player's viewport.
 */
UCLASS()
class FARMGAME_API AFarmHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	TSharedPtr<SFarmHudWidget> HudWidget;
};

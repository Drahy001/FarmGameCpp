// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmGameMode.h"
#include "FarmCharacter.h"
#include "FarmHUD.h"

AFarmGameMode::AFarmGameMode()
{
	DefaultPawnClass = AFarmCharacter::StaticClass();
	HUDClass = AFarmHUD::StaticClass();
}

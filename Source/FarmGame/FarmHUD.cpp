// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmHUD.h"
#include "UI/FarmHudWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"

void AFarmHUD::BeginPlay()
{
	Super::BeginPlay();

	// Only local players see the HUD (listen server host + each client).
	if (PlayerOwner && PlayerOwner->IsLocalController() && GEngine && GEngine->GameViewport)
	{
		SAssignNew(HudWidget, SFarmHudWidget)
			.PlayerController(PlayerOwner);

		GEngine->GameViewport->AddViewportWidgetContent(HudWidget.ToSharedRef(), 10);
	}
}

void AFarmHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HudWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(HudWidget.ToSharedRef());
		}
		HudWidget.Reset();
	}

	Super::EndPlay(EndPlayReason);
}

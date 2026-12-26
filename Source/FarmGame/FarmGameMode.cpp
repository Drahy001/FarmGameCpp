// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmGameMode.h"
#include "FarmCharacter.h"
#include "FarmGameState.h"
#include "FarmHUD.h"
#include "FarmPlot.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

AFarmGameMode::AFarmGameMode()
{
	/** Assign the replicated day/time GameState (day cycle, sun light, plant growth) */
	GameStateClass = AFarmGameState::StaticClass();

	DefaultPawnClass = AFarmCharacter::StaticClass();
	HUDClass = AFarmHUD::StaticClass();
}

void AFarmGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (FarmPlots.Num() == 0)
	{
		CollectFarmPlots();
	}
}

void AFarmGameMode::CollectFarmPlots()
{
	FarmPlots.Reset();

	for (TActorIterator<AFarmPlot> It(GetWorld()); It; ++It)
	{
		FarmPlots.Add(*It);
	}

	FarmPlots.Sort([](const AFarmPlot& A, const AFarmPlot& B)
	{
		return A.PlotIndex < B.PlotIndex;
	});
}

void AFarmGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);

	if (FarmPlots.Num() == 0)
	{
		CollectFarmPlots();
	}

	AFarmCharacter* Character = NewPlayer ? Cast<AFarmCharacter>(NewPlayer->GetPawn()) : nullptr;
	if (!Character)
	{
		return;
	}

	const int32 Slot = NextPlayerSlot++;
	if (FarmPlots.IsValidIndex(Slot) && FarmPlots[Slot])
	{
		AFarmPlot* Plot = FarmPlots[Slot];
		Character->SetFarmPlot(Plot, Slot);

		// Teleport the player in front of their own plot, facing it (+Y).
		const FVector StartLocation = Plot->GetActorLocation() + FVector(0.f, -760.f, 110.f);
		Character->SetActorLocation(StartLocation, false, nullptr, ETeleportType::TeleportPhysics);
		Character->SetActorRotation(FRotator(0.f, 90.f, 0.f));
		NewPlayer->ClientSetRotation(FRotator(0.f, 90.f, 0.f), true);
	}
}

// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmGameMode.h"
#include "FarmCharacter.h"
#include "FarmGame.h"
#include "FarmGameState.h"
#include "FarmHUD.h"
#include "FarmPlot.h"
#include "InventoryComponent.h"
#include "Plant/Plant.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
	/** Save slot name; the file is Saved/SaveGames/FarmSave.sav */
	const TCHAR* const FarmSaveSlotName = TEXT("FarmSave");
}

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

	if (!HasAuthority())
	{
		return;
	}

	// -FarmAutoSave=N overrides the autosave interval in seconds (0 disables periodic autosaves).
	float CmdAutoSave = -1.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("FarmAutoSave="), CmdAutoSave))
	{
		AutoSaveIntervalSeconds = FMath::Max(0.f, CmdAutoSave);
	}

	// If a save exists, do not load it right away: the host picks "Devam et" or "Yeni oyun" on the HUD.
	if (UGameplayStatics::DoesSaveGameExist(FarmSaveSlotName, 0))
	{
		if (UFarmSaveGame* Save = Cast<UFarmSaveGame>(UGameplayStatics::LoadGameFromSlot(FarmSaveSlotName, 0)))
		{
			PendingSave = Save;
			bWaitingForSaveChoice = true;
			if (AFarmGameState* FarmState = GetWorld()->GetGameState<AFarmGameState>())
			{
				FarmState->SetClockPaused(true);
			}
			UE_LOG(LogFarmGame, Log, TEXT("Save found (day %d at %.2f, %d plants, %d players) - waiting for host choice"),
				Save->Day, Save->TimeOfDay, Save->Plants.Num(), Save->Players.Num());

			// The host's controller may already exist (standalone spawns the player before BeginPlay):
			// release the mouse right away so the prompt buttons are clickable. Controllers created
			// later get the same input mode in HandleStartingNewPlayer.
			SetHostChoiceInputMode(true);
		}
	}

	if (AutoSaveIntervalSeconds > 0.f && GetWorld())
	{
		GetWorldTimerManager().SetTimer(AutoSaveTimerHandle, this, &AFarmGameMode::AutoSaveTick, AutoSaveIntervalSeconds, true, AutoSaveIntervalSeconds);
	}

	// Dev launch option for automated visual checks:
	//   -FarmScreenshot=C:\path\shot.png [-FarmScreenshotDelay=5] [-FarmShotYaw=40] [-FarmShotPitch=-15] [-FarmScreenshotQuit]
	FString CmdScreenshotPath;
	if (FParse::Value(FCommandLine::Get(), TEXT("FarmScreenshot="), CmdScreenshotPath) && !CmdScreenshotPath.IsEmpty())
	{
		DevScreenshotPath = CmdScreenshotPath;
		bQuitAfterDevScreenshot = FParse::Param(FCommandLine::Get(), TEXT("FarmScreenshotQuit"));
		float ScreenshotDelay = 5.f;
		FParse::Value(FCommandLine::Get(), TEXT("FarmScreenshotDelay="), ScreenshotDelay);
		GetWorldTimerManager().SetTimer(DevScreenshotTimerHandle, this, &AFarmGameMode::TakeDevScreenshot, FMath::Max(0.2f, ScreenshotDelay), false);
	}
}

void AFarmGameMode::TakeDevScreenshot()
{
	// Optional camera angle overrides for the shot (degrees), applied to the host's view first.
	float ShotYawOffset = 0.f;
	float ShotPitch = 0.f;
	const bool bHasYaw = FParse::Value(FCommandLine::Get(), TEXT("FarmShotYaw="), ShotYawOffset);
	const bool bHasPitch = FParse::Value(FCommandLine::Get(), TEXT("FarmShotPitch="), ShotPitch);

	if ((bHasYaw || bHasPitch) && GetWorld())
	{
		for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController() && PC->GetPawn())
			{
				FRotator ViewRotation = PC->GetControlRotation();
				if (bHasYaw)
				{
					ViewRotation.Yaw += ShotYawOffset;
				}
				if (bHasPitch)
				{
					ViewRotation.Pitch = ShotPitch;
				}
				PC->SetControlRotation(ViewRotation);
			}
		}
	}

	if (GetWorld())
	{
		FTimerHandle CaptureTimer;
		GetWorldTimerManager().SetTimer(CaptureTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			FScreenshotRequest::RequestScreenshot(DevScreenshotPath, true, false);
			UE_LOG(LogFarmGame, Log, TEXT("Dev screenshot requested: %s"), *DevScreenshotPath);

			if (bQuitAfterDevScreenshot && GetWorld())
			{
				FTimerHandle QuitTimer;
				GetWorldTimerManager().SetTimer(QuitTimer, this, &AFarmGameMode::QuitAfterDevScreenshot, 2.5f, false);
			}
		}), 0.6f, false);
	}
}

void AFarmGameMode::QuitAfterDevScreenshot()
{
	FPlatformMisc::RequestExitWithStatus(false, 0);
}

void AFarmGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// While the save prompt is up the mouse must stay free: if the viewport captured it
	// (e.g. the player clicked the game window), release it again so the buttons stay clickable.
	if (bWaitingForSaveChoice && GetWorld())
	{
		for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController() && !PC->bShowMouseCursor)
			{
				SetHostChoiceInputMode(true);
			}
		}
	}
}

void AFarmGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Best-effort save when the host closes the game or stops PIE.
	if (HasAuthority() && !bWaitingForSaveChoice)
	{
		SaveGame();
	}

	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(AutoSaveTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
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

	// A player joining after the host already chose "Devam et" gets their saved money/inventory/position.
	for (const FFarmPlayerSaveData& Data : PlayerData)
	{
		if (Data.PlayerSlot == Character->PlayerSlot)
		{
			ApplyPlayerSave(Character, Data);
			break;
		}
	}

	// The host chooses Continue / New game with the mouse on the HUD prompt.
	if (bWaitingForSaveChoice && NewPlayer->IsLocalController())
	{
		SetHostChoiceInputMode(true);
	}
}

FString AFarmGameMode::GetPendingSaveSummary() const
{
	if (!PendingSave)
	{
		return FString();
	}

	const int32 TotalMinutes = FMath::FloorToInt(PendingSave->TimeOfDay * 60.f) % (24 * 60);
	return FString::Printf(TEXT("Gun %d   %02d:%02d   -   %d bitki, %d oyuncu"),
		PendingSave->Day, TotalMinutes / 60, TotalMinutes % 60, PendingSave->Plants.Num(), PendingSave->Players.Num());
}

void AFarmGameMode::RequestContinueGame()
{
	if (!HasAuthority() || !bWaitingForSaveChoice)
	{
		return;
	}

	bWaitingForSaveChoice = false;
	SetHostChoiceInputMode(false);

	UFarmSaveGame* Save = PendingSave;
	PendingSave = nullptr;
	if (!Save)
	{
		Save = Cast<UFarmSaveGame>(UGameplayStatics::LoadGameFromSlot(FarmSaveSlotName, 0));
	}

	if (Save)
	{
		ApplySaveGame(Save);
		NotifyAllPlayers(FString::Printf(TEXT("Kayit yuklendi: Gun %d"), Save->Day), FLinearColor(0.7f, 0.85f, 1.f));
	}
	else
	{
		if (AFarmGameState* FarmState = GetWorld() ? GetWorld()->GetGameState<AFarmGameState>() : nullptr)
		{
			FarmState->SetClockPaused(false);
		}
	}
}

void AFarmGameMode::RequestNewGame()
{
	if (!HasAuthority() || !bWaitingForSaveChoice)
	{
		return;
	}

	bWaitingForSaveChoice = false;
	PendingSave = nullptr;
	PlayerData.Reset();
	UGameplayStatics::DeleteGameInSlot(FarmSaveSlotName, 0);

	if (AFarmGameState* FarmState = GetWorld() ? GetWorld()->GetGameState<AFarmGameState>() : nullptr)
	{
		FarmState->ResetToNewGame();
	}

	DestroyAllPlants();
	for (AFarmPlot* Plot : FarmPlots)
	{
		if (Plot)
		{
			Plot->ResetOccupancy();
		}
	}

	// Reset every connected player to a fresh farm: 0 money, starting seeds, front of their plot.
	for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
	{
		APlayerController* PC = It->Get();
		AFarmCharacter* Character = PC ? Cast<AFarmCharacter>(PC->GetPawn()) : nullptr;
		if (!Character)
		{
			continue;
		}

		Character->ResetForNewGame();
		if (AFarmPlot* Plot = Character->MyPlot)
		{
			Character->SetActorLocation(Plot->GetActorLocation() + FVector(0.f, -760.f, 110.f), false, nullptr, ETeleportType::TeleportPhysics);
			Character->SetActorRotation(FRotator(0.f, 90.f, 0.f));
			PC->ClientSetRotation(FRotator(0.f, 90.f, 0.f), true);
		}
	}

	SetHostChoiceInputMode(false);
	NotifyAllPlayers(TEXT("Yeni oyun basladi!"), FLinearColor(0.7f, 0.85f, 1.f));
	UE_LOG(LogFarmGame, Log, TEXT("New game started - old save deleted"));
}

bool AFarmGameMode::SaveGame()
{
	if (!HasAuthority() || bWaitingForSaveChoice || !GetWorld())
	{
		return false;
	}

	AFarmGameState* FarmState = GetWorld()->GetGameState<AFarmGameState>();
	if (!FarmState)
	{
		return false;
	}

	UFarmSaveGame* Save = NewObject<UFarmSaveGame>(this);
	Save->Version = UFarmSaveGame::CurrentVersion;
	Save->Day = FarmState->Day;
	Save->TimeOfDay = FarmState->TimeOfDay;

	// Plants: sync each one to the current day first so sleeping -> save stores the grown state.
	for (TActorIterator<APlant> It(GetWorld()); It; ++It)
	{
		APlant* Plant = *It;
		if (!Plant || Plant->GetPlotIndex() < 0)
		{
			continue;
		}

		Plant->SyncToCurrentDay();

		FFarmPlantSaveData Data;
		Data.PlantClass = Plant->GetClass();
		Data.PlotIndex = Plant->GetPlotIndex();
		Data.Cell = Plant->GetCell();
		Data.PlanterSlot = Plant->GetPlanterSlot();
		Data.GrowthStage = Plant->GetGrowthStage();
		Data.bHarvested = Plant->IsHarvested();
		Data.StageDays = Plant->GetStageDays();
		Data.HarvestedDays = Plant->GetHarvestedDays();
		Data.LastSeenDay = Plant->GetLastSeenDay();
		Save->Plants.Add(Data);
	}

	// Players: refresh the entries of connected players, keep the saved data of slots that are offline.
	for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
	{
		AFarmCharacter* Character = It->Get() ? Cast<AFarmCharacter>(It->Get()->GetPawn()) : nullptr;
		if (!Character)
		{
			continue;
		}

		const FFarmPlayerSaveData NewData = CapturePlayerSave(Character);
		bool bReplaced = false;
		for (FFarmPlayerSaveData& Existing : PlayerData)
		{
			if (Existing.PlayerSlot == NewData.PlayerSlot)
			{
				Existing = NewData;
				bReplaced = true;
				break;
			}
		}

		if (!bReplaced)
		{
			PlayerData.Add(NewData);
		}
	}
	Save->Players = PlayerData;

	if (UGameplayStatics::SaveGameToSlot(Save, FarmSaveSlotName, 0))
	{
		UE_LOG(LogFarmGame, Log, TEXT("Game saved: day %d at %.2f, %d plants, %d players"),
			Save->Day, Save->TimeOfDay, Save->Plants.Num(), Save->Players.Num());
		return true;
	}

	UE_LOG(LogFarmGame, Error, TEXT("Failed to save game to slot %s"), FarmSaveSlotName);
	return false;
}

void AFarmGameMode::ApplySaveGame(UFarmSaveGame* Save)
{
	if (!Save || !GetWorld())
	{
		return;
	}

	if (AFarmGameState* FarmState = GetWorld()->GetGameState<AFarmGameState>())
	{
		FarmState->SetClockPaused(false);
		FarmState->RestoreTime(Save->Day, Save->TimeOfDay);
	}

	DestroyAllPlants();
	if (FarmPlots.Num() == 0)
	{
		CollectFarmPlots();
	}
	for (AFarmPlot* Plot : FarmPlots)
	{
		if (Plot)
		{
			Plot->ResetOccupancy();
		}
	}

	for (const FFarmPlantSaveData& PlantData : Save->Plants)
	{
		SpawnSavedPlant(PlantData);
	}

	PlayerData = Save->Players;

	// Apply the saved player data to everyone who is already connected (the host, plus any early joiner).
	for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
	{
		AFarmCharacter* Character = It->Get() ? Cast<AFarmCharacter>(It->Get()->GetPawn()) : nullptr;
		if (!Character)
		{
			continue;
		}

		for (const FFarmPlayerSaveData& Data : PlayerData)
		{
			if (Data.PlayerSlot == Character->PlayerSlot)
			{
				ApplyPlayerSave(Character, Data);
				break;
			}
		}
	}

	UE_LOG(LogFarmGame, Log, TEXT("Game loaded: day %d at %.2f, %d plants, %d saved players"),
		Save->Day, Save->TimeOfDay, Save->Plants.Num(), Save->Players.Num());
}

void AFarmGameMode::ApplyPlayerSave(AFarmCharacter* Character, const FFarmPlayerSaveData& Data)
{
	if (!Character)
	{
		return;
	}

	Character->Money = FMath::Max(0, Data.Money);
	if (UInventoryComponent* Inventory = Character->GetInventory())
	{
		Inventory->ClearItems();
		for (const FInventoryItem& Item : Data.Inventory)
		{
			if (!Item.ItemName.IsNone() && Item.Count > 0)
			{
				Inventory->AddItem(Item.ItemName, Item.Count);
			}
		}
	}
	Character->SelectedHotbarSlot = FMath::Clamp(Data.SelectedHotbarSlot, 0, FMath::Max(0, Character->GetHotbarNum() - 1));

	if (Data.bHasLocation && Data.Location.Z > -500.f)
	{
		Character->SetActorLocation(Data.Location, false, nullptr, ETeleportType::TeleportPhysics);
	}

	if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
	{
		if (PC->IsLocalController())
		{
			PC->SetControlRotation(Data.ControlRotation);
		}
		else
		{
			PC->ClientSetRotation(Data.ControlRotation, true);
		}
	}
}

FFarmPlayerSaveData AFarmGameMode::CapturePlayerSave(const AFarmCharacter* Character) const
{
	FFarmPlayerSaveData Data;
	if (!Character)
	{
		return Data;
	}

	Data.PlayerSlot = Character->PlayerSlot;
	Data.Money = Character->Money;
	if (const UInventoryComponent* Inventory = Character->GetInventory())
	{
		Data.Inventory = Inventory->GetItems();
	}
	Data.SelectedHotbarSlot = Character->SelectedHotbarSlot;
	Data.Location = Character->GetActorLocation();
	Data.bHasLocation = true;
	if (const APlayerController* PC = Cast<APlayerController>(Character->GetController()))
	{
		Data.ControlRotation = PC->GetControlRotation();
	}
	return Data;
}

void AFarmGameMode::SpawnSavedPlant(const FFarmPlantSaveData& Data)
{
	if (!Data.PlantClass || !GetWorld())
	{
		return;
	}

	AFarmPlot* Plot = nullptr;
	for (AFarmPlot* Candidate : FarmPlots)
	{
		if (Candidate && Candidate->PlotIndex == Data.PlotIndex)
		{
			Plot = Candidate;
			break;
		}
	}

	if (!Plot)
	{
		UE_LOG(LogFarmGame, Warning, TEXT("Saved plant skipped: plot %d not found"), Data.PlotIndex);
		return;
	}

	if (Plot->IsCellOccupied(Data.Cell))
	{
		UE_LOG(LogFarmGame, Warning, TEXT("Saved plant skipped: plot %d cell %d,%d is already occupied"), Data.PlotIndex, Data.Cell.X, Data.Cell.Y);
		return;
	}

	Plot->OccupyCell(Data.Cell);
	const FVector Location = Plot->CellToWorld(Data.Cell, Plot->GetActorLocation().Z);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	APlant* Plant = GetWorld()->SpawnActor<APlant>(Data.PlantClass, Location, FRotator::ZeroRotator, Params);
	if (!Plant)
	{
		return;
	}

	Plant->SetPlotCell(Data.PlotIndex, Data.Cell);
	Plant->SetPlanterSlot(Data.PlanterSlot);
	Plant->RestoreState(Data.GrowthStage, Data.bHarvested, Data.StageDays, Data.HarvestedDays, Data.LastSeenDay);

	UE_LOG(LogFarmGame, Log, TEXT("Restored %s at plot %d cell %d,%d (stage %d, harvested %d, owner slot %d)"),
		*GetNameSafe(Plant), Data.PlotIndex, Data.Cell.X, Data.Cell.Y, Data.GrowthStage, Data.bHarvested ? 1 : 0, Data.PlanterSlot);
}

void AFarmGameMode::DestroyAllPlants()
{
	TArray<APlant*> Plants;
	for (TActorIterator<APlant> It(GetWorld()); It; ++It)
	{
		Plants.Add(*It);
	}

	for (APlant* Plant : Plants)
	{
		if (Plant)
		{
			Plant->Destroy();
		}
	}
}

void AFarmGameMode::SetHostChoiceInputMode(bool bChoosing)
{
	if (!GetWorld())
	{
		return;
	}

	for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || !PC->IsLocalController())
		{
			continue;
		}

		PC->SetShowMouseCursor(bChoosing);
		if (bChoosing)
		{
			FInputModeUIOnly Mode;
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PC->SetInputMode(Mode);
		}
		else
		{
			PC->SetInputMode(FInputModeGameOnly());
		}
	}
}

void AFarmGameMode::NotifyAllPlayers(const FString& Message, FLinearColor Color)
{
	if (!GetWorld())
	{
		return;
	}

	for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
	{
		APlayerController* PC = It->Get();
		AFarmCharacter* Character = PC ? Cast<AFarmCharacter>(PC->GetPawn()) : nullptr;
		if (Character)
		{
			Character->ClientNotify(Message, Color);
		}
	}
}

void AFarmGameMode::AutoSaveTick()
{
	if (HasAuthority() && !bWaitingForSaveChoice)
	{
		SaveGame();
	}
}

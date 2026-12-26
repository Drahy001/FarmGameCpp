// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmGameMode.h"
#include "FarmCharacter.h"
#include "FarmGame.h"
#include "FarmGameState.h"
#include "FarmHUD.h"
#include "FarmPlot.h"
#include "InventoryComponent.h"
#include "PlacedProp.h"
#include "Plant/Plant.h"
#include "ResourceNode.h"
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

	// Needed for the save prompt mouse guard and the periodic player state capture in Tick
	PrimaryActorTick.bCanEverTick = true;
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
	// Optional camera overrides for the shot: -FarmShotYaw=deg / -FarmShotPitch=deg (relative to the
	// host's current view) and -FarmShotX= / -FarmShotY= / -FarmShotZ= (teleport the host pawn).
	float ShotYawOffset = 0.f;
	float ShotPitch = 0.f;
	float ShotX = 0.f;
	float ShotY = 0.f;
	float ShotZ = 0.f;
	const bool bHasYaw = FParse::Value(FCommandLine::Get(), TEXT("FarmShotYaw="), ShotYawOffset);
	const bool bHasPitch = FParse::Value(FCommandLine::Get(), TEXT("FarmShotPitch="), ShotPitch);
	const bool bHasX = FParse::Value(FCommandLine::Get(), TEXT("FarmShotX="), ShotX);
	const bool bHasY = FParse::Value(FCommandLine::Get(), TEXT("FarmShotY="), ShotY);
	const bool bHasZ = FParse::Value(FCommandLine::Get(), TEXT("FarmShotZ="), ShotZ);

	if ((bHasYaw || bHasPitch || bHasX || bHasY || bHasZ) && GetWorld())
	{
		for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController() && PC->GetPawn())
			{
				if (bHasX || bHasY || bHasZ)
				{
					FVector Location = PC->GetPawn()->GetActorLocation();
					if (bHasX)
					{
						Location.X = ShotX;
					}
					if (bHasY)
					{
						Location.Y = ShotY;
					}
					if (bHasZ)
					{
						Location.Z = ShotZ;
					}
					PC->GetPawn()->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
				}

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

	// Keep the save buffer up to date while playing: if the game window is closed the player pawn
	// may already be gone when EndPlay runs, so the last known state must be in PlayerData.
	if (HasAuthority() && GetWorld() && !bWaitingForSaveChoice)
	{
		PlayerStateSyncAccumulator += DeltaSeconds;
		if (PlayerStateSyncAccumulator >= 1.5f)
		{
			PlayerStateSyncAccumulator = 0.f;
			for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
			{
				if (AFarmCharacter* Character = It->Get() ? Cast<AFarmCharacter>(It->Get()->GetPawn()) : nullptr)
				{
					StorePlayerState(Character);
				}
			}
		}
	}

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

void AFarmGameMode::Logout(AController* Exiting)
{
	// Closing the game window logs the local player out before the world EndPlay save runs:
	// capture the player's state here so money / inventory / upgrades are not lost.
	if (HasAuthority())
	{
		if (AFarmCharacter* Character = Exiting ? Cast<AFarmCharacter>(Exiting->GetPawn()) : nullptr)
		{
			StorePlayerState(Character);
			UE_LOG(LogFarmGame, Log, TEXT("Logout: captured state of slot %d"), Character->PlayerSlot);
		}
	}
	Super::Logout(Exiting);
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
	if (AFarmPlot* Plot = FindPlotByIndex(Slot))
	{
		Character->SetFarmPlot(Plot, Slot);
		Plot->SetOwnerSlot(Slot);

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
	DestroyPlacedProps();
	DestroyExtraPlots();
	for (AFarmPlot* Plot : FarmPlots)
	{
		if (Plot)
		{
			Plot->ResetOccupancy();
			Plot->ResetUpgrades();
		}
	}
	ResetResourceNodes();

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
		Data.bFastGrowth = Plant->HasFastGrowth();
		Data.bAutoHarvest = Plant->HasAutoHarvest();
		Data.bWatered = Plant->IsWatered();
		Data.bThirsty = Plant->IsThirsty();
		Save->Plants.Add(Data);
	}

	// Resource nodes (trees / rocks): remaining hits and depletion so reloads keep the state of the day.
	for (TActorIterator<AResourceNode> It(GetWorld()); It; ++It)
	{
		const AResourceNode* Node = *It;
		if (!Node)
		{
			continue;
		}

		FResourceNodeSaveData Data;
		Data.NodeIndex = Node->NodeIndex;
		Data.HitsRemaining = Node->GetHitsRemaining();
		Data.bDepleted = Node->IsDepleted();
		Data.DepletedDay = Node->GetDepletedDay();
		Save->Nodes.Add(Data);
	}

	// Co-op order of the current day.
	if (const AFarmGameState* OrderState = GetWorld()->GetGameState<AFarmGameState>())
	{
		Save->OrderDay = OrderState->CurrentOrder.OrderDay;
		Save->bOrderDone = OrderState->CurrentOrder.bDone;
	}

	// Player-built props (tables, chairs, fences, crates, lamps).
	for (TActorIterator<APlacedProp> It(GetWorld()); It; ++It)
	{
		const APlacedProp* Prop = *It;
		if (!Prop || Prop->PropId.IsNone())
		{
			continue;
		}

		FFarmPlacedPropSaveData Data;
		Data.PropId = Prop->PropId;
		Data.Location = Prop->GetActorLocation();
		Data.Rotation = Prop->GetActorRotation();
		Data.bLampOn = Prop->IsLampOn();
		if (const UInventoryComponent* Storage = Prop->GetStorage())
		{
			Data.Storage = Storage->GetItems();
		}
		Save->PlacedProps.Add(Data);
	}

	// Players: refresh the entries of connected players, keep the saved data of slots that are offline.
	for (FConstPlayerControllerIterator It(GetWorld()->GetPlayerControllerIterator()); It; ++It)
	{
		AFarmCharacter* Character = It->Get() ? Cast<AFarmCharacter>(It->Get()->GetPawn()) : nullptr;
		if (Character)
		{
			StorePlayerState(Character);
		}
	}
	Save->Players = PlayerData;

	if (UGameplayStatics::SaveGameToSlot(Save, FarmSaveSlotName, 0))
	{
		UE_LOG(LogFarmGame, Log, TEXT("Game saved: day %d at %.2f, %d plants, %d built props, %d players"),
			Save->Day, Save->TimeOfDay, Save->Plants.Num(), Save->PlacedProps.Num(), Save->Players.Num());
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
		FarmState->RestoreOrder(Save->OrderDay, Save->bOrderDone);
	}

	DestroyAllPlants();
	DestroyPlacedProps();
	DestroyExtraPlots();
	if (FarmPlots.Num() == 0)
	{
		CollectFarmPlots();
	}

	// Bring back unlocked extra plots first so saved plants on them find their plot.
	for (const FFarmPlayerSaveData& Data : Save->Players)
	{
		if (Data.bHasExtraPlot)
		{
			EnsureExtraPlot(Data.PlayerSlot);
		}
	}

	for (AFarmPlot* Plot : FarmPlots)
	{
		if (Plot)
		{
			Plot->ResetOccupancy();
		}
	}

	// Apply saved plot upgrades (fence / expanded soil) before the plants are placed.
	for (const FFarmPlayerSaveData& Data : Save->Players)
	{
		if (AFarmPlot* Plot = FindPlotByIndex(Data.PlayerSlot))
		{
			Plot->SetOwnerSlot(Data.PlayerSlot);
			Plot->SetFenced(Data.bFenced);
			Plot->SetPlotSize(Data.PlotLevel > 0 ? 1400.f : 1000.f);
		}
	}

	for (const FFarmPlantSaveData& PlantData : Save->Plants)
	{
		SpawnSavedPlant(PlantData);
	}

	// Resource nodes: full first, then the saved depletion state.
	ResetResourceNodes();
	for (const FResourceNodeSaveData& NodeData : Save->Nodes)
	{
		for (TActorIterator<AResourceNode> It(GetWorld()); It; ++It)
		{
			if (It->NodeIndex == NodeData.NodeIndex)
			{
				It->RestoreState(NodeData.HitsRemaining, NodeData.bDepleted, NodeData.DepletedDay);
				break;
			}
		}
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

	// Rebuild the saved player-made props.
	for (const FFarmPlacedPropSaveData& PropData : Save->PlacedProps)
	{
		if (PropData.PropId.IsNone() || !APlacedProp::GetPropMesh(PropData.PropId))
		{
			continue;
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (APlacedProp* Prop = GetWorld()->SpawnActor<APlacedProp>(APlacedProp::StaticClass(), PropData.Location, PropData.Rotation, Params))
		{
			Prop->InitProp(PropData.PropId);
			Prop->SetLampOn(PropData.bLampOn);
			if (UInventoryComponent* Storage = Prop->GetStorage())
			{
				for (const FInventoryItem& Item : PropData.Storage)
				{
					Storage->AddItem(Item.ItemName, Item.Count);
				}
			}
		}
	}

	UE_LOG(LogFarmGame, Log, TEXT("Game loaded: day %d at %.2f, %d plants, %d built props, %d saved players"),
		Save->Day, Save->TimeOfDay, Save->Plants.Num(), Save->PlacedProps.Num(), Save->Players.Num());
}

void AFarmGameMode::ApplyPlayerSave(AFarmCharacter* Character, const FFarmPlayerSaveData& Data)
{
	if (!Character)
	{
		return;
	}

	Character->Money = FMath::Max(0, Data.Money);
	Character->WaterTank = FMath::Clamp(Data.WaterTank, 0, AFarmCharacter::MaxWaterTank);
	Character->FarmXP = FMath::Max(0, Data.FarmXP);
	Character->HarvestCount = FMath::Max(0, Data.HarvestCount);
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

	// Workshop upgrades: tools + unlocked extra plot.
	Character->bFastGrowth = Data.bFastGrowth;
	Character->bAutoHarvest = Data.bAutoHarvest;
	Character->bHasExtraPlot = Data.bHasExtraPlot;
	UE_LOG(LogFarmGame, Log, TEXT("Applied save for slot %d: money %d, fenced %d, plotLevel %d, fast %d, auto %d, extraPlot %d"),
		Data.PlayerSlot, Character->Money, Data.bFenced ? 1 : 0, Data.PlotLevel, Data.bFastGrowth ? 1 : 0, Data.bAutoHarvest ? 1 : 0, Data.bHasExtraPlot ? 1 : 0);
	if (Data.bHasExtraPlot)
	{
		EnsureExtraPlot(Data.PlayerSlot);
	}

	// Plot upgrades (the main plot of this player is PlotIndex == PlayerSlot).
	AFarmPlot* Plot = Character->MyPlot;
	if (!Plot)
	{
		Plot = FindPlotByIndex(Data.PlayerSlot);
	}
	if (Plot)
	{
		Plot->SetOwnerSlot(Data.PlayerSlot);
		Plot->SetFenced(Data.bFenced);
		Plot->SetPlotSize(Data.PlotLevel > 0 ? 1400.f : 1000.f);
	}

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
	Data.WaterTank = Character->WaterTank;
	Data.FarmXP = Character->FarmXP;
	Data.HarvestCount = Character->HarvestCount;
	if (const UInventoryComponent* Inventory = Character->GetInventory())
	{
		Data.Inventory = Inventory->GetItems();
	}
	Data.SelectedHotbarSlot = Character->SelectedHotbarSlot;
	Data.bFastGrowth = Character->bFastGrowth;
	Data.bAutoHarvest = Character->bAutoHarvest;
	Data.bHasExtraPlot = Character->bHasExtraPlot;
	const AFarmPlot* Plot = Character->MyPlot;
	if (!Plot)
	{
		Plot = FindPlotByIndex(Character->PlayerSlot);
	}
	if (Plot)
	{
		Data.bFenced = Plot->IsFenced();
		Data.PlotLevel = Plot->GetPlotSize() > 1100.f ? 1 : 0;
	}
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
	Plant->SetFastGrowth(Data.bFastGrowth);
	Plant->SetAutoHarvest(Data.bAutoHarvest);
	Plant->RestoreWaterState(Data.bWatered, Data.bThirsty);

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

AFarmPlot* AFarmGameMode::FindPlotByIndex(int32 PlotIndex) const
{
	for (AFarmPlot* Plot : FarmPlots)
	{
		if (Plot && Plot->PlotIndex == PlotIndex)
		{
			return Plot;
		}
	}
	return nullptr;
}

AFarmPlot* AFarmGameMode::EnsureExtraPlot(int32 PlayerSlot)
{
	if (!HasAuthority() || !GetWorld())
	{
		return nullptr;
	}

	if (FarmPlots.Num() == 0)
	{
		CollectFarmPlots();
	}

	const int32 PlotIndex = 2 + PlayerSlot;
	if (AFarmPlot* Existing = FindPlotByIndex(PlotIndex))
	{
		if (Existing->GetOwnerSlot() < 0)
		{
			Existing->SetOwnerSlot(PlayerSlot);
		}
		return Existing;
	}

	// East side for player 1 (slot 0), west side for player 2 (slot 1).
	const FVector Location = PlayerSlot == 0 ? FVector(2700.f, 500.f, 1.f) : FVector(-2700.f, 500.f, 1.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFarmPlot* NewPlot = GetWorld()->SpawnActor<AFarmPlot>(AFarmPlot::StaticClass(), Location, FRotator::ZeroRotator, Params);
	if (!NewPlot)
	{
		UE_LOG(LogFarmGame, Warning, TEXT("EnsureExtraPlot: spawn failed for slot %d"), PlayerSlot);
		return nullptr;
	}

	// SpawnActor may nudge the Z if the soil slab overlaps the ground; pin the surface exactly at Z = 1.
	NewPlot->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	NewPlot->PlotIndex = PlotIndex;
	NewPlot->SetOwnerSlot(PlayerSlot);
	FarmPlots.Add(NewPlot);
	UE_LOG(LogFarmGame, Log, TEXT("Extra plot %d unlocked for slot %d at %s"), PlotIndex, PlayerSlot, *Location.ToString());
	return NewPlot;
}

void AFarmGameMode::DestroyExtraPlots()
{
	TArray<AFarmPlot*> ToDestroy;
	for (AFarmPlot* Plot : FarmPlots)
	{
		if (Plot && Plot->PlotIndex >= 2)
		{
			ToDestroy.Add(Plot);
		}
	}

	for (AFarmPlot* Plot : ToDestroy)
	{
		FarmPlots.Remove(Plot);
		if (Plot)
		{
			Plot->Destroy();
		}
	}
}

void AFarmGameMode::ResetResourceNodes()
{
	if (!GetWorld())
	{
		return;
	}

	for (TActorIterator<AResourceNode> It(GetWorld()); It; ++It)
	{
		if (*It)
		{
			It->ResetNode();
		}
	}
}

void AFarmGameMode::DestroyPlacedProps()
{
	if (!GetWorld())
	{
		return;
	}

	TArray<APlacedProp*> Props;
	for (TActorIterator<APlacedProp> It(GetWorld()); It; ++It)
	{
		Props.Add(*It);
	}

	for (APlacedProp* Prop : Props)
	{
		if (Prop)
		{
			Prop->Destroy();
		}
	}
}

void AFarmGameMode::StorePlayerState(const AFarmCharacter* Character)
{
	if (!Character)
	{
		return;
	}

	const FFarmPlayerSaveData NewData = CapturePlayerSave(Character);
	for (FFarmPlayerSaveData& Existing : PlayerData)
	{
		if (Existing.PlayerSlot == NewData.PlayerSlot)
		{
			Existing = NewData;
			return;
		}
	}
	PlayerData.Add(NewData);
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

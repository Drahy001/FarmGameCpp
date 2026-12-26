// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmCharacter.h"
#include "FarmGame.h"
#include "FarmGameMode.h"
#include "FarmItems.h"
#include "FarmGameState.h"
#include "FarmPlot.h"
#include "InventoryComponent.h"
#include "PlacedProp.h"
#include "Plant/Plant.h"
#include "Plant/Rose.h"
#include "Plant/Crops.h"
#include "ResourceNode.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

AFarmCharacter::AFarmCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(34.f, 96.f);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	FirstPersonCamera->bUsePawnControlRotation = true;

	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));

	// Seed hotbar: keys 1-5, Q and E (slot order = the seed list in the HUD)
	Hotbar.Add(FHotbarSlot(SeedItemName, ARose::StaticClass()));
	Hotbar.Add(FHotbarSlot(FName("WheatSeed"), AWheatPlant::StaticClass()));
	Hotbar.Add(FHotbarSlot(FName("CornSeed"), ACornPlant::StaticClass()));
	Hotbar.Add(FHotbarSlot(FName("TomatoSeed"), ATomatoPlant::StaticClass()));
	Hotbar.Add(FHotbarSlot(FName("StrawberrySeed"), AStrawberryPlant::StaticClass()));
	Hotbar.Add(FHotbarSlot(FName("PumpkinSeed"), APumpkinPlant::StaticClass()));
	Hotbar.Add(FHotbarSlot(FName("SunflowerSeed"), ASunflowerPlant::StaticClass()));

	// Ghost preview of the selected build item (only shown on the locally controlled player)
	BuildPreview = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BuildPreview"));
	BuildPreview->SetupAttachment(GetCapsuleComponent());
	BuildPreview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BuildPreview->SetGenerateOverlapEvents(false);
	BuildPreview->SetCanEverAffectNavigation(false);
	BuildPreview->SetCastShadow(false);
	BuildPreview->SetVisibility(false);
	BuildPreview->SetUsingAbsoluteLocation(true);
	BuildPreview->SetUsingAbsoluteRotation(true);
	BuildPreview->SetUsingAbsoluteScale(true);

	bUseControllerRotationYaw = true;
	PrimaryActorTick.bCanEverTick = true;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = 400.f;
	Movement->JumpZVelocity = 420.f;
	Movement->AirControl = 0.35f;

	bReplicates = true;
	Money = 0;
}

void AFarmCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Give starting seeds on the server. They are inventory items, replicated like any other item.
	if (HasAuthority())
	{
		GrantStartingItems();
	}
}

void AFarmCharacter::GrantStartingItems()
{
	if (!Inventory)
	{
		return;
	}

	if (StartingSeedCount > 0)
	{
		Inventory->AddItem(SeedItemName, StartingSeedCount);
	}
	// Every other seed type starts with a small pack so each crop can be tried right away.
	for (int32 SlotIndex = 1; SlotIndex < Hotbar.Num(); ++SlotIndex)
	{
		Inventory->AddItem(Hotbar[SlotIndex].SeedItemName, 3);
	}
}

void AFarmCharacter::AddFarmXP(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0)
	{
		return;
	}

	const int32 OldLevel = GetFarmLevel();
	FarmXP += Amount;
	const int32 NewLevel = GetFarmLevel();
	if (NewLevel > OldLevel)
	{
		ClientNotify(FString::Printf(TEXT("Seviye %d! Yeni tarifler acilabilir."), NewLevel), FLinearColor(1.f, 0.9f, 0.4f));
		UE_LOG(LogFarmGame, Log, TEXT("%s reached farm level %d (xp %d)"), *GetName(), NewLevel, FarmXP);
	}
}

int32 AFarmCharacter::GetItemSellPrice(FName ItemName) const
{
	return FarmItems::GetSellPrice(ItemName);
}

void AFarmCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Keep the player's state in the GameMode save buffer when the player or world goes away
	// (e.g. closing the window), so the EndPlay save still contains this player.
	if (HasAuthority())
	{
		if (AFarmGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AFarmGameMode>() : nullptr)
		{
			GameMode->StorePlayerState(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AFarmCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFarmCharacter, Money);
	DOREPLIFETIME(AFarmCharacter, PlayerSlot);
	DOREPLIFETIME(AFarmCharacter, SelectedHotbarSlot);
	DOREPLIFETIME(AFarmCharacter, SelectedBuildSlot);
	DOREPLIFETIME(AFarmCharacter, bFastGrowth);
	DOREPLIFETIME(AFarmCharacter, bAutoHarvest);
	DOREPLIFETIME(AFarmCharacter, bHasExtraPlot);
	DOREPLIFETIME(AFarmCharacter, WaterTank);
	DOREPLIFETIME(AFarmCharacter, FarmXP);
	DOREPLIFETIME(AFarmCharacter, HarvestCount);
}

void AFarmCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsLocallyControlled())
	{
		UpdateBuildPreview();
	}
}

AFarmCharacter* AFarmCharacter::FindBySlot(UWorld* World, int32 Slot)
{
	if (!World)
	{
		return nullptr;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AFarmCharacter* Character = It->Get() ? Cast<AFarmCharacter>(It->Get()->GetPawn()) : nullptr;
		if (Character && Character->PlayerSlot == Slot)
		{
			return Character;
		}
	}

	return nullptr;
}

const TArray<FName>& AFarmCharacter::GetBuildItems()
{
	static TArray<FName> Items;
	if (Items.Num() == 0)
	{
		// Slot order = keys 6, 7, 8, 9, 0
		Items.Add(FName("Table"));
		Items.Add(FName("Chair"));
		Items.Add(FName("Fence"));
		Items.Add(FName("Crate"));
		Items.Add(FName("Lamp"));
	}
	return Items;
}

FString AFarmCharacter::GetResourceDisplayName(FName ItemName)
{
	return FarmItems::GetDisplayName(ItemName);
}

const TArray<FCraftRecipe>& AFarmCharacter::GetCraftRecipes()
{
	static TArray<FCraftRecipe> Recipes;
	if (Recipes.Num() == 0)
	{
		auto AddRecipe = [](const TCHAR* Title, const TCHAR* Description, int32 Wood, int32 Stone, int32 Money, int32 Rose, bool bOnceOnly)
		{
			FCraftRecipe& Recipe = Recipes.AddDefaulted_GetRef();
			Recipe.Title = Title;
			Recipe.Description = Description;
			Recipe.CostWood = Wood;
			Recipe.CostStone = Stone;
			Recipe.CostMoney = Money;
			Recipe.CostRose = Rose;
			Recipe.bOnceOnly = bOnceOnly;
		};

		// Index order is the recipe id used by ServerCraft / the HUD.
		// Plot & tool upgrades
		AddRecipe(TEXT("Tarla citi"), TEXT("Tarlanin cevresine ahsap cit (dekor + sinir)"), 20, 10, 0, 0, true);
		AddRecipe(TEXT("Guberli toprak"), TEXT("Bitkiler gunde 2 kat hizli buyur ve yeniden buyur"), 20, 15, 60, 0, true);
		AddRecipe(TEXT("Otomatik hasat"), TEXT("Olgun guller her sabah otomatik toplanir"), 25, 25, 100, 0, true);
		AddRecipe(TEXT("Gul tohumu x3"), TEXT("Odun ve tastan 3 adet gul tohumu uret"), 6, 2, 0, 0, false);
		AddRecipe(TEXT("Tarla buyutme"), TEXT("Tarlani 1400 cm'ye buyut (daha fazla ekim karesi)"), 40, 30, 120, 0, true);
		AddRecipe(TEXT("Yeni tarla ac"), TEXT("Ikinci bir 10x10 m tarla ac"), 60, 40, 250, 0, true);
		// Placeable items (inventory items placed with keys 6-0)
		AddRecipe(TEXT("Masa"), TEXT("Ahsap masa (6 tusu ile yerlestir)"), 14, 0, 0, 0, false);
		AddRecipe(TEXT("Sandalye"), TEXT("Ahsap sandalye (7 tusu ile yerlestir)"), 6, 0, 0, 0, false);
		AddRecipe(TEXT("Cit (parca)"), TEXT("Tek parca ahsap cit (8 tusu ile yerlestir)"), 4, 0, 0, 0, false);
		AddRecipe(TEXT("Sandik"), TEXT("Ahsap sandik (9 tusu ile yerlestir)"), 8, 2, 0, 0, false);
		AddRecipe(TEXT("Fener"), TEXT("Isik veren fener (0 tusu ile yerlestir)"), 6, 4, 0, 0, false);
		// Flower crafting
		AddRecipe(TEXT("Gul buketi"), TEXT("3 gulden buket yap (tanesi 35 paraya satilir)"), 0, 0, 0, 3, false);
		// Watering can (key R waters plants, the well refills the tank)
		AddRecipe(TEXT("Sulama kabi"), TEXT("Bitkileri sulamak icin (R tusu). Susuz bitki yavas buyur"), 4, 2, 0, 0, true);
		// Seed pack: 2 of every crop seed
		AddRecipe(TEXT("Tohum paketi"), TEXT("Bugday, misir, domates, cilek, kabak, aycicegi tohumu (2'ser)"), 5, 2, 0, 0, false);

		// Farm level needed for each recipe (index order above)
		const int32 Levels[] = { 1, 2, 3, 1, 2, 3, 1, 1, 1, 2, 2, 1, 1, 2 };
		ensureMsgf(Recipes.Num() == UE_ARRAY_COUNT(Levels), TEXT("Recipe level table must match the recipe list"));
		for (int32 Index = 0; Index < Recipes.Num() && Index < UE_ARRAY_COUNT(Levels); ++Index)
		{
			Recipes[Index].RequiredLevel = Levels[Index];
		}
	}
	return Recipes;
}

bool AFarmCharacter::IsRecipeAlreadyOwned(int32 RecipeIndex) const
{
	switch (RecipeIndex)
	{
	case 0: return MyPlot && MyPlot->IsFenced();
	case 1: return bFastGrowth;
	case 2: return bAutoHarvest;
	case 4: return MyPlot && MyPlot->GetPlotSize() > 1100.f;
	case 5: return bHasExtraPlot;
	case 12: return Inventory && Inventory->GetItemCount(WaterCanItemName) > 0;
	default: return false;
	}
}

bool AFarmCharacter::CanAffordRecipe(int32 RecipeIndex) const
{
	const TArray<FCraftRecipe>& Recipes = GetCraftRecipes();
	if (!Recipes.IsValidIndex(RecipeIndex))
	{
		return false;
	}

	const FCraftRecipe& Recipe = Recipes[RecipeIndex];
	const UInventoryComponent* Inv = Inventory;
	if (Recipe.CostWood > 0 && (!Inv || Inv->GetItemCount(WoodItemName) < Recipe.CostWood))
	{
		return false;
	}
	if (Recipe.CostStone > 0 && (!Inv || Inv->GetItemCount(StoneItemName) < Recipe.CostStone))
	{
		return false;
	}
	if (Recipe.CostMoney > 0 && Money < Recipe.CostMoney)
	{
		return false;
	}
	if (Recipe.CostRose > 0 && (!Inv || Inv->GetItemCount(RoseItemName) < Recipe.CostRose))
	{
		return false;
	}
	return true;
}

void AFarmCharacter::RequestCraft(int32 RecipeIndex)
{
	ServerCraft(RecipeIndex);
}

void AFarmCharacter::ServerCraft_Implementation(int32 RecipeIndex)
{
	CraftRecipe(RecipeIndex);
}

bool AFarmCharacter::CraftRecipe(int32 RecipeIndex)
{
	if (!HasAuthority())
	{
		return false;
	}

	const TArray<FCraftRecipe>& Recipes = GetCraftRecipes();
	if (!Recipes.IsValidIndex(RecipeIndex))
	{
		return false;
	}

	const FCraftRecipe& Recipe = Recipes[RecipeIndex];

	if (Recipe.RequiredLevel > GetFarmLevel())
	{
		ClientNotify(FString::Printf(TEXT("Seviye %d gerekli!"), Recipe.RequiredLevel), FLinearColor::Yellow);
		return false;
	}

	if (Recipe.bOnceOnly && IsRecipeAlreadyOwned(RecipeIndex))
	{
		ClientNotify(TEXT("Bu zaten acik!"), FLinearColor::Yellow);
		UE_LOG(LogFarmGame, Log, TEXT("Craft failed: %s recipe %d (%s) already owned"), *GetName(), RecipeIndex, *Recipe.Title);
		return false;
	}

	AFarmGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AFarmGameMode>() : nullptr;
	if (RecipeIndex == 0 && !MyPlot)
	{
		ClientNotify(TEXT("Tarlan yok!"), FLinearColor::Red);
		return false;
	}
	if (RecipeIndex == 4 && !MyPlot)
	{
		ClientNotify(TEXT("Tarlan yok!"), FLinearColor::Red);
		return false;
	}
	if (RecipeIndex == 5 && (!GameMode || bHasExtraPlot))
	{
		ClientNotify(TEXT("Yeni tarla zaten acik!"), FLinearColor::Yellow);
		return false;
	}

	if (!CanAffordRecipe(RecipeIndex))
	{
		ClientNotify(TEXT("Yetersiz kaynak veya para!"), FLinearColor::Red);
		UE_LOG(LogFarmGame, Log, TEXT("Craft failed: %s cannot afford recipe %d (%s)"), *GetName(), RecipeIndex, *Recipe.Title);
		return false;
	}

	// Pay the costs.
	if (Inventory)
	{
		if (Recipe.CostWood > 0)
		{
			Inventory->RemoveItem(WoodItemName, Recipe.CostWood);
		}
		if (Recipe.CostStone > 0)
		{
			Inventory->RemoveItem(StoneItemName, Recipe.CostStone);
		}
		if (Recipe.CostRose > 0)
		{
			Inventory->RemoveItem(RoseItemName, Recipe.CostRose);
		}
	}
	Money -= Recipe.CostMoney;

	switch (RecipeIndex)
	{
	case 0:
		MyPlot->SetFenced(true);
		ClientNotify(TEXT("Cit kuruldu!"), FLinearColor(0.85f, 0.95f, 0.8f));
		break;

	case 1:
		bFastGrowth = true;
		for (TActorIterator<APlant> It(GetWorld()); It; ++It)
		{
			if (It->GetPlanterSlot() == PlayerSlot)
			{
				It->SetFastGrowth(true);
			}
		}
		ClientNotify(TEXT("Guberli toprak uygulandi!"), FLinearColor(0.85f, 0.95f, 0.8f));
		break;

	case 2:
		bAutoHarvest = true;
		for (TActorIterator<APlant> It(GetWorld()); It; ++It)
		{
			if (It->GetPlanterSlot() == PlayerSlot)
			{
				It->SetAutoHarvest(true);
			}
		}
		ClientNotify(TEXT("Otomatik hasat acildi!"), FLinearColor(0.85f, 0.95f, 0.8f));
		break;

	case 3:
		if (Inventory)
		{
			Inventory->AddItem(SeedItemName, 3);
		}
		ClientNotify(TEXT("3 gul tohumu uretildi!"), FLinearColor(0.85f, 0.95f, 0.8f));
		break;

	case 4:
		MyPlot->SetPlotSize(1400.f);
		ClientNotify(TEXT("Tarla buyutuldu!"), FLinearColor(0.85f, 0.95f, 0.8f));
		break;

	case 11:
		if (Inventory)
		{
			Inventory->AddItem(BouquetItemName, 1);
		}
		ClientNotify(TEXT("Gul buketi yapildi!"), FLinearColor(0.85f, 0.95f, 0.8f));
		break;

	case 12:
		if (Inventory)
		{
			Inventory->AddItem(WaterCanItemName, 1);
		}
		ClientNotify(TEXT("Sulama kabi hazir! Bitkiye bakip R ile sula."), FLinearColor(0.85f, 0.95f, 0.8f));
		break;

	case 13:
		if (Inventory)
		{
			for (int32 SlotIndex = 1; SlotIndex < Hotbar.Num(); ++SlotIndex)
			{
				Inventory->AddItem(Hotbar[SlotIndex].SeedItemName, 2);
			}
		}
		ClientNotify(TEXT("Tohum paketi uretildi!"), FLinearColor(0.85f, 0.95f, 0.8f));
		break;

	case 5:
		if (GameMode && GameMode->EnsureExtraPlot(PlayerSlot))
		{
			bHasExtraPlot = true;
			ClientNotify(TEXT("Yeni tarla acildi!"), FLinearColor(0.85f, 0.95f, 0.8f));
		}
		else
		{
			// Refund if the extra plot could not be spawned.
			if (Inventory)
			{
				if (Recipe.CostWood > 0)
				{
					Inventory->AddItem(WoodItemName, Recipe.CostWood);
				}
				if (Recipe.CostStone > 0)
				{
					Inventory->AddItem(StoneItemName, Recipe.CostStone);
				}
			}
			Money += Recipe.CostMoney;
			ClientNotify(TEXT("Yeni tarla acilamadi!"), FLinearColor::Red);
			UE_LOG(LogFarmGame, Warning, TEXT("Craft failed: extra plot spawn failed for %s"), *GetName());
			return false;
		}
		break;

	default:
		if (RecipeIndex >= 6 && RecipeIndex <= 10)
		{
			// Placeable build items: add one to the inventory (placed with keys 6-0).
			const int32 BuildSlot = RecipeIndex - 6;
			const TArray<FName>& BuildItems = GetBuildItems();
			if (BuildItems.IsValidIndex(BuildSlot) && Inventory)
			{
				const FName ItemId = BuildItems[BuildSlot];
				Inventory->AddItem(ItemId, 1);
				ClientNotify(FString::Printf(TEXT("%s uretildi! (%d tusu ile yerlestir)"), *GetResourceDisplayName(ItemId), 6 + BuildSlot), FLinearColor(0.85f, 0.95f, 0.8f));
			}
		}
		break;
	}

	UE_LOG(LogFarmGame, Log, TEXT("%s crafted recipe %d (%s) -> wood %d, stone %d, money %d"),
		*GetName(), RecipeIndex, *Recipe.Title,
		Inventory ? Inventory->GetItemCount(WoodItemName) : 0,
		Inventory ? Inventory->GetItemCount(StoneItemName) : 0,
		Money);
	AddFarmXP(5);
	return true;
}

void AFarmCharacter::OnInventoryPressed()
{
	ToggleInventoryMenu();
}

void AFarmCharacter::ToggleInventoryMenu()
{
	if (bInventoryMenuOpen)
	{
		CloseInventoryMenu();
	}
	else
	{
		OpenInventoryMenu();
	}
}

void AFarmCharacter::OpenInventoryMenu()
{
	if (bInventoryMenuOpen)
	{
		return;
	}

	bInventoryMenuOpen = true;
	UE_LOG(LogFarmGame, Log, TEXT("%s opened the inventory window"), *GetName());

	// Cursor stays free so the list can be scrolled and rows hovered; keyboard still goes to the game
	// (I closes the window, WASD keeps working).
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			PC->SetShowMouseCursor(true);
			FInputModeGameAndUI Mode;
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
		}
	}
}

void AFarmCharacter::CloseInventoryMenu()
{
	if (!bInventoryMenuOpen)
	{
		return;
	}

	bInventoryMenuOpen = false;
	UE_LOG(LogFarmGame, Log, TEXT("%s closed the inventory window"), *GetName());

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			const AFarmGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AFarmGameMode>() : nullptr;
			if (GameMode && GameMode->IsWaitingForSaveChoice())
			{
				return;
			}
			PC->SetShowMouseCursor(false);
			PC->SetInputMode(FInputModeGameOnly());
		}
	}
}

void AFarmCharacter::OpenCraftingMenu()
{
	bCraftingMenuOpen = true;

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			PC->SetShowMouseCursor(true);
			FInputModeUIOnly Mode;
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PC->SetInputMode(Mode);
		}
	}

	UE_LOG(LogFarmGame, Log, TEXT("%s opened the workshop panel"), *GetName());
}

void AFarmCharacter::CloseCraftingMenu()
{
	bCraftingMenuOpen = false;

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			const AFarmGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AFarmGameMode>() : nullptr;
			if (GameMode && GameMode->IsWaitingForSaveChoice())
			{
				return;
			}
			PC->SetShowMouseCursor(false);
			PC->SetInputMode(FInputModeGameOnly());
		}
	}
}

void AFarmCharacter::SetFarmPlot(AFarmPlot* Plot, int32 InPlayerSlot)
{
	MyPlot = Plot;
	PlayerSlot = InPlayerSlot;
}

FName AFarmCharacter::GetSelectedSeed() const
{
	return Hotbar.IsValidIndex(SelectedHotbarSlot) ? Hotbar[SelectedHotbarSlot].SeedItemName : NAME_None;
}

void AFarmCharacter::ResetForNewGame()
{
	if (!HasAuthority())
	{
		return;
	}

	Money = 0;
	SelectedHotbarSlot = 0;
	SelectedBuildSlot = -1;
	if (BuildPreview)
	{
		BuildPreview->SetVisibility(false);
	}
	bFastGrowth = false;
	bAutoHarvest = false;
	bHasExtraPlot = false;
	WaterTank = MaxWaterTank;
	FarmXP = 0;
	HarvestCount = 0;
	if (bCraftingMenuOpen)
	{
		CloseCraftingMenu();
	}
	if (bInventoryMenuOpen)
	{
		CloseInventoryMenu();
	}
	if (Inventory)
	{
		Inventory->ClearItems();
	}
	GrantStartingItems();
}

void AFarmCharacter::FarmGiveWood(int32 Amount)
{
	if (Inventory)
	{
		Inventory->AddItem(WoodItemName, Amount);
		UE_LOG(LogFarmGame, Log, TEXT("FarmGiveWood: %s now has %d wood"), *GetName(), Inventory->GetItemCount(WoodItemName));
	}
}

void AFarmCharacter::FarmGiveStone(int32 Amount)
{
	if (Inventory)
	{
		Inventory->AddItem(StoneItemName, Amount);
		UE_LOG(LogFarmGame, Log, TEXT("FarmGiveStone: %s now has %d stone"), *GetName(), Inventory->GetItemCount(StoneItemName));
	}
}

void AFarmCharacter::FarmGiveMoney(int32 Amount)
{
	Money = FMath::Max(0, Money + Amount);
	UE_LOG(LogFarmGame, Log, TEXT("FarmGiveMoney: %s now has %d money"), *GetName(), Money);
}

void AFarmCharacter::FarmCraft(int32 RecipeIndex)
{
	CraftRecipe(RecipeIndex);
}

void AFarmCharacter::FarmGiveRose(int32 Amount)
{
	if (Inventory)
	{
		Inventory->AddItem(RoseItemName, Amount);
		UE_LOG(LogFarmGame, Log, TEXT("FarmGiveRose: %s now has %d roses"), *GetName(), Inventory->GetItemCount(RoseItemName));
	}
}

void AFarmCharacter::FarmWorkshop()
{
	OpenCraftingMenu();
}

void AFarmCharacter::FarmBuild(int32 SlotIndex)
{
	SelectBuildSlot(SlotIndex);
}

void AFarmCharacter::FarmInventory()
{
	ToggleInventoryMenu();
}

void AFarmCharacter::FarmSleep()
{
	ServerSleep();
}

void AFarmCharacter::FarmSave()
{
	if (AFarmGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AFarmGameMode>() : nullptr)
	{
		GameMode->SaveGame();
	}
}

void AFarmCharacter::FarmSetTime(float Hour)
{
	if (AFarmGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AFarmGameState>() : nullptr)
	{
		GameState->SetTimeOfDay(Hour);
	}
}

void AFarmCharacter::FarmSetDayLength(float Seconds)
{
	if (AFarmGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AFarmGameState>() : nullptr)
	{
		GameState->SetDayLength(Seconds);
	}
}

TSubclassOf<APlant> AFarmCharacter::GetSelectedPlantClass() const
{
	return Hotbar.IsValidIndex(SelectedHotbarSlot) ? Hotbar[SelectedHotbarSlot].PlantClass : nullptr;
}

void AFarmCharacter::OnHotbar1() { SelectHotbarSlot(0); }
void AFarmCharacter::OnHotbar2() { SelectHotbarSlot(1); }
void AFarmCharacter::OnHotbar3() { SelectHotbarSlot(2); }
void AFarmCharacter::OnHotbar4() { SelectHotbarSlot(3); }
void AFarmCharacter::OnHotbar5() { SelectHotbarSlot(4); }
void AFarmCharacter::OnHotbar6() { SelectHotbarSlot(5); }
void AFarmCharacter::OnHotbar7() { SelectHotbarSlot(6); }

void AFarmCharacter::SelectHotbarSlot(int32 SlotIndex)
{
	// Empty slots cannot be selected; the server validates too.
	if (SlotIndex < 0 || SlotIndex >= GetHotbarNum())
	{
		return;
	}

	ServerSelectHotbarSlot(SlotIndex);
}

void AFarmCharacter::ServerSelectHotbarSlot_Implementation(int32 SlotIndex)
{
	if (SlotIndex < 0 || SlotIndex >= GetHotbarNum())
	{
		return;
	}

	SelectedHotbarSlot = SlotIndex;
	// Picking a seed puts the tool away (back to normal interaction mode).
	SelectedBuildSlot = -1;
}

void AFarmCharacter::OnBuildSlot0() { SelectBuildSlot(0); }
void AFarmCharacter::OnBuildSlot1() { SelectBuildSlot(1); }
void AFarmCharacter::OnBuildSlot2() { SelectBuildSlot(2); }
void AFarmCharacter::OnBuildSlot3() { SelectBuildSlot(3); }
void AFarmCharacter::OnBuildSlot4() { SelectBuildSlot(4); }

void AFarmCharacter::SelectBuildSlot(int32 SlotIndex)
{
	ServerSelectBuildSlot(SlotIndex);
}

void AFarmCharacter::ServerSelectBuildSlot_Implementation(int32 SlotIndex)
{
	const TArray<FName>& BuildItems = GetBuildItems();
	if (!BuildItems.IsValidIndex(SlotIndex))
	{
		return;
	}

	const FName ItemId = BuildItems[SlotIndex];
	if (!Inventory || Inventory->GetItemCount(ItemId) <= 0)
	{
		SelectedBuildSlot = -1;
		ClientNotify(FString::Printf(TEXT("%s yok! Atolyede uret."), *GetResourceDisplayName(ItemId)), FLinearColor::Yellow);
		return;
	}

	SelectedBuildSlot = SlotIndex;
	UE_LOG(LogFarmGame, Log, TEXT("%s selected build slot %d (%s x%d)"), *GetName(), SlotIndex, *ItemId.ToString(), Inventory->GetItemCount(ItemId));
}

void AFarmCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AFarmCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AFarmCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AFarmCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AFarmCharacter::LookUp);

	PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AFarmCharacter::Jump);
	PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Released, this, &AFarmCharacter::StopJumping);
	PlayerInputComponent->BindKey(FInputChord(EKeys::LeftMouseButton), IE_Pressed, this, &AFarmCharacter::OnInteractPressed);

	// Hotbar: 1-5 selects the seed type
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &AFarmCharacter::OnHotbar1);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AFarmCharacter::OnHotbar2);
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AFarmCharacter::OnHotbar3);
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AFarmCharacter::OnHotbar4);
	PlayerInputComponent->BindKey(EKeys::Five, IE_Pressed, this, &AFarmCharacter::OnHotbar5);
	PlayerInputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AFarmCharacter::OnHotbar6);
	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &AFarmCharacter::OnHotbar7);

	// R waters the plant under the crosshair; right click takes items out of a crate
	PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &AFarmCharacter::OnWaterPressed);
	PlayerInputComponent->BindKey(FInputChord(EKeys::RightMouseButton), IE_Pressed, this, &AFarmCharacter::OnStoragePressed);

	// Build hotbar: 6-0 selects a crafted item to place
	PlayerInputComponent->BindKey(EKeys::Six, IE_Pressed, this, &AFarmCharacter::OnBuildSlot0);
	PlayerInputComponent->BindKey(EKeys::Seven, IE_Pressed, this, &AFarmCharacter::OnBuildSlot1);
	PlayerInputComponent->BindKey(EKeys::Eight, IE_Pressed, this, &AFarmCharacter::OnBuildSlot2);
	PlayerInputComponent->BindKey(EKeys::Nine, IE_Pressed, this, &AFarmCharacter::OnBuildSlot3);
	PlayerInputComponent->BindKey(EKeys::Zero, IE_Pressed, this, &AFarmCharacter::OnBuildSlot4);

	// I toggles the inventory window
	PlayerInputComponent->BindKey(EKeys::I, IE_Pressed, this, &AFarmCharacter::OnInventoryPressed);
}

void AFarmCharacter::MoveForward(float Value)
{
	if (!Controller || Value == 0.f)
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Value);
}

void AFarmCharacter::MoveRight(float Value)
{
	if (!Controller || Value == 0.f)
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Value);
}

void AFarmCharacter::Turn(float Value)
{
	AddControllerYawInput(Value);
}

void AFarmCharacter::LookUp(float Value)
{
	AddControllerPitchInput(Value);
}

void AFarmCharacter::TraceFromCamera(FHitResult& OutHit, FVector& OutStart, FVector& OutEnd) const
{
	OutStart = FirstPersonCamera->GetComponentLocation();
	OutEnd = OutStart + FirstPersonCamera->GetForwardVector() * PlantReach;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FarmPlantTrace), /*bTraceComplex*/ true, this);
	GetWorld()->LineTraceSingleByChannel(OutHit, OutStart, OutEnd, ECC_Visibility, Params);

	DrawDebugLine(GetWorld(), OutStart, OutEnd, OutHit.bBlockingHit ? FColor::Green : FColor::Red, false, 0.5f, 0, 1.f);
}

void AFarmCharacter::OnInteractPressed()
{
	// The inventory window is open: clicks belong to the UI, not to planting/placing.
	if (bInventoryMenuOpen)
	{
		return;
	}

	// Build mode (a build hotbar slot 6-0 is selected): left click places the crafted item.
	if (SelectedBuildSlot >= 0)
	{
		FVector PlacementLocation;
		FRotator PlacementRotation;
		if (ComputeBuildPlacement(PlacementLocation, PlacementRotation))
		{
			ServerPlaceBuildItem(PlacementLocation, PlacementRotation);
		}
		else
		{
			NotifyLocal(TEXT("Yerlestirmek icin zemine bak!"), FLinearColor::Yellow);
		}
		return;
	}

	FHitResult Hit;
	FVector Start, End;
	TraceFromCamera(Hit, Start, End);

	if (!Hit.bBlockingHit || !Hit.GetActor())
	{
		return;
	}

	AActor* HitActor = Hit.GetActor();

	// Planting: only on a farm plot. The cell is relative to that plot's origin.
	if (AFarmPlot* Plot = Cast<AFarmPlot>(HitActor))
	{
		const FIntPoint Cell = Plot->WorldToCell(Hit.ImpactPoint);
		ServerPlant(Plot, Cell);
		return;
	}

	// Well / barrel: refill the water tank
	if (HitActor->ActorHasTag(WellTag))
	{
		ServerRefillWater();
		return;
	}

	// Order board: deliver the current co-op order
	if (HitActor->ActorHasTag(OrdersTag))
	{
		ServerFulfillOrder();
		return;
	}

	// Placed lamp: switch on / off. Placed crate: put the inventory in it.
	if (APlacedProp* Prop = Cast<APlacedProp>(HitActor))
	{
		if (Prop->PropId == FName("Lamp"))
		{
			ServerToggleLamp(Prop);
			return;
		}
		if (Prop->PropId == FName("Crate"))
		{
			ServerStoreInCrate(Prop);
			return;
		}
	}

	// Selling: actor tagged "Sell"
	if (HitActor->ActorHasTag(SellTag))
	{
		ServerSell();
		return;
	}

	// Seed shop: actor tagged "Shop"
	if (HitActor->ActorHasTag(ShopTag))
	{
		ServerBuySeed();
		return;
	}

	// Bed: actor tagged "Bed" -> sleep until next morning
	if (HitActor->ActorHasTag(SleepTag))
	{
		ServerSleep();
		return;
	}

	// Workshop crafting bench: actor tagged "Workshop" -> open the local crafting panel
	if (HitActor->ActorHasTag(WorkshopTag))
	{
		OpenCraftingMenu();
		return;
	}

	// Resource node (tree / rock): gather wood / stone on server
	if (AResourceNode* Node = Cast<AResourceNode>(HitActor))
	{
		ServerHitResourceNode(Node);
		return;
	}

	// Harvesting: target must be a plant
	if (APlant* Plant = Cast<APlant>(HitActor))
	{
		ServerHarvest(Plant);
	}
}

void AFarmCharacter::ServerHitResourceNode_Implementation(AResourceNode* Node)
{
	if (!Node)
	{
		return;
	}

	// Rough reach check: nodes are large (tree trunk / rock) so allow slightly more than the raycast reach.
	if (FVector::Dist2D(Node->GetActorLocation(), GetActorLocation()) > 900.f)
	{
		return;
	}

	Node->Hit(this);
}

void AFarmCharacter::ServerPlaceBuildItem_Implementation(FVector Location, FRotator Rotation)
{
	if (!HasAuthority())
	{
		return;
	}

	const TArray<FName>& BuildItems = GetBuildItems();
	if (!BuildItems.IsValidIndex(SelectedBuildSlot))
	{
		return;
	}

	const FName ItemId = BuildItems[SelectedBuildSlot];
	if (!Inventory || Inventory->GetItemCount(ItemId) <= 0)
	{
		SelectedBuildSlot = -1;
		ClientNotify(FString::Printf(TEXT("%s yok! Atolyede uret."), *GetResourceDisplayName(ItemId)), FLinearColor::Yellow);
		return;
	}

	// Server-side reach check (the client raycast uses 600 cm; allow a little slack for latency).
	if (FVector::Dist2D(Location, GetActorLocation()) > 700.f || Location.Z < -100.f || Location.Z > 500.f)
	{
		ClientNotify(TEXT("Cok uzak!"), FLinearColor::Yellow);
		UE_LOG(LogFarmGame, Log, TEXT("Place failed: %s too far from %s"), *ItemId.ToString(), *GetName());
		return;
	}

	if (!APlacedProp::GetPropMesh(ItemId))
	{
		ClientNotify(TEXT("Model bulunamadi!"), FLinearColor::Red);
		return;
	}

	if (!Inventory->RemoveItem(ItemId, 1))
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FRotator PlacementRotation(0.f, Rotation.Yaw, 0.f);
	if (APlacedProp* Prop = GetWorld()->SpawnActor<APlacedProp>(APlacedProp::StaticClass(), Location, PlacementRotation, Params))
	{
		Prop->InitProp(ItemId);
		UE_LOG(LogFarmGame, Log, TEXT("%s placed %s at %s (yaw %.1f)"), *GetName(), *ItemId.ToString(), *Location.ToString(), PlacementRotation.Yaw);

		const int32 Left = Inventory->GetItemCount(ItemId);
		if (Left <= 0)
		{
			// Nothing left in this build slot: put the tool away.
			SelectedBuildSlot = -1;
			ClientNotify(FString::Printf(TEXT("%s yerlestirildi - bitti"), *GetResourceDisplayName(ItemId)), FLinearColor(0.85f, 0.95f, 0.8f));
		}
		else
		{
			ClientNotify(FString::Printf(TEXT("%s yerlestirildi (%d kaldi)"), *GetResourceDisplayName(ItemId), Left), FLinearColor(0.85f, 0.95f, 0.8f));
		}
	}
}

bool AFarmCharacter::ComputeBuildPlacement(FVector& OutLocation, FRotator& OutRotation) const
{
	if (!GetWorld() || !FirstPersonCamera)
	{
		return false;
	}

	const TArray<FName>& BuildItems = GetBuildItems();
	if (!BuildItems.IsValidIndex(SelectedBuildSlot))
	{
		return false;
	}

	const FName ItemId = BuildItems[SelectedBuildSlot];
	UStaticMesh* PropMeshAsset = APlacedProp::GetPropMesh(ItemId);
	const float Scale = APlacedProp::GetPropScale(ItemId);

	const FVector Start = FirstPersonCamera->GetComponentLocation();
	const FVector End = Start + FirstPersonCamera->GetForwardVector() * 600.f;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FarmBuildTrace), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return false;
	}
	if (!Hit.bBlockingHit || !Hit.GetActor() || Hit.ImpactNormal.Z < 0.55f)
	{
		return false;
	}

	// Do not place on top of living plants, resource nodes or characters.
	const AActor* HitActor = Hit.GetActor();
	if (HitActor->IsA(APlant::StaticClass()) || HitActor->IsA(AResourceNode::StaticClass()) || HitActor->IsA(AFarmCharacter::StaticClass()))
	{
		return false;
	}

	// Rest the bottom of the mesh on the hit surface.
	float Bottom = 0.f;
	if (PropMeshAsset)
	{
		const FBoxSphereBounds Bounds = PropMeshAsset->GetBounds();
		Bottom = (Bounds.Origin.Z - Bounds.BoxExtent.Z) * Scale;
	}

	OutLocation = Hit.ImpactPoint + FVector(0.f, 0.f, 0.5f - Bottom);
	const float Yaw = FMath::RoundToFloat(GetControlRotation().Yaw / 5.f) * 5.f;
	OutRotation = FRotator(0.f, Yaw, 0.f);

	// Keep the spot near the player (same limit as the server check).
	if (FVector::Dist2D(OutLocation, GetActorLocation()) > 650.f)
	{
		return false;
	}
	return true;
}

void AFarmCharacter::UpdateBuildPreview()
{
	if (!BuildPreview)
	{
		return;
	}

	const TArray<FName>& BuildItems = GetBuildItems();
	if (!BuildItems.IsValidIndex(SelectedBuildSlot) || bInventoryMenuOpen)
	{
		if (BuildPreview->IsVisible())
		{
			BuildPreview->SetVisibility(false);
		}
		return;
	}

	const FName ItemId = BuildItems[SelectedBuildSlot];
	UStaticMesh* PropMeshAsset = APlacedProp::GetPropMesh(ItemId);
	FVector Location;
	FRotator Rotation;
	if (!PropMeshAsset || !ComputeBuildPlacement(Location, Rotation))
	{
		if (BuildPreview->IsVisible())
		{
			BuildPreview->SetVisibility(false);
		}
		return;
	}

	if (BuildPreview->GetStaticMesh() != PropMeshAsset)
	{
		BuildPreview->SetStaticMesh(PropMeshAsset);
	}
	const float Scale = APlacedProp::GetPropScale(ItemId);
	BuildPreview->SetWorldLocationAndRotation(Location, Rotation);
	BuildPreview->SetWorldScale3D(FVector(Scale));
	if (!BuildPreview->IsVisible())
	{
		BuildPreview->SetVisibility(true);
	}
}

void AFarmCharacter::NotifyLocal(const FString& Message, FLinearColor Color)
{
	LastMessage = Message;
	LastMessageColor = Color;
	LastMessageTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void AFarmCharacter::ServerPlant_Implementation(AFarmPlot* Plot, FIntPoint Cell)
{
	// Each player may only plant on a plot they own (their main plot or their unlocked extra plot).
	const bool bOwnsPlot = Plot && (Plot->CanBeUsedBy(PlayerSlot) || Plot == MyPlot);
	if (!bOwnsPlot)
	{
		ClientNotify(TEXT("Bu baska oyuncunun tarlasi!"), FLinearColor::Red);
		return;
	}

	if (Plot->IsCellOccupied(Cell))
	{
		ClientNotify(TEXT("Kare dolu!"), FLinearColor::Red);
		return;
	}

	const FName SeedItem = GetSelectedSeed();
	const TSubclassOf<APlant> PlantClass = GetSelectedPlantClass();
	if (SeedItem.IsNone() || !PlantClass)
	{
		ClientNotify(TEXT("Tohum secili degil!"), FLinearColor::Red);
		return;
	}

	// Seeds are inventory items: consume one of the selected seed from the inventory.
	if (!Inventory || !Inventory->RemoveItem(SeedItem, 1))
	{
		ClientNotify(TEXT("Tohum kalmadi! (Shop'tan al)"), FLinearColor::Red);
		return;
	}

	Plot->OccupyCell(Cell);
	const FVector SnapLocation = Plot->CellToWorld(Cell, Plot->GetActorLocation().Z);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (APlant* NewPlant = GetWorld()->SpawnActor<APlant>(PlantClass, SnapLocation, FRotator::ZeroRotator, Params))
	{
		// The planter owns the plant: only this player can harvest it. The slot + cell are saved with the plant.
		NewPlant->SetPlanter(this, PlayerSlot);
		NewPlant->SetPlotCell(Plot->PlotIndex, Cell);
		ApplyUpgradesToPlant(NewPlant);
		UE_LOG(LogFarmGame, Log, TEXT("Planted %s at %s (plot %d cell %d,%d) owner %s"),
			*GetNameSafe(NewPlant), *SnapLocation.ToString(), Plot->PlotIndex, Cell.X, Cell.Y, *GetName());
	}
}

void AFarmCharacter::ApplyUpgradesToPlant(APlant* Plant) const
{
	if (!Plant)
	{
		return;
	}

	Plant->SetFastGrowth(bFastGrowth);
	Plant->SetAutoHarvest(bAutoHarvest);
}

void AFarmCharacter::ServerHarvest_Implementation(APlant* Plant)
{
	if (!Plant)
	{
		return;
	}

	// Only the player who planted it can harvest it.
	if (!Plant->CanBeHarvestedBy(this))
	{
		ClientNotify(TEXT("Bu bitki baska oyuncuya ait!"), FLinearColor::Red);
		return;
	}

	if (Plant->Harvest())
	{
		const FName Crop = Plant->HarvestItemName;
		if (Inventory)
		{
			Inventory->AddItem(Crop, 1);
		}
		++HarvestCount;
		AddFarmXP(10);
		ClientNotify(FString::Printf(TEXT("%s hasat edildi!"), *GetResourceDisplayName(Crop)), FLinearColor::Green);
		UE_LOG(LogFarmGame, Log, TEXT("%s harvested %s (%s)"), *GetName(), *GetNameSafe(Plant), *Crop.ToString());
	}
	else
	{
		ClientNotify(TEXT("Henuz olgun degil (yeni gunu bekle)."), FLinearColor::Yellow);
	}
}

void AFarmCharacter::ServerWaterPlant_Implementation(APlant* Plant)
{
	if (!Plant || !Plant->CanBeHarvestedBy(this))
	{
		ClientNotify(TEXT("Bu bitkiyi sulayamazsin."), FLinearColor::Red);
		return;
	}

	if (!Inventory || Inventory->GetItemCount(WaterCanItemName) <= 0)
	{
		ClientNotify(TEXT("Sulama kabi yok! Atolyede uret (Sulama kabi)."), FLinearColor::Yellow);
		return;
	}

	if (WaterTank <= 0)
	{
		ClientNotify(TEXT("Su bitti! Kuyuya tikla."), FLinearColor::Red);
		return;
	}

	--WaterTank;
	Plant->Water();
	ClientNotify(FString::Printf(TEXT("Bitki sulandi (su %d/%d)"), WaterTank, MaxWaterTank), FLinearColor(0.6f, 0.85f, 1.f));
}

void AFarmCharacter::ServerRefillWater_Implementation()
{
	if (WaterTank >= MaxWaterTank)
	{
		ClientNotify(TEXT("Tank dolu."), FLinearColor::Yellow);
		return;
	}

	WaterTank = MaxWaterTank;
	ClientNotify(TEXT("Su tanki doldu."), FLinearColor(0.6f, 0.85f, 1.f));
}

void AFarmCharacter::ServerFulfillOrder_Implementation()
{
	AFarmGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AFarmGameState>() : nullptr;
	if (!GameState || GameState->CurrentOrder.ItemA.IsNone())
	{
		ClientNotify(TEXT("Siparis yok."), FLinearColor::Yellow);
		return;
	}

	const FFarmOrder& Order = GameState->CurrentOrder;
	if (Order.bDone)
	{
		ClientNotify(TEXT("Bugunun siparisi zaten teslim edildi."), FLinearColor::Yellow);
		return;
	}

	// Co-op: items are pooled from every connected player's inventory.
	auto CountAll = [this](FName ItemName)
	{
		int32 Total = 0;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const AFarmCharacter* Other = It->Get() ? Cast<AFarmCharacter>(It->Get()->GetPawn()) : nullptr;
			if (Other && Other->GetInventory())
			{
				Total += Other->GetInventory()->GetItemCount(ItemName);
			}
		}
		return Total;
	};

	if (CountAll(Order.ItemA) < Order.CountA || CountAll(Order.ItemB) < Order.CountB)
	{
		ClientNotify(TEXT("Siparis icin yeterli urun yok (iki oyuncunun envanteri ortak sayilir)."), FLinearColor::Red);
		return;
	}

	auto TakeAll = [this](FName ItemName, int32 Amount)
	{
		// The requester pays first, then the co-op partner covers the rest.
		int32 Remaining = Amount;
		TArray<AFarmCharacter*> Players;
		Players.Add(this);
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			AFarmCharacter* Other = It->Get() ? Cast<AFarmCharacter>(It->Get()->GetPawn()) : nullptr;
			if (Other && Other != this)
			{
				Players.Add(Other);
			}
		}
		for (AFarmCharacter* Player : Players)
		{
			if (Remaining <= 0 || !Player->GetInventory())
			{
				continue;
			}
			const int32 Take = FMath::Min(Remaining, Player->GetInventory()->GetItemCount(ItemName));
			if (Take > 0 && Player->GetInventory()->RemoveItem(ItemName, Take))
			{
				Remaining -= Take;
			}
		}
	};

	TakeAll(Order.ItemA, Order.CountA);
	TakeAll(Order.ItemB, Order.CountB);

	const int32 Reward = Order.Reward;
	GameState->CompleteOrder();
	Money += Reward;
	AddFarmXP(40);

	const FString Message = FString::Printf(TEXT("Siparis teslim! +%d para (ortak)"), Reward);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AFarmCharacter* Other = It->Get() ? Cast<AFarmCharacter>(It->Get()->GetPawn()) : nullptr;
		if (Other)
		{
			Other->ClientNotify(Message, FLinearColor(1.f, 0.9f, 0.4f));
		}
	}
	UE_LOG(LogFarmGame, Log, TEXT("%s completed the order (+%d)"), *GetName(), Reward);
}

void AFarmCharacter::ServerToggleLamp_Implementation(APlacedProp* Prop)
{
	if (!Prop || FVector::Dist2D(Prop->GetActorLocation(), GetActorLocation()) > 900.f)
	{
		return;
	}

	Prop->SetLampOn(!Prop->IsLampOn());
	ClientNotify(Prop->IsLampOn() ? TEXT("Fener acildi") : TEXT("Fener kapandi"), FLinearColor(1.f, 0.9f, 0.6f));
}

void AFarmCharacter::ServerStoreInCrate_Implementation(APlacedProp* Crate)
{
	if (!Crate || !Inventory || !Crate->GetStorage() || FVector::Dist2D(Crate->GetActorLocation(), GetActorLocation()) > 900.f)
	{
		return;
	}

	int32 Moved = 0;
	const TArray<FInventoryItem> Items = Inventory->GetItems();
	for (const FInventoryItem& Item : Items)
	{
		// Placeable items and the watering can stay with the player.
		if (Item.ItemName == WaterCanItemName || GetBuildItems().Contains(Item.ItemName))
		{
			continue;
		}
		if (Inventory->RemoveItem(Item.ItemName, Item.Count))
		{
			Crate->GetStorage()->AddItem(Item.ItemName, Item.Count);
			Moved += Item.Count;
		}
	}

	ClientNotify(Moved > 0 ? FString::Printf(TEXT("Sandiga %d esya koydun"), Moved) : TEXT("Koyacak bir sey yok."), FLinearColor(0.9f, 0.8f, 0.55f));
}

void AFarmCharacter::ServerTakeFromCrate_Implementation(APlacedProp* Crate)
{
	if (!Crate || !Inventory || !Crate->GetStorage() || FVector::Dist2D(Crate->GetActorLocation(), GetActorLocation()) > 900.f)
	{
		return;
	}

	int32 Moved = 0;
	const TArray<FInventoryItem> Stored = Crate->GetStorage()->GetItems();
	for (const FInventoryItem& Item : Stored)
	{
		if (Crate->GetStorage()->RemoveItem(Item.ItemName, Item.Count))
		{
			Inventory->AddItem(Item.ItemName, Item.Count);
			Moved += Item.Count;
		}
	}

	ClientNotify(Moved > 0 ? FString::Printf(TEXT("Sandiktan %d esya aldin"), Moved) : TEXT("Sandik bos."), FLinearColor(0.9f, 0.8f, 0.55f));
}

void AFarmCharacter::OnWaterPressed()
{
	if (bInventoryMenuOpen || bCraftingMenuOpen)
	{
		return;
	}

	FHitResult Hit;
	FVector Start, End;
	TraceFromCamera(Hit, Start, End);
	if (APlant* Plant = Hit.bBlockingHit ? Cast<APlant>(Hit.GetActor()) : nullptr)
	{
		ServerWaterPlant(Plant);
	}
	else
	{
		NotifyLocal(TEXT("Sulamak icin bitkiye bak (R)."), FLinearColor::Yellow);
	}
}

void AFarmCharacter::OnStoragePressed()
{
	if (bInventoryMenuOpen || bCraftingMenuOpen)
	{
		return;
	}

	FHitResult Hit;
	FVector Start, End;
	TraceFromCamera(Hit, Start, End);
	APlacedProp* Crate = Hit.bBlockingHit ? Cast<APlacedProp>(Hit.GetActor()) : nullptr;
	if (Crate && Crate->PropId == FName("Crate"))
	{
		ServerTakeFromCrate(Crate);
	}
}

void AFarmCharacter::FarmAddXP(int32 Amount)
{
	AddFarmXP(Amount);
}

void AFarmCharacter::FarmWater()
{
	ServerRefillWater();
}

void AFarmCharacter::ServerSleep_Implementation()
{
	AFarmGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AFarmGameState>() : nullptr;
	if (!GameState)
	{
		return;
	}

	// Advances the shared day: every plant on the map grows one day and the sun jumps to morning.
	const int32 NewDay = GameState->SleepUntilMorning();

	// Tell every player (the sleeper and the co-op partner) that a new day started.
	const FString Message = FString::Printf(TEXT("Uyudunuz: Gun %d basladi!"), NewDay);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		AFarmCharacter* Other = PC ? Cast<AFarmCharacter>(PC->GetPawn()) : nullptr;
		if (Other)
		{
			Other->ClientNotify(Message, FLinearColor(0.7f, 0.85f, 1.f));
		}
	}

	UE_LOG(LogFarmGame, Log, TEXT("%s slept -> day %d"), *GetName(), NewDay);

	// A new day is a natural checkpoint: save right away (SyncToCurrentDay inside SaveGame grows the plants first).
	if (AFarmGameMode* GameMode = GetWorld()->GetAuthGameMode<AFarmGameMode>())
	{
		GameMode->SaveGame();
	}
}

void AFarmCharacter::ServerSell_Implementation()
{
	if (!Inventory)
	{
		return;
	}

	// Every sellable item in the inventory (roses, bouquets and the new crops) is sold at once.
	const TArray<FInventoryItem> Items = Inventory->GetItems();
	int32 Earned = 0;
	int32 SoldCount = 0;
	for (const FInventoryItem& Item : Items)
	{
		const int32 Price = GetItemSellPrice(Item.ItemName);
		if (Price <= 0 || Item.Count <= 0)
		{
			continue;
		}
		if (Inventory->RemoveItem(Item.ItemName, Item.Count))
		{
			Earned += Item.Count * Price;
			SoldCount += Item.Count;
		}
	}

	if (SoldCount <= 0)
	{
		ClientNotify(TEXT("Satacak urun yok."), FLinearColor::Yellow);
		return;
	}

	Money += Earned;
	ClientNotify(FString::Printf(TEXT("%d urun satildi: +%d para"), SoldCount, Earned), FLinearColor::Green);
	UE_LOG(LogFarmGame, Log, TEXT("%s sold %d items for %d"), *GetName(), SoldCount, Earned);
}

void AFarmCharacter::ServerBuySeed_Implementation()
{
	if (Money < SeedPrice)
	{
		ClientNotify(TEXT("Yetersiz para!"), FLinearColor::Red);
		return;
	}

	const FName SeedItem = GetSelectedSeed();
	if (SeedItem.IsNone())
	{
		ClientNotify(TEXT("Tohum secili degil!"), FLinearColor::Red);
		return;
	}

	Money -= SeedPrice;
	if (Inventory)
	{
		Inventory->AddItem(SeedItem, 1);
	}
	ClientNotify(FString::Printf(TEXT("1 tohum alindi (-%d para)"), SeedPrice), FLinearColor::Green);
}

void AFarmCharacter::ClientNotify_Implementation(const FString& Message, FLinearColor Color)
{
	// Shown as a fading toast by the Slate HUD (SFarmHudWidget).
	NotifyLocal(Message, Color);
}

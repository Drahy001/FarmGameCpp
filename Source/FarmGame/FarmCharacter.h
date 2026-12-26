// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FarmCharacter.generated.h"

class UCameraComponent;
class UInventoryComponent;
class UStaticMeshComponent;
class AFarmPlot;
class APlant;
class AResourceNode;
class APlacedProp;

/** One hotbar slot: the seed item it consumes and the plant class it spawns when planting. */
USTRUCT(BlueprintType)
struct FHotbarSlot
{
	GENERATED_BODY()

	/** Inventory item consumed when planting (e.g. RoseSeed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hotbar")
	FName SeedItemName;

	/** Plant actor spawned when planting this seed (e.g. ARose) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hotbar")
	TSubclassOf<APlant> PlantClass;

	FHotbarSlot() = default;

	FHotbarSlot(FName InSeedItemName, TSubclassOf<APlant> InPlantClass)
		: SeedItemName(InSeedItemName)
		, PlantClass(InPlantClass)
	{
	}
};

/** One workshop crafting recipe shown on the HUD crafting panel */
USTRUCT(BlueprintType)
struct FCraftRecipe
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Crafting")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Crafting")
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Crafting")
	int32 CostWood = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Crafting")
	int32 CostStone = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Crafting")
	int32 CostMoney = 0;

	/** 1 = one-time upgrade (locked after buying); false = repeatable */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Crafting")
	bool bOnceOnly = true;

	/** Roses consumed from the inventory (e.g. 3 roses for a bouquet) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Crafting")
	int32 CostRose = 0;

	/** Farm level needed before the recipe can be crafted (1 = always open) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Crafting")
	int32 RequiredLevel = 1;
};

/**
 *  First person farm character.
 *  Left mouse button: raycast from camera ->
 *    - an AFarmPlot            : snap the hit point to that plot's 50x100 grid, plant the selected seed on server
 *                                (only the plot owner may plant there)
 *    - an AResourceNode        : gather wood / stone on server (node depletes after 3 hits, respawns next day)
 *    - actor tagged "Workshop" : open the workshop crafting panel (fence, tools, seeds, plot upgrades)
 *    - actor tagged "Sell"     : sell all roses on server
 *    - actor tagged "Shop"     : buy one seed of the selected hotbar slot on server
 *    - actor tagged "Bed"      : sleep until the next morning (advances the day for every plant)
 *    - a plant                 : harvest it on server
 *  Keys 1-5: select a hotbar slot (seed type).
 */
UCLASS()
class FARMGAME_API AFarmCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFarmCharacter();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Money owned by this player (replicated) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm")
	int32 Money;

	/** Max distance of the planting raycast (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Grid")
	float PlantReach = 300.f;

	/** 0 = first player's plot, 1 = second player's plot (set by the GameMode, replicated for the HUD label) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm")
	int32 PlayerSlot = 0;

	/** This player's own main farm plot (set by the GameMode on the server) */
	UPROPERTY(BlueprintReadOnly, Category = "Farm")
	TObjectPtr<AFarmPlot> MyPlot;

	/** Called by the GameMode: assign this player's own farm plot */
	void SetFarmPlot(AFarmPlot* Plot, int32 InPlayerSlot);

	/** Tag that marks a sell point (sells every rose in the inventory) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Tags")
	FName SellTag = FName("Sell");

	/** Tag that marks a seed shop (buys one seed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Tags")
	FName ShopTag = FName("Shop");

	/** Tag that marks a bed (sleeps until the next morning, growing all plants) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Tags")
	FName SleepTag = FName("Bed");

	/** Tag that marks the workshop crafting bench (opens the crafting panel) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Tags")
	FName WorkshopTag = FName("Workshop");

	/** Inventory item name of the harvested rose */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName RoseItemName = FName("Rose");

	/** Inventory item name of rose seeds (seeds live in the inventory, not a separate counter) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName SeedItemName = FName("RoseSeed");

	/** Inventory item name of gathered wood */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName WoodItemName = FName("Wood");

	/** Inventory item name of gathered stone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName StoneItemName = FName("Stone");

	/** Inventory item name of the crafted rose bouquet */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName BouquetItemName = FName("Bouquet");

	/** Watering can: a one-time crafted tool needed to water plants (key R) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName WaterCanItemName = FName("WaterCan");

	/** Actor tagged "Well" refills the water tank when clicked */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Tags")
	FName WellTag = FName("Well");

	/** Actor tagged "Orders" is the order board: click to deliver the current order */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Tags")
	FName OrdersTag = FName("Orders");

	/** Water tank capacity: one unit per watered plant, refilled at the well */
	static constexpr int32 MaxWaterTank = 10;

	/** Water units left in the tank (replicated) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Economy")
	int32 WaterTank = MaxWaterTank;

	/** Farm experience (replicated): harvests, crafting and orders give XP. 100 XP per level. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Level")
	int32 FarmXP = 0;

	/** Plants harvested by this player (replicated, shown on the HUD) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Level")
	int32 HarvestCount = 0;

	/** Current farm level (1 + XP / 100) */
	UFUNCTION(BlueprintPure, Category = "Farm|Level")
	int32 GetFarmLevel() const { return 1 + FarmXP / 100; }

	/** Server only: add experience and announce level-ups */
	void AddFarmXP(int32 Amount);

	/** Sell price of one item (0 = cannot be sold) */
	int32 GetItemSellPrice(FName ItemName) const;

	/** Hotbar slots shown on the HUD and bound to keys 1-5 (slot 0 = key 1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Hotbar")
	TArray<FHotbarSlot> Hotbar;

	/** Currently selected seed hotbar slot (replicated; changed through ServerSelectHotbarSlot) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Hotbar")
	int32 SelectedHotbarSlot = 0;

	/** Selected build slot (6-0 keys): -1 = off (normal interaction), 0..4 = placing a crafted prop */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Hotbar")
	int32 SelectedBuildSlot = -1;

	/** Workshop upgrade "Guberli toprak": plants of this player grow twice per day (replicated for the HUD) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Crafting")
	bool bFastGrowth = false;

	/** Workshop upgrade "Otomatik hasat": ripe plants are auto harvested at dawn (replicated for the HUD) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Crafting")
	bool bAutoHarvest = false;

	/** True once this player unlocked the extra plot through the workshop (replicated) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Crafting")
	bool bHasExtraPlot = false;

	/** Number of hotbar slots bound to number keys (1-5) */
	static constexpr int32 MaxHotbarSlots = 7;

	/** Number of build slots bound to keys 6-0 */
	static constexpr int32 MaxBuildSlots = 5;

	/** Build item ids in slot order (keys 6-0): Table, Chair, Fence, Crate, Lamp */
	static const TArray<FName>& GetBuildItems();

	/** 1-based display names for inventory item ids (Wood -> Odun, Table -> Masa, ...) */
	static FString GetResourceDisplayName(FName ItemName);

	/** Client: ask the server to select a build slot (0..4); selecting a seed slot turns build mode off */
	void SelectBuildSlot(int32 SlotIndex);

	/** Number of usable hotbar slots */
	UFUNCTION(BlueprintPure, Category = "Farm|Hotbar")
	int32 GetHotbarNum() const { return FMath::Min(Hotbar.Num(), MaxHotbarSlots); }

	/** Seed item of the currently selected hotbar slot (NAME_None if invalid) */
	UFUNCTION(BlueprintPure, Category = "Farm|Hotbar")
	FName GetSelectedSeed() const;

	/** Plant class of the currently selected hotbar slot (nullptr if invalid) */
	UFUNCTION(BlueprintPure, Category = "Farm|Hotbar")
	TSubclassOf<APlant> GetSelectedPlantClass() const;

	/** Seeds placed into the inventory on spawn (server only) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	int32 StartingSeedCount = 20;

	/** Cost of one seed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	int32 SeedPrice = 5;

	/** The player's inventory */
	UFUNCTION(BlueprintPure, Category = "Farm")
	UInventoryComponent* GetInventory() const { return Inventory; }

	/** Finds the character whose PlayerSlot matches (nullptr if that player is not connected) */
	static AFarmCharacter* FindBySlot(UWorld* World, int32 Slot);

	/** All workshop recipes (static list; index = recipe id used by ServerCraft / RequestCraft) */
	static const TArray<FCraftRecipe>& GetCraftRecipes();

	/** True when a one-time recipe was already bought by this player */
	bool IsRecipeAlreadyOwned(int32 RecipeIndex) const;

	/** Client: ask the server to craft the recipe (validated on the server) */
	void RequestCraft(int32 RecipeIndex);

	/** Client: open / close the workshop crafting panel (local UI state + mouse cursor) */
	void OpenCraftingMenu();
	void CloseCraftingMenu();
	bool IsCraftingMenuOpen() const { return bCraftingMenuOpen; }

	/** Client: open / close the inventory window (I key; cursor free + GameAndUI input) */
	void ToggleInventoryMenu();
	void OpenInventoryMenu();
	void CloseInventoryMenu();
	bool IsInventoryMenuOpen() const { return bInventoryMenuOpen; }

	/** Server only: attempt to craft recipe RecipeIndex. Returns true when something was crafted. */
	bool CraftRecipe(int32 RecipeIndex);

	/** Server only: true if the player owns enough resources / money for the recipe (ignores ownership limits). */
	bool CanAffordRecipe(int32 RecipeIndex) const;

	/** Server only: reset money/inventory/hotbar and upgrades to a fresh game (used by "Yeni oyun") */
	void ResetForNewGame();

	/** Dev console command (~): sleep until the next morning (same as interacting with a Bed). Host only. */
	UFUNCTION(Exec)
	void FarmSleep();

	/** Dev console command (~): save the game now (same as the autosave). Host only. */
	UFUNCTION(Exec)
	void FarmSave();

	/** Dev console command (~): jump the clock, e.g. "FarmSetTime 19" for 19:00. Host only. */
	UFUNCTION(Exec)
	void FarmSetTime(float Hour);

	/** Dev console command (~): real seconds per in-game day, e.g. "FarmSetDayLength 60". Host only. */
	UFUNCTION(Exec)
	void FarmSetDayLength(float Seconds);

	/** Dev console command (~): give wood to the host player, e.g. "FarmGiveWood 100". Host only. */
	UFUNCTION(Exec)
	void FarmGiveWood(int32 Amount = 1);

	/** Dev console command (~): give stone to the host player. Host only. */
	UFUNCTION(Exec)
	void FarmGiveStone(int32 Amount = 1);

	/** Dev console command (~): give money to the host player. Host only. */
	UFUNCTION(Exec)
	void FarmGiveMoney(int32 Amount = 1);

	/** Dev console command (~): give harvested roses to the host player (testing). Host only. */
	UFUNCTION(Exec)
	void FarmGiveRose(int32 Amount = 1);

	/** Dev console command (~): craft a workshop recipe by index (0-5). Host only. */
	UFUNCTION(Exec)
	void FarmCraft(int32 RecipeIndex);

	/** Dev console command (~): open the workshop crafting panel on the host screen. Host only. */
	UFUNCTION(Exec)
	void FarmWorkshop();

	/** Dev console command (~): select build slot 0-4 (same as keys 6-0). Host only. */
	UFUNCTION(Exec)
	void FarmBuild(int32 SlotIndex);

	/** Dev console command (~): open/close the inventory window (same as the I key). Host only. */
	UFUNCTION(Exec)
	void FarmInventory();

	UFUNCTION(Exec)
	void FarmAddXP(int32 Amount = 100);

	UFUNCTION(Exec)
	void FarmWater();

	/** Small feedback message shown on the owning player's screen */
	UFUNCTION(Client, Reliable)
	void ClientNotify(const FString& Message, FLinearColor Color);

	/** Last toast message shown on this player's HUD (local, not replicated) */
	UPROPERTY(Transient)
	FString LastMessage;

	/** World time when LastMessage was set */
	UPROPERTY(Transient)
	float LastMessageTime = -100.f;

	/** Color of LastMessage */
	UPROPERTY(Transient)
	FLinearColor LastMessageColor = FLinearColor::White;

protected:
	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	/** Per-player inventory component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm")
	TObjectPtr<UInventoryComponent> Inventory;

	/** True while this player's crafting panel is open (local only) */
	UPROPERTY(Transient)
	bool bCraftingMenuOpen = false;

	/** True while this player's inventory window is open (local only) */
	UPROPERTY(Transient)
	bool bInventoryMenuOpen = false;

	/** Ghost preview of the selected build item while build mode is on (local only) */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BuildPreview;

	// Input handlers
	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Value);
	void LookUp(float Value);
	void OnInteractPressed();
	void OnHotbar1();
	void OnHotbar2();
	void OnHotbar3();
	void OnHotbar4();
	void OnHotbar5();
	void OnBuildSlot0();
	void OnBuildSlot1();
	void OnBuildSlot2();
	void OnBuildSlot3();
	void OnBuildSlot4();
	void OnInventoryPressed();
	void OnHotbar6();
	void OnHotbar7();
	void OnWaterPressed();
	void OnStoragePressed();
	/** Gives the starting seeds / tools to a new or restarted player */
	void GrantStartingItems();
	void SelectHotbarSlot(int32 SlotIndex);
	void UpdateBuildPreview();

	/** Client: camera raycast -> where the selected build item would be placed. False if nothing valid is aimed at. */
	bool ComputeBuildPlacement(FVector& OutLocation, FRotator& OutRotation) const;

	/** Local toast (no server round trip), used for client-side placement hints */
	void NotifyLocal(const FString& Message, FLinearColor Color);

	/** Ask the server to select a hotbar slot (validated against the server-side hotbar) */
	UFUNCTION(Server, Reliable)
	void ServerSelectHotbarSlot(int32 SlotIndex);

	/** Ask the server to plant on the given plot at a grid cell (relative to that plot) */
	UFUNCTION(Server, Reliable)
	void ServerPlant(AFarmPlot* Plot, FIntPoint Cell);

	/** Ask the server to harvest a plant */
	UFUNCTION(Server, Reliable)
	void ServerHarvest(APlant* Plant);

	/** Ask the server to gather one hit from a resource node */
	UFUNCTION(Server, Reliable)
	void ServerHitResourceNode(AResourceNode* Node);

	/** Ask the server to craft a workshop recipe */
	UFUNCTION(Server, Reliable)
	void ServerCraft(int32 RecipeIndex);

	/** Ask the server to select a build slot (6-0 keys) */
	UFUNCTION(Server, Reliable)
	void ServerSelectBuildSlot(int32 SlotIndex);

	/** Ask the server to place the selected build item at the aimed spot */
	UFUNCTION(Server, Reliable)
	void ServerPlaceBuildItem(FVector Location, FRotator Rotation);

	/** Ask the server to sell every rose in the inventory */
	UFUNCTION(Server, Reliable)
	void ServerWaterPlant(APlant* Plant);

	UFUNCTION(Server, Reliable)
	void ServerRefillWater();

	UFUNCTION(Server, Reliable)
	void ServerFulfillOrder();

	UFUNCTION(Server, Reliable)
	void ServerToggleLamp(APlacedProp* Prop);

	UFUNCTION(Server, Reliable)
	void ServerStoreInCrate(APlacedProp* Crate);

	UFUNCTION(Server, Reliable)
	void ServerTakeFromCrate(APlacedProp* Crate);

	UFUNCTION(Server, Reliable)
	void ServerSell();

	/** Ask the server to buy one seed */
	UFUNCTION(Server, Reliable)
	void ServerBuySeed();

	/** Ask the server to sleep in a bed until the next morning */
	UFUNCTION(Server, Reliable)
	void ServerSleep();

	/** Line trace from the camera forward, ignoring self */
	void TraceFromCamera(FHitResult& OutHit, FVector& OutStart, FVector& OutEnd) const;

	/** Server only: push the fast-growth / auto-harvest flags to a freshly planted or restored plant */
	void ApplyUpgradesToPlant(APlant* Plant) const;
};

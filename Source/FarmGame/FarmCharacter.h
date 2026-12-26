// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FarmCharacter.generated.h"

class UCameraComponent;
class UInventoryComponent;
class AFarmPlot;
class APlant;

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

/**
 *  First person farm character.
 *  Left mouse button: raycast from camera ->
 *    - an AFarmPlot           : snap the hit point to that plot's 50x100 grid, plant the selected seed on server
 *                               (only the plot owner may plant there)
 *    - actor tagged "Sell"    : sell all roses on server
 *    - actor tagged "Shop"    : buy one seed of the selected hotbar slot on server
 *    - actor tagged "Bed"     : sleep until the next morning (advances the day for every plant)
 *    - a plant                : harvest it on server
 *  Keys 1-5: select a hotbar slot (seed type).
 */
UCLASS()
class FARMGAME_API AFarmCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFarmCharacter();

	virtual void BeginPlay() override;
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

	/** This player's own farm plot (set by the GameMode on the server) */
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

	/** Inventory item name of the harvested rose */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName RoseItemName = FName("Rose");

	/** Inventory item name of rose seeds (seeds live in the inventory, not a separate counter) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName SeedItemName = FName("RoseSeed");

	/** Hotbar slots shown on the HUD and bound to keys 1-5 (slot 0 = key 1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Hotbar")
	TArray<FHotbarSlot> Hotbar;

	/** Currently selected hotbar slot (replicated; changed through ServerSelectHotbarSlot) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Hotbar")
	int32 SelectedHotbarSlot = 0;

	/** Number of hotbar slots bound to number keys (1-5) */
	static constexpr int32 MaxHotbarSlots = 5;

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

	/** Money earned per rose sold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	int32 RoseSellPrice = 10;

	/** Cost of one seed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	int32 SeedPrice = 5;

	/** The player's inventory */
	UFUNCTION(BlueprintPure, Category = "Farm")
	UInventoryComponent* GetInventory() const { return Inventory; }

	/** Server only: reset money/inventory/hotbar to a fresh game (used by "Yeni oyun") */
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
	void SelectHotbarSlot(int32 SlotIndex);

	/** Ask the server to select a hotbar slot (validated against the server-side hotbar) */
	UFUNCTION(Server, Reliable)
	void ServerSelectHotbarSlot(int32 SlotIndex);

	/** Ask the server to plant on the given plot at a grid cell (relative to that plot) */
	UFUNCTION(Server, Reliable)
	void ServerPlant(AFarmPlot* Plot, FIntPoint Cell);

	/** Ask the server to harvest a plant */
	UFUNCTION(Server, Reliable)
	void ServerHarvest(APlant* Plant);

	/** Ask the server to sell every rose in the inventory */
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
};

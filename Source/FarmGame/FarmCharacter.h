// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FarmCharacter.generated.h"

class UCameraComponent;
class UInventoryComponent;
class AFarmPlot;
class APlant;

/**
 *  First person farm character.
 *  Left mouse button: raycast from camera ->
 *    - an AFarmPlot           : snap the hit point to that plot's 50x100 grid, plant on server
 *                               (only the plot owner may plant there)
 *    - actor tagged "Sell"    : sell all roses on server
 *    - actor tagged "Shop"    : buy one seed on server
 *    - a plant                : harvest it on server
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

	/** 0 = first player's plot, 1 = second player's plot (set by the GameMode) */
	UPROPERTY(BlueprintReadOnly, Category = "Farm")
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

	/** Inventory item name of the harvested rose */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName RoseItemName = FName("Rose");

	/** Inventory item name of rose seeds (seeds live in the inventory, not a separate counter) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Economy")
	FName SeedItemName = FName("RoseSeed");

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

	/** Small feedback message shown on the owning player's screen */
	UFUNCTION(Client, Reliable)
	void ClientNotify(const FString& Message, FLinearColor Color);

	/** Line trace from the camera forward, ignoring self */
	void TraceFromCamera(FHitResult& OutHit, FVector& OutStart, FVector& OutEnd) const;
};

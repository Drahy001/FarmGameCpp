// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InventoryComponent.generated.h"

/** One inventory line: item name + count */
USTRUCT(BlueprintType)
struct FInventoryItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
	FName ItemName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
	int32 Count = 0;

	FInventoryItem() = default;

	FInventoryItem(FName InItemName, int32 InCount)
		: ItemName(InItemName)
		, Count(InCount)
	{
	}
};

/**
 *  Simple per-player inventory: item name -> count.
 *  Stored as an array because Unreal does not support replicating TMap properties.
 *  Replicated to all clients (owner UI reads it, server mutates it).
 */
UCLASS(ClassGroup = (Farm), meta = (BlueprintSpawnableComponent))
class FARMGAME_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Adds Amount of ItemName (negative removes). Server side. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void AddItem(FName ItemName, int32 Amount = 1);

	/** Removes Amount of ItemName if enough are available. Returns true on success. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool RemoveItem(FName ItemName, int32 Amount = 1);

	/** Removes every item (used when loading a save or starting a new game). Server side. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ClearItems();

	/** How many of ItemName the player owns */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetItemCount(FName ItemName) const;

	/** All items, for UI */
	const TArray<FInventoryItem>& GetItems() const { return Items; }

protected:
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Inventory")
	TArray<FInventoryItem> Items;
};

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InventoryComponent.generated.h"

/**
 *  Simple per-player inventory: item name -> count.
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

	/** How many of ItemName the player owns */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetItemCount(FName ItemName) const;

	/** All items, for UI */
	const TMap<FName, int32>& GetItems() const { return Items; }

protected:
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Inventory")
	TMap<FName, int32> Items;
};

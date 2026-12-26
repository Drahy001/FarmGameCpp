// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** One item the farm knows about: display name, sell price and the description shown in the inventory */
struct FFarmItemDef
{
	FName Id;
	const TCHAR* Name;
	int32 SellPrice;
	bool bSeed;
	const TCHAR* Description;
};

/** Single source of truth for item names, sell prices and descriptions (used by the character and the HUD) */
namespace FarmItems
{
	/** Definition for an item id, or nullptr when the id is unknown */
	const FFarmItemDef* Find(FName ItemId);

	/** Display name in Turkish (falls back to the raw id) */
	FString GetDisplayName(FName ItemId);

	/** Sell price per item (0 = cannot be sold) */
	int32 GetSellPrice(FName ItemId);

	/** True for seed items (planted from the seed hotbar) */
	bool IsSeed(FName ItemId);

	/** Inventory description (empty for unknown ids) */
	FString GetDescription(FName ItemId);
}

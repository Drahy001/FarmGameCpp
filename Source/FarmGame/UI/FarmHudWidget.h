// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class APlayerController;
class AFarmCharacter;

/**
 *  Pure C++ Slate HUD:
 *  - crosshair and bottom-center toast
 *  - top-left: money, farm level, harvests, water tank and quick resources
 *  - top-center: compass
 *  - top-right: day / time, player label and today's co-op order
 *  - bottom: selected item description, build hotbar (6-0) and seed hotbar (1-5, Q, E)
 *  - inventory window (I): grid of square item slots, hover description, mouse wheel scroll
 *  - workshop crafting panel and the host's save prompt
 */
class SFarmHudWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFarmHudWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	AFarmCharacter* GetFarmCharacter() const;

	FText GetMoneyText() const;
	FText GetMessageText() const;
	FSlateColor GetMessageColor() const;
	FText GetPlayerLabel() const;
	FText GetDayTimeText() const;
	FText GetProgressText() const;
	FText GetCompassText() const;
	FText GetOrderText() const;
	FText GetSelectedDescriptionText() const;

	/** Host-only startup prompt shown while a save exists and the host has not chosen yet */
	EVisibility GetSavePromptVisibility() const;
	FText GetSaveSummaryText() const;
	FReply OnContinueClicked();
	FReply OnNewGameClicked();

	/** Inventory window (opened with I): square item slots + hover description */
	EVisibility GetInventoryVisibility() const;
	FText GetQuickResourcesText() const;
	FText GetSlotNameText(FName ItemId) const;
	FText GetSlotCountText(FName ItemId) const;
	FSlateColor GetInventorySlotColor(FName ItemId) const;
	void OnInventorySlotHovered(FName ItemId);
	void OnInventorySlotUnhovered();
	FText GetHoveredTitleText() const;
	FText GetHoveredDescriptionText() const;
	FReply OnCloseInventoryClicked();
	int32 GetOwnedCount(FName ItemId) const;

	/** Workshop crafting panel (opened by interacting with the workshop table) */
	EVisibility GetCraftingVisibility() const;
	FText GetRecipeCost(int32 RecipeIndex) const;
	FText GetCraftButtonText(int32 RecipeIndex) const;
	bool IsCraftButtonEnabled(int32 RecipeIndex) const;
	FReply OnCraftClicked(int32 RecipeIndex);
	FReply OnCloseWorkshopClicked();

	/** Friendly display name for known inventory item ids */
	FString GetItemDisplayName(FName ItemName) const;
	FText GetItemDescriptionText(FName ItemName) const;

	/** Hotbar helpers (SlotIndex = 0..MaxHotbarSlots-1) */
	FText GetHotbarSlotText(int32 SlotIndex) const;
	FSlateColor GetHotbarSlotBackground(int32 SlotIndex) const;
	EVisibility GetHotbarSlotVisibility(int32 SlotIndex) const;

	/** Build hotbar helpers (keys 6-0: SlotIndex = 0..MaxBuildSlots-1) */
	FText GetBuildSlotText(int32 SlotIndex) const;
	FSlateColor GetBuildSlotBackground(int32 SlotIndex) const;

	/** Item currently under the mouse in the inventory window (None when nothing is hovered) */
	FName HoveredInventoryItem;

	TWeakObjectPtr<APlayerController> PlayerController;
};

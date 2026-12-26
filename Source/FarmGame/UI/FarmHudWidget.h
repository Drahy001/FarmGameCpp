// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class APlayerController;
class AFarmCharacter;

/**
 *  Pure C++ Slate HUD:
 *  - crosshair
 *  - top-left panel: money, seeds, inventory list
 *  - top-right: player label ("Oyuncu 1" / "Oyuncu 2")
 *  - bottom-center toast message (fades out)
 *  - bottom-left controls hint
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
	FText GetInventoryText() const;
	FText GetMessageText() const;
	FSlateColor GetMessageColor() const;
	FText GetPlayerLabel() const;
	FText GetDayTimeText() const;

	/** Host-only startup prompt shown while a save exists and the host has not chosen yet */
	EVisibility GetSavePromptVisibility() const;
	FText GetSaveSummaryText() const;
	FReply OnContinueClicked();
	FReply OnNewGameClicked();

	/** Friendly display name for known inventory item ids */
	FString GetItemDisplayName(FName ItemName) const;

	/** Hotbar helpers (SlotIndex = 0..MaxHotbarSlots-1) */
	FText GetHotbarSlotText(int32 SlotIndex) const;
	FSlateColor GetHotbarSlotBackground(int32 SlotIndex) const;
	EVisibility GetHotbarSlotVisibility(int32 SlotIndex) const;

	TWeakObjectPtr<APlayerController> PlayerController;
};

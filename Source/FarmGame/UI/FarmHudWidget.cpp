// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmHudWidget.h"
#include "../FarmCharacter.h"
#include "../FarmGameMode.h"
#include "../FarmGameState.h"
#include "../InventoryComponent.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SFarmHudWidget::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;

	static const FSlateRoundedBoxBrush PanelBrush(
		FLinearColor(0.02f, 0.025f, 0.02f, 0.78f), 10.f,
		FLinearColor(1.f, 1.f, 1.f, 0.12f), 1.f);

	// White rounded brush tinted per slot through BorderBackgroundColor
	static const FSlateRoundedBoxBrush SlotBrush(
		FLinearColor::White, 8.f,
		FLinearColor(1.f, 1.f, 1.f, 0.35f), 1.f);

	const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 22);
	const FSlateFontInfo HeaderFont = FCoreStyle::GetDefaultFontStyle("Bold", 12);
	const FSlateFontInfo StatFont = FCoreStyle::GetDefaultFontStyle("Regular", 17);
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Regular", 12);
	const FSlateFontInfo ToastFont = FCoreStyle::GetDefaultFontStyle("Bold", 20);
	const FSlateFontInfo CrossFont = FCoreStyle::GetDefaultFontStyle("Bold", 18);

	// Bottom hotbar: one box per slot (1-5), selected slot highlighted.
	TSharedRef<SHorizontalBox> HotbarBox = SNew(SHorizontalBox);
	for (int32 SlotIndex = 0; SlotIndex < AFarmCharacter::MaxHotbarSlots; ++SlotIndex)
	{
		HotbarBox->AddSlot()
		.AutoWidth()
		.Padding(4.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(&SlotBrush)
			.BorderBackgroundColor(this, &SFarmHudWidget::GetHotbarSlotBackground, SlotIndex)
			.Padding(FMargin(14.f, 7.f))
			.Visibility(this, &SFarmHudWidget::GetHotbarSlotVisibility, SlotIndex)
			[
				SNew(STextBlock)
				.Text(this, &SFarmHudWidget::GetHotbarSlotText, SlotIndex)
				.Font(StatFont)
			]
		];
	}

	ChildSlot
	[
		SNew(SOverlay)

		// Crosshair
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("+")))
			.Font(CrossFont)
			.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.75f)))
		]

		// Top-left stats + inventory panel
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(24.f)
		[
			SNew(SBorder)
			.BorderImage(&PanelBrush)
			.Padding(FMargin(20.f, 16.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("FARM")))
					.Font(TitleFont)
					.ColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.95f, 0.8f)))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(this, &SFarmHudWidget::GetMoneyText)
					.Font(StatFont)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 4.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("ENVANTER")))
					.Font(HeaderFont)
					.ColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f)))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(this, &SFarmHudWidget::GetInventoryText)
					.Font(StatFont)
				]
			]
		]

		// Top-right day/time + player label
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(24.f)
		[
			SNew(SBorder)
			.BorderImage(&PanelBrush)
			.Padding(FMargin(16.f, 10.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					SNew(STextBlock)
					.Text(this, &SFarmHudWidget::GetDayTimeText)
					.Font(StatFont)
					.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.93f, 0.75f)))
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 4.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(this, &SFarmHudWidget::GetPlayerLabel)
					.Font(StatFont)
					.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.8f)))
				]
			]
		]

		// Bottom-center toast message
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.f, 0.f, 0.f, 96.f)
		[
			SNew(STextBlock)
			.Text(this, &SFarmHudWidget::GetMessageText)
			.ColorAndOpacity(this, &SFarmHudWidget::GetMessageColor)
			.Font(ToastFont)
		]

		// Bottom-center hotbar
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.f, 0.f, 0.f, 36.f)
		[
			HotbarBox
		]

		// Bottom-left controls hint
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(24.f, 24.f, 24.f, 8.f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("WASD: hareket   |   1-5: tohum sec   |   Sol Tik: ekim / hasat / sat / tohum al   |   Yatak: uyu")))
			.Font(SmallFont)
			.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.6f)))
		]

		// Host-only save prompt ("Devam et" / "Yeni oyun"), on top of everything else
		+ SOverlay::Slot()
		[
			SNew(SOverlay)
			.Visibility(this, &SFarmHudWidget::GetSavePromptVisibility)

			// Dimmed background
			+ SOverlay::Slot()
			[
				SNew(SColorBlock)
				.Color(FLinearColor(0.f, 0.f, 0.f, 0.6f))
			]

			// Centered dialog
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(&PanelBrush)
				.Padding(FMargin(40.f, 32.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Kayit bulundu")))
						.Font(TitleFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.95f, 0.8f)))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(this, &SFarmHudWidget::GetSaveSummaryText)
						.Font(StatFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.93f, 0.75f)))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Devam etmek icin birini sec")))
						.Font(SmallFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.6f)))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 24.f, 0.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(FSlateColor(FLinearColor(0.24f, 0.42f, 0.18f, 1.f)))
							.ContentPadding(FMargin(28.f, 14.f))
							.OnClicked(this, &SFarmHudWidget::OnContinueClicked)
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("Devam et")))
								.Font(StatFont)
								.ColorAndOpacity(FSlateColor(FLinearColor::White))
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f, 0.f, 0.f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(FSlateColor(FLinearColor(0.32f, 0.24f, 0.18f, 1.f)))
							.ContentPadding(FMargin(28.f, 14.f))
							.OnClicked(this, &SFarmHudWidget::OnNewGameClicked)
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("Yeni oyun")))
								.Font(StatFont)
								.ColorAndOpacity(FSlateColor(FLinearColor::White))
							]
						]
					]
				]
			]
		]
	];
}

AFarmCharacter* SFarmHudWidget::GetFarmCharacter() const
{
	APlayerController* PC = PlayerController.Get();
	return PC ? Cast<AFarmCharacter>(PC->GetPawn()) : nullptr;
}

FText SFarmHudWidget::GetMoneyText() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	return FText::FromString(C ? FString::Printf(TEXT("Para: %d"), C->Money) : TEXT("Para: -"));
}

FText SFarmHudWidget::GetInventoryText() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	const UInventoryComponent* Inv = C ? C->GetInventory() : nullptr;
	if (!Inv || Inv->GetItems().Num() == 0)
	{
		return FText::FromString(TEXT("Bos"));
	}

	FString Out;
	for (const FInventoryItem& Item : Inv->GetItems())
	{
		if (!Out.IsEmpty())
		{
			Out += TEXT("\n");
		}
		Out += FString::Printf(TEXT("%s x%d"), *GetItemDisplayName(Item.ItemName), Item.Count);
	}
	return FText::FromString(Out);
}

FString SFarmHudWidget::GetItemDisplayName(FName ItemName) const
{
	const AFarmCharacter* C = GetFarmCharacter();
	if (C)
	{
		if (ItemName == C->SeedItemName)
		{
			return TEXT("Gul Tohumu");
		}
		if (ItemName == C->RoseItemName)
		{
			return TEXT("Gul");
		}
	}
	return ItemName.ToString();
}

FText SFarmHudWidget::GetHotbarSlotText(int32 SlotIndex) const
{
	const AFarmCharacter* C = GetFarmCharacter();
	if (!C || !C->Hotbar.IsValidIndex(SlotIndex))
	{
		return FText::GetEmpty();
	}

	const FHotbarSlot& Slot = C->Hotbar[SlotIndex];
	const UInventoryComponent* Inv = C->GetInventory();
	const int32 Count = Inv ? Inv->GetItemCount(Slot.SeedItemName) : 0;
	return FText::FromString(FString::Printf(TEXT("%d  %s x%d"), SlotIndex + 1, *GetItemDisplayName(Slot.SeedItemName), Count));
}

FSlateColor SFarmHudWidget::GetHotbarSlotBackground(int32 SlotIndex) const
{
	const AFarmCharacter* C = GetFarmCharacter();
	const bool bSelected = C && C->SelectedHotbarSlot == SlotIndex;
	return FSlateColor(bSelected
		? FLinearColor(0.24f, 0.42f, 0.18f, 0.95f)
		: FLinearColor(0.02f, 0.025f, 0.02f, 0.78f));
}

EVisibility SFarmHudWidget::GetHotbarSlotVisibility(int32 SlotIndex) const
{
	const AFarmCharacter* C = GetFarmCharacter();
	return (C && SlotIndex < C->GetHotbarNum()) ? EVisibility::Visible : EVisibility::Collapsed;
}

FText SFarmHudWidget::GetMessageText() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	if (!C || !C->GetWorld() || C->LastMessage.IsEmpty())
	{
		return FText::GetEmpty();
	}

	const float Age = C->GetWorld()->GetTimeSeconds() - C->LastMessageTime;
	return Age <= 3.f ? FText::FromString(C->LastMessage) : FText::GetEmpty();
}

FSlateColor SFarmHudWidget::GetMessageColor() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	if (!C || !C->GetWorld())
	{
		return FSlateColor(FLinearColor::White);
	}

	const float Age = C->GetWorld()->GetTimeSeconds() - C->LastMessageTime;
	const float Alpha = Age > 2.5f ? FMath::Clamp(1.f - (Age - 2.5f) / 0.5f, 0.f, 1.f) : 1.f;
	FLinearColor Color = C->LastMessageColor;
	Color.A = Alpha;
	return FSlateColor(Color);
}

FText SFarmHudWidget::GetPlayerLabel() const
{
	// PlayerSlot is 0/1 regardless of net mode (PlayerState ids start at 256 in standalone games).
	if (const AFarmCharacter* C = GetFarmCharacter())
	{
		return FText::FromString(FString::Printf(TEXT("Oyuncu %d"), C->PlayerSlot + 1));
	}
	return FText::FromString(TEXT("Oyuncu -"));
}

EVisibility SFarmHudWidget::GetSavePromptVisibility() const
{
	const UWorld* World = PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr;
	const AFarmGameMode* GameMode = World ? World->GetAuthGameMode<AFarmGameMode>() : nullptr;
	return (GameMode && GameMode->IsWaitingForSaveChoice()) ? EVisibility::Visible : EVisibility::Collapsed;
}

FText SFarmHudWidget::GetSaveSummaryText() const
{
	const UWorld* World = PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr;
	const AFarmGameMode* GameMode = World ? World->GetAuthGameMode<AFarmGameMode>() : nullptr;
	return FText::FromString(GameMode ? GameMode->GetPendingSaveSummary() : FString());
}

FReply SFarmHudWidget::OnContinueClicked()
{
	if (UWorld* World = PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr)
	{
		if (AFarmGameMode* GameMode = World->GetAuthGameMode<AFarmGameMode>())
		{
			GameMode->RequestContinueGame();
		}
	}
	return FReply::Handled();
}

FReply SFarmHudWidget::OnNewGameClicked()
{
	if (UWorld* World = PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr)
	{
		if (AFarmGameMode* GameMode = World->GetAuthGameMode<AFarmGameMode>())
		{
			GameMode->RequestNewGame();
		}
	}
	return FReply::Handled();
}

FText SFarmHudWidget::GetDayTimeText() const
{
	const UWorld* World = PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr;
	const AFarmGameState* GameState = World ? World->GetGameState<AFarmGameState>() : nullptr;
	if (!GameState)
	{
		return FText::FromString(TEXT("Gun -  --:--"));
	}

	const int32 TotalMinutes = FMath::FloorToInt(GameState->TimeOfDay * 60.f) % (24 * 60);
	return FText::FromString(FString::Printf(TEXT("Gun %d  %02d:%02d"), GameState->Day, TotalMinutes / 60, TotalMinutes % 60));
}

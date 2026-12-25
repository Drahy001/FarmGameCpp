// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmHudWidget.h"
#include "../FarmCharacter.h"
#include "../InventoryComponent.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Styling/CoreStyle.h"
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

	const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 22);
	const FSlateFontInfo HeaderFont = FCoreStyle::GetDefaultFontStyle("Bold", 12);
	const FSlateFontInfo StatFont = FCoreStyle::GetDefaultFontStyle("Regular", 17);
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Regular", 12);
	const FSlateFontInfo ToastFont = FCoreStyle::GetDefaultFontStyle("Bold", 20);
	const FSlateFontInfo CrossFont = FCoreStyle::GetDefaultFontStyle("Bold", 18);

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
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(this, &SFarmHudWidget::GetSeedText)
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

		// Top-right player label
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(24.f)
		[
			SNew(SBorder)
			.BorderImage(&PanelBrush)
			.Padding(FMargin(16.f, 10.f))
			[
				SNew(STextBlock)
				.Text(this, &SFarmHudWidget::GetPlayerLabel)
				.Font(StatFont)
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

		// Bottom-left controls hint
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(24.f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("WASD: hareket   |   Sol Tik: ekim / hasat / sat / tohum al")))
			.Font(SmallFont)
			.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.6f)))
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

FText SFarmHudWidget::GetSeedText() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	return FText::FromString(C ? FString::Printf(TEXT("Tohum: %d"), C->SeedCount) : TEXT("Tohum: -"));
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
		Out += FString::Printf(TEXT("%s x%d"), *Item.ItemName.ToString(), Item.Count);
	}
	return FText::FromString(Out);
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
	const APlayerController* PC = PlayerController.Get();
	const int32 PlayerId = (PC && PC->PlayerState) ? PC->PlayerState->GetPlayerId() : 0;
	return FText::FromString(FString::Printf(TEXT("Oyuncu %d"), PlayerId + 1));
}

// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmHudWidget.h"
#include "../FarmCharacter.h"
#include "../FarmGameMode.h"
#include "../FarmGameState.h"
#include "../FarmItems.h"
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
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** Inventory grid order: every item the game knows (count 0 shows as an empty square) */
	const TCHAR* const KnownInventoryItemIds[] = {
		TEXT("Rose"), TEXT("Bouquet"), TEXT("RoseSeed"), TEXT("Wood"), TEXT("Stone"), TEXT("WaterCan"),
		TEXT("WheatSeed"), TEXT("Wheat"), TEXT("CornSeed"), TEXT("Corn"), TEXT("TomatoSeed"), TEXT("Tomato"),
		TEXT("StrawberrySeed"), TEXT("Strawberry"), TEXT("PumpkinSeed"), TEXT("Pumpkin"), TEXT("SunflowerSeed"), TEXT("Sunflower"),
		TEXT("Table"), TEXT("Chair"), TEXT("Fence"), TEXT("Crate"), TEXT("Lamp")
	};

	/** Squares per row in the inventory window */
	const int32 InventoryColumns = 6;

	/** Compass labels, clockwise from north */
	const TCHAR* const CompassNames[] = { TEXT("K"), TEXT("KD"), TEXT("D"), TEXT("GD"), TEXT("G"), TEXT("GB"), TEXT("B"), TEXT("KB") };

	/** Keys of the seed hotbar slots (1-5, Q, E) */
	const TCHAR* const SeedKeyLabels[] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("Q"), TEXT("E") };

	/** Keys of the build hotbar slots (6-0) */
	const TCHAR* const BuildKeyLabels[] = { TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"), TEXT("0") };

	bool IsSeedItem(FName ItemId)
	{
		return FarmItems::IsSeed(ItemId);
	}
}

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
	const FSlateFontInfo SlotNameFont = FCoreStyle::GetDefaultFontStyle("Regular", 11);
	const FSlateFontInfo SlotCountFont = FCoreStyle::GetDefaultFontStyle("Bold", 20);

	// Bottom seed hotbar: keys 1-5, Q, E (selected slot highlighted)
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
			.Padding(FMargin(12.f, 7.f))
			.Visibility(this, &SFarmHudWidget::GetHotbarSlotVisibility, SlotIndex)
			[
				SNew(STextBlock)
				.Text(this, &SFarmHudWidget::GetHotbarSlotText, SlotIndex)
				.Font(SmallFont)
			]
		];
	}

	// Build hotbar: keys 6-0 (crafted tables, chairs, fences, crates, lamps)
	TSharedRef<SHorizontalBox> BuildHotbarBox = SNew(SHorizontalBox);
	for (int32 SlotIndex = 0; SlotIndex < AFarmCharacter::MaxBuildSlots; ++SlotIndex)
	{
		BuildHotbarBox->AddSlot()
		.AutoWidth()
		.Padding(4.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(&SlotBrush)
			.BorderBackgroundColor(this, &SFarmHudWidget::GetBuildSlotBackground, SlotIndex)
			.Padding(FMargin(12.f, 5.f))
			[
				SNew(STextBlock)
				.Text(this, &SFarmHudWidget::GetBuildSlotText, SlotIndex)
				.Font(SmallFont)
			]
		];
	}

	// Workshop crafting panel: two columns of compact recipe rows (texts update live)
	const FSlateFontInfo RecipeTitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 16);
	const FSlateFontInfo RecipeSmallFont = FCoreStyle::GetDefaultFontStyle("Regular", 11);
	TSharedRef<SVerticalBox> LeftRecipeBox = SNew(SVerticalBox);
	TSharedRef<SVerticalBox> RightRecipeBox = SNew(SVerticalBox);
	const TArray<FCraftRecipe>& Recipes = AFarmCharacter::GetCraftRecipes();

	auto AddRecipeRow = [this, &Recipes, &RecipeTitleFont, &RecipeSmallFont, &StatFont](TSharedRef<SVerticalBox> Box, int32 RecipeIndex)
	{
		if (!Recipes.IsValidIndex(RecipeIndex))
		{
			return;
		}

		Box->AddSlot()
		.AutoHeight()
		.Padding(0.f, 4.f)
		[
			SNew(SBorder)
			.BorderImage(&SlotBrush)
			.BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.07f))
			.Padding(FMargin(12.f, 8.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.f)
				.VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(Recipes[RecipeIndex].Title))
						.Font(RecipeTitleFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.96f, 0.85f)))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 1.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(Recipes[RecipeIndex].Description))
						.Font(RecipeSmallFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.7f)))
						.AutoWrapText(true)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(this, &SFarmHudWidget::GetRecipeCost, RecipeIndex)
						.Font(RecipeSmallFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.45f)))
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(12.f, 0.f, 0.f, 0.f)
				[
					SNew(SButton)
					.ButtonColorAndOpacity(FSlateColor(FLinearColor(0.24f, 0.42f, 0.18f, 1.f)))
					.ContentPadding(FMargin(16.f, 8.f))
					.IsEnabled(this, &SFarmHudWidget::IsCraftButtonEnabled, RecipeIndex)
					.OnClicked(FOnClicked::CreateSP(this, &SFarmHudWidget::OnCraftClicked, RecipeIndex))
					[
						SNew(STextBlock)
						.Text(this, &SFarmHudWidget::GetCraftButtonText, RecipeIndex)
						.Font(StatFont)
						.ColorAndOpacity(FSlateColor(FLinearColor::White))
					]
				]
			]
		];
	};

	const int32 HalfCount = (Recipes.Num() + 1) / 2;
	for (int32 RecipeIndex = 0; RecipeIndex < Recipes.Num(); ++RecipeIndex)
	{
		AddRecipeRow(RecipeIndex < HalfCount ? LeftRecipeBox : RightRecipeBox, RecipeIndex);
	}

	// Inventory window: a grid of square slots inside a scroll box (mouse wheel scrolls the rows)
	TSharedRef<SWrapBox> InventoryGrid = SNew(SWrapBox)
		.UseAllottedSize(true);
	for (const TCHAR* ItemIdRaw : KnownInventoryItemIds)
	{
		const FName ItemId(ItemIdRaw);
		InventoryGrid->AddSlot()
		.Padding(4.f)
		[
			SNew(SBox)
			.WidthOverride(104.f)
			.HeightOverride(104.f)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(this, &SFarmHudWidget::GetInventorySlotColor, ItemId)
				.ContentPadding(FMargin(6.f, 8.f))
				.OnHovered(FSimpleDelegate::CreateLambda([this, ItemId]() { OnInventorySlotHovered(ItemId); }))
				.OnUnhovered(FSimpleDelegate::CreateLambda([this]() { OnInventorySlotUnhovered(); }))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.FillHeight(1.f)
					.VAlign(VAlign_Center)
					.HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Text(this, &SFarmHudWidget::GetSlotNameText, ItemId)
						.Font(SlotNameFont)
						.Justification(ETextJustify::Center)
						.AutoWrapText(true)
						.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.96f, 0.85f)))
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					.Padding(0.f, 4.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(this, &SFarmHudWidget::GetSlotCountText, ItemId)
						.Font(SlotCountFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.45f)))
					]
				]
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

		// Top-left stats panel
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
					.Text(this, &SFarmHudWidget::GetProgressText)
					.Font(SmallFont)
					.ColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.95f, 1.f)))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("KAYNAKLAR")))
					.Font(HeaderFont)
					.ColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f)))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(this, &SFarmHudWidget::GetQuickResourcesText)
					.Font(StatFont)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("I: Envanter   |   R: sula   |   Tekerlek: envanter kaydir")))
					.Font(SmallFont)
					.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.55f)))
				]
			]
		]

		// Top-center compass
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(0.f, 24.f, 0.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(&PanelBrush)
			.Padding(FMargin(18.f, 6.f))
			[
				SNew(STextBlock)
				.Text(this, &SFarmHudWidget::GetCompassText)
				.Font(StatFont)
				.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.96f, 0.85f)))
			]
		]

		// Top-right day/time + player label + order board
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
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 12.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(this, &SFarmHudWidget::GetOrderText)
					.Font(SmallFont)
					.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.9f, 0.6f)))
					.Justification(ETextJustify::Right)
				]
			]
		]

		// Bottom-center toast message
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.f, 0.f, 0.f, 170.f)
		[
			SNew(STextBlock)
			.Text(this, &SFarmHudWidget::GetMessageText)
			.ColorAndOpacity(this, &SFarmHudWidget::GetMessageColor)
			.Font(ToastFont)
		]

		// Bottom-center: selected item description, build hotbar (6-0) above the seed hotbar (1-5, Q, E)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.f, 0.f, 0.f, 30.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 8.f)
			[
				SNew(STextBlock)
				.Text(this, &SFarmHudWidget::GetSelectedDescriptionText)
				.Font(SmallFont)
				.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.85f)))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				BuildHotbarBox
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 0.f)
			[
				HotbarBox
			]
		]

		// Bottom-left controls hint
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(24.f, 24.f, 24.f, 8.f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("WASD: hareket  |  1-5,Q,E: tohum  |  6-0: yapi  |  R: sula  |  I: envanter  |  Sol tik: ekim / hasat / kaynak / tezgah / kuyu / pano / fener  |  Sag tik: sandiktan al")))
			.Font(SmallFont)
			.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.6f)))
		]

		// Inventory window (I): square slots + hover description
		+ SOverlay::Slot()
		[
			SNew(SOverlay)
			.Visibility(this, &SFarmHudWidget::GetInventoryVisibility)

			+ SOverlay::Slot()
			[
				SNew(SColorBlock)
				.Color(FLinearColor(0.f, 0.f, 0.f, 0.45f))
			]

			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(&PanelBrush)
				.Padding(FMargin(26.f, 20.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("ENVANTER")))
						.Font(TitleFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.95f, 0.8f)))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Tekerlek: kaydir   |   Karenin ustune gel: aciklama   |   I: kapat")))
						.Font(SmallFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.6f)))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
					[
						SNew(SBox)
						.WidthOverride(InventoryColumns * 112.f + 28.f)
						.HeightOverride(4 * 112.f + 8.f)
						[
							SNew(SScrollBox)
							.ScrollBarVisibility(EVisibility::Visible)
							+ SScrollBox::Slot()
							[
								SNew(SBox)
								.WidthOverride(InventoryColumns * 112.f)
								[
									InventoryGrid
								]
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
					[
						SNew(SBorder)
						.BorderImage(&SlotBrush)
						.BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.06f))
						.Padding(FMargin(14.f, 8.f))
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock)
								.Text(this, &SFarmHudWidget::GetHoveredTitleText)
								.Font(RecipeTitleFont)
								.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.45f)))
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
							[
								SNew(STextBlock)
								.Text(this, &SFarmHudWidget::GetHoveredDescriptionText)
								.Font(RecipeSmallFont)
								.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.85f)))
								.AutoWrapText(true)
								.WrapTextAt(620.f)
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
					[
						SNew(SButton)
						.ButtonColorAndOpacity(FSlateColor(FLinearColor(0.32f, 0.24f, 0.18f, 1.f)))
						.ContentPadding(FMargin(32.f, 12.f))
						.OnClicked(this, &SFarmHudWidget::OnCloseInventoryClicked)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Kapat (I)")))
							.Font(StatFont)
							.ColorAndOpacity(FSlateColor(FLinearColor::White))
						]
					]
				]
			]
		]

		// Workshop crafting panel (interact with the workshop table)
		+ SOverlay::Slot()
		[
			SNew(SOverlay)
			.Visibility(this, &SFarmHudWidget::GetCraftingVisibility)

			+ SOverlay::Slot()
			[
				SNew(SColorBlock)
				.Color(FLinearColor(0.f, 0.f, 0.f, 0.55f))
			]

			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(&PanelBrush)
				.Padding(FMargin(34.f, 24.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("ATOLYE")))
						.Font(TitleFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.95f, 0.8f)))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Agaclardan Odun, kayalardan Tas topla; burada uret ve yukselt. Seviye arttikca yeni tarifler acilir.")))
						.Font(SmallFont)
						.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.65f)))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(1.f)
						.Padding(0.f, 0.f, 8.f, 0.f)
						[
							LeftRecipeBox
						]
						+ SHorizontalBox::Slot()
						.FillWidth(1.f)
						.Padding(8.f, 0.f, 0.f, 0.f)
						[
							RightRecipeBox
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
					[
						SNew(SButton)
						.ButtonColorAndOpacity(FSlateColor(FLinearColor(0.32f, 0.24f, 0.18f, 1.f)))
						.ContentPadding(FMargin(32.f, 12.f))
						.OnClicked(this, &SFarmHudWidget::OnCloseWorkshopClicked)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Kapat")))
							.Font(StatFont)
							.ColorAndOpacity(FSlateColor(FLinearColor::White))
						]
					]
				]
			]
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

FText SFarmHudWidget::GetProgressText() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	if (!C)
	{
		return FText::FromString(TEXT("Seviye -"));
	}

	return FText::FromString(FString::Printf(TEXT("Seviye %d  (XP %d/100)   Hasat: %d   Su: %d/%d"),
		C->GetFarmLevel(), C->FarmXP % 100, C->HarvestCount, C->WaterTank, AFarmCharacter::MaxWaterTank));
}

FText SFarmHudWidget::GetCompassText() const
{
	const APlayerController* PC = PlayerController.Get();
	if (!PC)
	{
		return FText::FromString(TEXT("-"));
	}

	// Yaw 0 = north (K), 90 = east (D), 180 = south (G), 270 = west (B)
	const float Heading = FMath::Fmod(PC->GetControlRotation().Yaw + 360.f, 360.f);
	const int32 Index = FMath::RoundToInt(Heading / 45.f) % 8;
	return FText::FromString(FString::Printf(TEXT("[ %s  %03d ]"), CompassNames[Index], FMath::RoundToInt(Heading) % 360));
}

FText SFarmHudWidget::GetOrderText() const
{
	const UWorld* World = PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr;
	const AFarmGameState* GameState = World ? World->GetGameState<AFarmGameState>() : nullptr;
	if (!GameState || GameState->CurrentOrder.ItemA.IsNone())
	{
		return FText::FromString(TEXT("Gorev: yok"));
	}

	const FFarmOrder& Order = GameState->CurrentOrder;
	return FText::FromString(FString::Printf(TEXT("GOREV (ortak)\n%d %s + %d %s -> %d para\n%s"),
		Order.CountA, *GetItemDisplayName(Order.ItemA), Order.CountB, *GetItemDisplayName(Order.ItemB), Order.Reward,
		Order.bDone ? TEXT("Teslim edildi!") : TEXT("Siparis panosuna sol tikla")));
}

FText SFarmHudWidget::GetSelectedDescriptionText() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	if (!C)
	{
		return FText::GetEmpty();
	}

	const UInventoryComponent* Inv = C->GetInventory();
	FName ItemId;
	if (C->SelectedBuildSlot >= 0 && AFarmCharacter::GetBuildItems().IsValidIndex(C->SelectedBuildSlot))
	{
		ItemId = AFarmCharacter::GetBuildItems()[C->SelectedBuildSlot];
	}
	else if (C->Hotbar.IsValidIndex(C->SelectedHotbarSlot))
	{
		ItemId = C->Hotbar[C->SelectedHotbarSlot].SeedItemName;
	}
	if (ItemId.IsNone())
	{
		return FText::GetEmpty();
	}

	const int32 Count = Inv ? Inv->GetItemCount(ItemId) : 0;
	return FText::FromString(FString::Printf(TEXT("%s x%d - %s"), *GetItemDisplayName(ItemId), Count, *GetItemDescriptionText(ItemId).ToString()));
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

EVisibility SFarmHudWidget::GetInventoryVisibility() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	if (!C || !C->IsInventoryMenuOpen())
	{
		return EVisibility::Collapsed;
	}

	const UWorld* World = PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr;
	const AFarmGameMode* GameMode = World ? World->GetAuthGameMode<AFarmGameMode>() : nullptr;
	if (GameMode && GameMode->IsWaitingForSaveChoice())
	{
		return EVisibility::Collapsed;
	}
	return EVisibility::Visible;
}

int32 SFarmHudWidget::GetOwnedCount(FName ItemId) const
{
	const AFarmCharacter* C = GetFarmCharacter();
	const UInventoryComponent* Inv = C ? C->GetInventory() : nullptr;
	return Inv ? Inv->GetItemCount(ItemId) : 0;
}

FText SFarmHudWidget::GetSlotNameText(FName ItemId) const
{
	return FText::FromString(GetItemDisplayName(ItemId));
}

FText SFarmHudWidget::GetSlotCountText(FName ItemId) const
{
	const int32 Count = GetOwnedCount(ItemId);
	return FText::FromString(Count > 0 ? FString::Printf(TEXT("x%d"), Count) : TEXT("-"));
}

FSlateColor SFarmHudWidget::GetInventorySlotColor(FName ItemId) const
{
	FLinearColor Color(0.14f, 0.15f, 0.13f, 0.9f);
	const FString Name = ItemId.ToString();

	if (IsSeedItem(ItemId))
	{
		Color = FLinearColor(0.2f, 0.42f, 0.2f, 0.95f);
	}
	else if (Name == TEXT("Rose") || Name == TEXT("Bouquet"))
	{
		Color = FLinearColor(0.5f, 0.14f, 0.22f, 0.95f);
	}
	else if (Name == TEXT("Wheat") || Name == TEXT("Corn") || Name == TEXT("Sunflower"))
	{
		Color = FLinearColor(0.6f, 0.46f, 0.14f, 0.95f);
	}
	else if (Name == TEXT("Tomato") || Name == TEXT("Strawberry") || Name == TEXT("Pumpkin"))
	{
		Color = FLinearColor(0.62f, 0.3f, 0.12f, 0.95f);
	}
	else if (Name == TEXT("Wood"))
	{
		Color = FLinearColor(0.38f, 0.26f, 0.14f, 0.95f);
	}
	else if (Name == TEXT("Stone"))
	{
		Color = FLinearColor(0.36f, 0.38f, 0.42f, 0.95f);
	}
	else if (Name == TEXT("WaterCan"))
	{
		Color = FLinearColor(0.14f, 0.36f, 0.6f, 0.95f);
	}
	else
	{
		Color = FLinearColor(0.26f, 0.26f, 0.42f, 0.95f);
	}

	// Empty squares stay visible but dim, so the grid always shows the whole collection
	if (GetOwnedCount(ItemId) <= 0)
	{
		Color.A = 0.35f;
	}
	return FSlateColor(Color);
}

void SFarmHudWidget::OnInventorySlotHovered(FName ItemId)
{
	HoveredInventoryItem = ItemId;
}

void SFarmHudWidget::OnInventorySlotUnhovered()
{
	HoveredInventoryItem = NAME_None;
}

FText SFarmHudWidget::GetHoveredTitleText() const
{
	if (HoveredInventoryItem.IsNone())
	{
		return FText::FromString(TEXT("Bir esyanin ustune gel"));
	}
	return FText::FromString(FString::Printf(TEXT("%s x%d"), *GetItemDisplayName(HoveredInventoryItem), GetOwnedCount(HoveredInventoryItem)));
}

FText SFarmHudWidget::GetHoveredDescriptionText() const
{
	if (HoveredInventoryItem.IsNone())
	{
		return FText::GetEmpty();
	}
	return GetItemDescriptionText(HoveredInventoryItem);
}

FText SFarmHudWidget::GetQuickResourcesText() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	if (!C)
	{
		return FText::FromString(TEXT("Gul: -   Buket: -"));
	}

	return FText::FromString(FString::Printf(TEXT("Gul: %d   Buket: %d\nOdun: %d   Tas: %d"),
		GetOwnedCount(C->RoseItemName), GetOwnedCount(C->BouquetItemName),
		GetOwnedCount(C->WoodItemName), GetOwnedCount(C->StoneItemName)));
}

FReply SFarmHudWidget::OnCloseInventoryClicked()
{
	if (AFarmCharacter* C = GetFarmCharacter())
	{
		C->CloseInventoryMenu();
	}
	return FReply::Handled();
}

EVisibility SFarmHudWidget::GetCraftingVisibility() const
{
	const AFarmCharacter* C = GetFarmCharacter();
	if (!C || !C->IsCraftingMenuOpen())
	{
		return EVisibility::Collapsed;
	}

	const UWorld* World = PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr;
	const AFarmGameMode* GameMode = World ? World->GetAuthGameMode<AFarmGameMode>() : nullptr;
	if (GameMode && GameMode->IsWaitingForSaveChoice())
	{
		return EVisibility::Collapsed;
	}
	return EVisibility::Visible;
}

FText SFarmHudWidget::GetRecipeCost(int32 RecipeIndex) const
{
	const TArray<FCraftRecipe>& Recipes = AFarmCharacter::GetCraftRecipes();
	if (!Recipes.IsValidIndex(RecipeIndex))
	{
		return FText::GetEmpty();
	}

	const FCraftRecipe& Recipe = Recipes[RecipeIndex];
	TArray<FString> Parts;
	if (Recipe.CostWood > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d Odun"), Recipe.CostWood));
	}
	if (Recipe.CostStone > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d Tas"), Recipe.CostStone));
	}
	if (Recipe.CostMoney > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d Para"), Recipe.CostMoney));
	}
	if (Recipe.CostRose > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d Gul"), Recipe.CostRose));
	}
	if (Recipe.RequiredLevel > 1)
	{
		Parts.Add(FString::Printf(TEXT("Seviye %d"), Recipe.RequiredLevel));
	}
	return FText::FromString(Parts.Num() > 0 ? FString::Join(Parts, TEXT("  +  ")) : FString(TEXT("-")));
}

bool SFarmHudWidget::IsCraftButtonEnabled(int32 RecipeIndex) const
{
	const AFarmCharacter* C = GetFarmCharacter();
	const TArray<FCraftRecipe>& Recipes = AFarmCharacter::GetCraftRecipes();
	if (!C || !Recipes.IsValidIndex(RecipeIndex))
	{
		return false;
	}

	const FCraftRecipe& Recipe = Recipes[RecipeIndex];
	if (Recipe.RequiredLevel > C->GetFarmLevel())
	{
		return false;
	}
	if (Recipe.bOnceOnly && C->IsRecipeAlreadyOwned(RecipeIndex))
	{
		return false;
	}
	if ((RecipeIndex == 0 || RecipeIndex == 4) && !C->MyPlot)
	{
		return false;
	}
	return C->CanAffordRecipe(RecipeIndex);
}

FText SFarmHudWidget::GetCraftButtonText(int32 RecipeIndex) const
{
	const AFarmCharacter* C = GetFarmCharacter();
	const TArray<FCraftRecipe>& Recipes = AFarmCharacter::GetCraftRecipes();
	if (!C || !Recipes.IsValidIndex(RecipeIndex))
	{
		return FText::FromString(TEXT("Uret"));
	}

	const FCraftRecipe& Recipe = Recipes[RecipeIndex];
	if (Recipe.RequiredLevel > C->GetFarmLevel())
	{
		return FText::FromString(FString::Printf(TEXT("Seviye %d"), Recipe.RequiredLevel));
	}
	if (Recipe.bOnceOnly && C->IsRecipeAlreadyOwned(RecipeIndex))
	{
		return FText::FromString(TEXT("Alindi"));
	}
	if (!C->CanAffordRecipe(RecipeIndex))
	{
		return FText::FromString(TEXT("Yetersiz"));
	}
	return FText::FromString(TEXT("Uret"));
}

FReply SFarmHudWidget::OnCraftClicked(int32 RecipeIndex)
{
	if (AFarmCharacter* C = GetFarmCharacter())
	{
		C->RequestCraft(RecipeIndex);
	}
	return FReply::Handled();
}

FReply SFarmHudWidget::OnCloseWorkshopClicked()
{
	if (AFarmCharacter* C = GetFarmCharacter())
	{
		C->CloseCraftingMenu();
	}
	return FReply::Handled();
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
	return FText::FromString(FString::Printf(TEXT("%s  %s x%d"), SeedKeyLabels[SlotIndex], *GetItemDisplayName(Slot.SeedItemName), Count));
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

FText SFarmHudWidget::GetBuildSlotText(int32 SlotIndex) const
{
	const AFarmCharacter* C = GetFarmCharacter();
	const TArray<FName>& Items = AFarmCharacter::GetBuildItems();
	if (!C || !Items.IsValidIndex(SlotIndex))
	{
		return FText::GetEmpty();
	}

	const UInventoryComponent* Inv = C->GetInventory();
	const int32 Count = Inv ? Inv->GetItemCount(Items[SlotIndex]) : 0;
	return FText::FromString(FString::Printf(TEXT("%s  %s x%d"), BuildKeyLabels[SlotIndex], *AFarmCharacter::GetResourceDisplayName(Items[SlotIndex]), Count));
}

FSlateColor SFarmHudWidget::GetBuildSlotBackground(int32 SlotIndex) const
{
	const AFarmCharacter* C = GetFarmCharacter();
	const bool bSelected = C && C->SelectedBuildSlot == SlotIndex;
	return FSlateColor(bSelected
		? FLinearColor(0.58f, 0.43f, 0.14f, 0.97f)
		: FLinearColor(0.02f, 0.025f, 0.02f, 0.78f));
}

FString SFarmHudWidget::GetItemDisplayName(FName ItemName) const
{
	return FarmItems::GetDisplayName(ItemName);
}

FText SFarmHudWidget::GetItemDescriptionText(FName ItemId) const
{
	const FString Description = FarmItems::GetDescription(ItemId);
	return Description.IsEmpty() ? FText::GetEmpty() : FText::FromString(Description);
}

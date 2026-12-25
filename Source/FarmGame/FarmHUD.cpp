// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmHUD.h"
#include "FarmCharacter.h"
#include "InventoryComponent.h"

void AFarmHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	const AFarmCharacter* FarmCharacter = Cast<AFarmCharacter>(GetOwningPawn());
	if (!FarmCharacter)
	{
		return;
	}

	const UInventoryComponent* Inv = FarmCharacter->GetInventory();
	const int32 RoseCount = Inv ? Inv->GetItemCount(FarmCharacter->RoseItemName) : 0;

	DrawText(FString::Printf(TEXT("Para: %d"), FarmCharacter->Money), FLinearColor(0.6f, 1.f, 0.6f), 30.f, 30.f, nullptr, 1.5f);
	DrawText(FString::Printf(TEXT("Tohum: %d"), FarmCharacter->SeedCount), FLinearColor::White, 30.f, 65.f, nullptr, 1.5f);
	DrawText(FString::Printf(TEXT("Gul: %d"), RoseCount), FLinearColor(1.f, 0.65f, 0.75f), 30.f, 100.f, nullptr, 1.5f);
	DrawText(TEXT("Sol Tik: ekim / hasat / satis / tohum alma"), FLinearColor::White, 30.f, 135.f, nullptr, 1.f);
}

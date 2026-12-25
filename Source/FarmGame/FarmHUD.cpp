// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmHUD.h"
#include "FarmCharacter.h"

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

	DrawText(FString::Printf(TEXT("Tohum: %d"), FarmCharacter->SeedCount), FLinearColor::White, 30.f, 30.f, nullptr, 1.5f);
	DrawText(FString::Printf(TEXT("Hasat: %d"), FarmCharacter->HarvestedCount), FLinearColor(1.f, 0.75f, 0.35f), 30.f, 65.f, nullptr, 1.5f);
	DrawText(TEXT("Sol Tik: ekim / hasat"), FLinearColor::White, 30.f, 100.f, nullptr, 1.f);
}

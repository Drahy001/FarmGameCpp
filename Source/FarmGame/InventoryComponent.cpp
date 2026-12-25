// Copyright Epic Games, Inc. All Rights Reserved.

#include "InventoryComponent.h"
#include "Net/UnrealNetwork.h"

UInventoryComponent::UInventoryComponent()
{
	SetIsReplicatedByDefault(true);
}

void UInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UInventoryComponent, Items);
}

void UInventoryComponent::AddItem(FName ItemName, int32 Amount)
{
	if (Amount == 0)
	{
		return;
	}

	int32& Count = Items.FindOrAdd(ItemName);
	Count += Amount;

	if (Count <= 0)
	{
		Items.Remove(ItemName);
	}
}

bool UInventoryComponent::RemoveItem(FName ItemName, int32 Amount)
{
	if (Amount <= 0)
	{
		return true;
	}

	const int32* Found = Items.Find(ItemName);
	if (!Found || *Found < Amount)
	{
		return false;
	}

	int32& Count = Items.FindChecked(ItemName);
	Count -= Amount;

	if (Count <= 0)
	{
		Items.Remove(ItemName);
	}

	return true;
}

int32 UInventoryComponent::GetItemCount(FName ItemName) const
{
	const int32* Found = Items.Find(ItemName);
	return Found ? *Found : 0;
}

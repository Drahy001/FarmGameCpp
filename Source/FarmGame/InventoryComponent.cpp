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

	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Items[Index].ItemName == ItemName)
		{
			Items[Index].Count += Amount;
			if (Items[Index].Count <= 0)
			{
				Items.RemoveAt(Index);
			}
			return;
		}
	}

	if (Amount > 0)
	{
		Items.Add(FInventoryItem(ItemName, Amount));
	}
}

bool UInventoryComponent::RemoveItem(FName ItemName, int32 Amount)
{
	if (Amount <= 0)
	{
		return true;
	}

	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Items[Index].ItemName == ItemName)
		{
			if (Items[Index].Count < Amount)
			{
				return false;
			}

			Items[Index].Count -= Amount;
			if (Items[Index].Count <= 0)
			{
				Items.RemoveAt(Index);
			}
			return true;
		}
	}

	return false;
}

void UInventoryComponent::ClearItems()
{
	Items.Reset();
}

int32 UInventoryComponent::GetItemCount(FName ItemName) const
{
	for (const FInventoryItem& Item : Items)
	{
		if (Item.ItemName == ItemName)
		{
			return Item.Count;
		}
	}

	return 0;
}

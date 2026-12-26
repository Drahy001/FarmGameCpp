// Copyright Epic Games, Inc. All Rights Reserved.

#include "ResourceNode.h"
#include "FarmCharacter.h"
#include "FarmGame.h"
#include "FarmGameState.h"
#include "InventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AResourceNode::AResourceNode()
{
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = MeshComponent;

	MeshComponent->SetMobility(EComponentMobility::Movable);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);

	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
}

void AResourceNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AResourceNode, HitsRemaining);
	DOREPLIFETIME(AResourceNode, bDepleted);
	DOREPLIFETIME(AResourceNode, NodeIndex);
}

void AResourceNode::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		MaxHits = FMath::Max(1, MaxHits);
		HitsRemaining = MaxHits;
		bDepleted = false;
	}

	ApplyVisual();
}

void AResourceNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority() || !bDepleted)
	{
		return;
	}

	// Depleted nodes grow back at the start of the next day.
	const int32 CurrentDay = GetCurrentDay();
	if (CurrentDay > DepletedDay)
	{
		bDepleted = false;
		HitsRemaining = MaxHits;
		ApplyVisual();
		UE_LOG(LogFarmGame, Log, TEXT("%s respawned (day %d)"), *GetName(), CurrentDay);
	}
}

int32 AResourceNode::GetCurrentDay() const
{
	const UWorld* World = GetWorld();
	const AFarmGameState* GameState = World ? World->GetGameState<AFarmGameState>() : nullptr;
	return GameState ? GameState->Day : 0;
}

bool AResourceNode::Hit(AActor* Harvester)
{
	if (!HasAuthority() || bDepleted || HitsRemaining <= 0)
	{
		return false;
	}

	AFarmCharacter* Character = Cast<AFarmCharacter>(Harvester);
	if (!Character)
	{
		return false;
	}

	UInventoryComponent* Inventory = Character->GetInventory();
	if (!Inventory)
	{
		return false;
	}

	const int32 Yield = FMath::Max(1, YieldPerHit);
	Inventory->AddItem(ResourceType, Yield);
	HitsRemaining = FMath::Max(0, HitsRemaining - 1);

	if (HitsRemaining <= 0)
	{
		bDepleted = true;
		DepletedDay = GetCurrentDay();
		UE_LOG(LogFarmGame, Log, TEXT("%s depleted (day %d, %s +%d total, respawns next day)"),
			*GetName(), DepletedDay, *ResourceType.ToString(), MaxHits * Yield);
	}

	ApplyVisual();
	UE_LOG(LogFarmGame, Log, TEXT("%s hit by %s: %s +%d (%d hits left)"),
		*GetName(), *GetNameSafe(Character), *ResourceType.ToString(), Yield, HitsRemaining);

	if (Character->IsLocallyControlled())
	{
		Character->ClientNotify(FString::Printf(TEXT("%s +%d"), *Character->GetResourceDisplayName(ResourceType), Yield), FLinearColor(0.85f, 0.95f, 0.8f));
	}

	return true;
}

void AResourceNode::RestoreState(int32 InHitsRemaining, bool bInDepleted, int32 InDepletedDay)
{
	if (!HasAuthority())
	{
		return;
	}

	MaxHits = FMath::Max(1, MaxHits);
	HitsRemaining = FMath::Clamp(InHitsRemaining, 0, MaxHits);
	bDepleted = bInDepleted && HitsRemaining <= 0;
	DepletedDay = InDepletedDay;
	ApplyVisual();
}

void AResourceNode::ResetNode()
{
	if (!HasAuthority())
	{
		return;
	}

	MaxHits = FMath::Max(1, MaxHits);
	HitsRemaining = MaxHits;
	bDepleted = false;
	DepletedDay = 0;
	ApplyVisual();
}

void AResourceNode::OnRep_State()
{
	ApplyVisual();
}

void AResourceNode::ApplyVisual()
{
	if (!MeshComponent)
	{
		return;
	}

	const bool bVisible = !bDepleted && HitsRemaining > 0;
	MeshComponent->SetVisibility(bVisible);
	MeshComponent->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	MeshComponent->SetHiddenInGame(!bVisible);
}

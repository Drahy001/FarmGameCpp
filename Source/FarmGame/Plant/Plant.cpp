// Copyright Epic Games, Inc. All Rights Reserved.

#include "Plant.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

APlant::APlant()
{
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = MeshComponent;

	// Plants are only hit by the visibility trace (planting / harvest raycast).
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	MeshComponent->SetGenerateOverlapEvents(false);
	MeshComponent->SetCanEverAffectNavigation(false);

	bReplicates = true;
}

void APlant::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APlant, GrowthStage);
	DOREPLIFETIME(APlant, bHarvested);
}

void APlant::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		GrowthStage = 0;
		bHarvested = false;
		ApplyMesh();

		if (GrowthInterval > 0.f)
		{
			GetWorldTimerManager().SetTimer(GrowthTimerHandle, this, &APlant::Grow, GrowthInterval, true);
		}
	}
	else
	{
		ApplyMesh();
	}
}

bool APlant::IsRipe() const
{
	return StageMeshes.Num() > 0 && GrowthStage >= StageMeshes.Num() - 1 && !bHarvested;
}

bool APlant::CanBeHarvestedBy(const AActor* Harvester) const
{
	const AActor* Planter = GetOwner();
	return Planter == nullptr || Planter == Harvester;
}

bool APlant::Harvest()
{
	if (!HasAuthority() || !IsRipe())
	{
		return false;
	}

	bHarvested = true;
	ApplyMesh();

	if (RegrowDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(RegrowTimerHandle, this, &APlant::Regrow, RegrowDelay, false);
	}
	else
	{
		Regrow();
	}

	return true;
}

void APlant::Grow()
{
	if (StageMeshes.Num() == 0)
	{
		return;
	}

	const int32 LastStage = StageMeshes.Num() - 1;
	if (GrowthStage >= LastStage)
	{
		GetWorldTimerManager().ClearTimer(GrowthTimerHandle);
		return;
	}

	GrowthStage++;
	ApplyMesh();
}

void APlant::Regrow()
{
	bHarvested = false;
	ApplyMesh();
}

void APlant::OnRep_VisualState()
{
	ApplyMesh();
}

void APlant::ApplyMesh()
{
	UStaticMesh* NewMesh = nullptr;

	if (bHarvested && HarvestedMeshes.Num() > 0)
	{
		NewMesh = HarvestedMeshes[0];
	}
	else if (StageMeshes.IsValidIndex(GrowthStage))
	{
		NewMesh = StageMeshes[GrowthStage];
	}

	if (MeshComponent->GetStaticMesh() != NewMesh)
	{
		MeshComponent->SetStaticMesh(NewMesh);
	}
}

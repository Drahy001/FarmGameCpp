// Copyright Epic Games, Inc. All Rights Reserved.

#include "Plant.h"
#include "../FarmGame.h"
#include "../FarmGameState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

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

	PrimaryActorTick.bCanEverTick = true;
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
		StageDays = 0;
		HarvestedDays = 0;
		LastSeenDay = GetCurrentDay();
	}

	ApplyMesh();
}

void APlant::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority())
	{
		return;
	}

	// Growth is day-based: when the shared day counter moves on, advance once per new day.
	const int32 CurrentDay = GetCurrentDay();
	while (CurrentDay > LastSeenDay)
	{
		++LastSeenDay;
		OnNewDay();
	}
}

int32 APlant::GetCurrentDay() const
{
	const UWorld* World = GetWorld();
	const AFarmGameState* GameState = World ? World->GetGameState<AFarmGameState>() : nullptr;
	return GameState ? GameState->Day : 0;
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
	HarvestedDays = 0;
	ApplyMesh();

	return true;
}

void APlant::OnNewDay()
{
	// A harvested plant first regrows its fruit; otherwise it advances one growth stage.
	if (bHarvested)
	{
		++HarvestedDays;
		if (HarvestedDays >= FMath::Max(1, RegrowDays))
		{
			HarvestedDays = 0;
			bHarvested = false;
			ApplyMesh();
			UE_LOG(LogFarmGame, Log, TEXT("%s regrew (day %d)"), *GetName(), LastSeenDay);
		}
		return;
	}

	const int32 LastStage = StageMeshes.Num() - 1;
	if (StageMeshes.Num() == 0 || GrowthStage >= LastStage)
	{
		return;
	}

	++StageDays;
	if (StageDays >= FMath::Max(1, DaysPerStage))
	{
		StageDays = 0;
		++GrowthStage;
		ApplyMesh();
		UE_LOG(LogFarmGame, Log, TEXT("%s grew to stage %d (day %d)"), *GetName(), GrowthStage, LastSeenDay);
	}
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

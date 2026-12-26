// Copyright Epic Games, Inc. All Rights Reserved.

#include "PlacedProp.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "InventoryComponent.h"
#include "Net/UnrealNetwork.h"

namespace
{
	struct FBuildPropDef
	{
		const TCHAR* ItemId;
		const TCHAR* MeshPath;
		float Scale;
		bool bLamp;
	};

	const FBuildPropDef BuildProps[] =
	{
		{ TEXT("Table"), TEXT("/Game/ToyWorkshop/Meshes/SM_MetalTable.SM_MetalTable"), 0.80f, false },
		{ TEXT("Chair"), TEXT("/Game/ToyWorkshop/Meshes/SM_Chair.SM_Chair"), 1.00f, false },
		{ TEXT("Fence"), TEXT("/Game/UltimateFarming/Meshes/SM_Fence.SM_Fence"), 1.00f, false },
		{ TEXT("Crate"), TEXT("/Game/UltimateFarming/Meshes/SM_WoodenCrate.SM_WoodenCrate"), 1.20f, false },
		{ TEXT("Lamp"), TEXT("/Game/ToyWorkshop/Meshes/SM_Light_01.SM_Light_01"), 1.40f, true },
	};

	const FBuildPropDef* FindPropDef(FName InPropId)
	{
		for (const FBuildPropDef& Def : BuildProps)
		{
			if (InPropId == FName(Def.ItemId))
			{
				return &Def;
			}
		}
		return nullptr;
	}

	/** Point light intensity for the placed lamp (lumens) */
	const float LampLightLumens = 1800.f;
}

APlacedProp::APlacedProp()
{
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = MeshComponent;
	MeshComponent->SetMobility(EComponentMobility::Movable);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);

	LampLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LampLight"));
	LampLight->SetupAttachment(MeshComponent);
	LampLight->SetRelativeLocation(FVector(0.f, 0.f, 55.f));
	LampLight->SetMobility(EComponentMobility::Movable);
	LampLight->SetLightColor(FLinearColor(1.f, 0.78f, 0.45f));
	LampLight->SetAttenuationRadius(900.f);
	LampLight->SetCastShadows(false);
	LampLight->SetIntensity(0.f);
	LampLight->SetVisibility(false);

	Storage = CreateDefaultSubobject<UInventoryComponent>(TEXT("Storage"));

	bReplicates = true;
}

void APlacedProp::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APlacedProp, PropId);
	DOREPLIFETIME(APlacedProp, bLampOn);
}

void APlacedProp::SetLampOn(bool bInOn)
{
	if (!HasAuthority())
	{
		return;
	}

	bLampOn = bInOn;
	ApplyProp();
}

void APlacedProp::OnRep_LampOn()
{
	ApplyProp();
}

void APlacedProp::BeginPlay()
{
	Super::BeginPlay();
	ApplyProp();
}

void APlacedProp::InitProp(FName InPropId)
{
	if (!HasAuthority())
	{
		return;
	}

	PropId = InPropId;
	ApplyProp();
}

UStaticMesh* APlacedProp::GetPropMesh(FName InPropId)
{
	const FBuildPropDef* Def = FindPropDef(InPropId);
	if (!Def)
	{
		return nullptr;
	}
	return LoadObject<UStaticMesh>(nullptr, Def->MeshPath);
}

float APlacedProp::GetPropScale(FName InPropId)
{
	const FBuildPropDef* Def = FindPropDef(InPropId);
	return Def ? Def->Scale : 1.f;
}

bool APlacedProp::IsLampProp(FName InPropId)
{
	const FBuildPropDef* Def = FindPropDef(InPropId);
	return Def && Def->bLamp;
}

void APlacedProp::OnRep_PropId()
{
	ApplyProp();
}

void APlacedProp::ApplyProp()
{
	if (!MeshComponent)
	{
		return;
	}

	const FBuildPropDef* Def = FindPropDef(PropId);
	if (!Def)
	{
		return;
	}

	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Def->MeshPath))
	{
		if (MeshComponent->GetStaticMesh() != Mesh)
		{
			MeshComponent->SetStaticMesh(Mesh);
		}
	}
	MeshComponent->SetRelativeScale3D(FVector(Def->Scale));

	if (LampLight)
	{
		const bool bLit = Def->bLamp && bLampOn;
		LampLight->SetVisibility(bLit);
		LampLight->SetIntensity(bLit ? LampLightLumens : 0.f);
	}
}

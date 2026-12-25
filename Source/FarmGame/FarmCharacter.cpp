// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmCharacter.h"
#include "FarmGame.h"
#include "FarmPlot.h"
#include "InventoryComponent.h"
#include "Plant/Plant.h"
#include "Plant/Rose.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"

AFarmCharacter::AFarmCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(34.f, 96.f);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	FirstPersonCamera->bUsePawnControlRotation = true;

	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));

	bUseControllerRotationYaw = true;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = 400.f;
	Movement->JumpZVelocity = 420.f;
	Movement->AirControl = 0.35f;

	bReplicates = true;
	Money = 0;
}

void AFarmCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Give starting seeds on the server. They are inventory items, replicated like any other item.
	if (HasAuthority() && Inventory && StartingSeedCount > 0)
	{
		Inventory->AddItem(SeedItemName, StartingSeedCount);
	}
}

void AFarmCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFarmCharacter, Money);
}

void AFarmCharacter::SetFarmPlot(AFarmPlot* Plot, int32 InPlayerSlot)
{
	MyPlot = Plot;
	PlayerSlot = InPlayerSlot;
}

void AFarmCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AFarmCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AFarmCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AFarmCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AFarmCharacter::LookUp);

	PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AFarmCharacter::Jump);
	PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Released, this, &AFarmCharacter::StopJumping);
	PlayerInputComponent->BindKey(FInputChord(EKeys::LeftMouseButton), IE_Pressed, this, &AFarmCharacter::OnInteractPressed);
}

void AFarmCharacter::MoveForward(float Value)
{
	if (!Controller || Value == 0.f)
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Value);
}

void AFarmCharacter::MoveRight(float Value)
{
	if (!Controller || Value == 0.f)
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Value);
}

void AFarmCharacter::Turn(float Value)
{
	AddControllerYawInput(Value);
}

void AFarmCharacter::LookUp(float Value)
{
	AddControllerPitchInput(Value);
}

void AFarmCharacter::TraceFromCamera(FHitResult& OutHit, FVector& OutStart, FVector& OutEnd) const
{
	OutStart = FirstPersonCamera->GetComponentLocation();
	OutEnd = OutStart + FirstPersonCamera->GetForwardVector() * PlantReach;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FarmPlantTrace), /*bTraceComplex*/ true, this);
	GetWorld()->LineTraceSingleByChannel(OutHit, OutStart, OutEnd, ECC_Visibility, Params);

	DrawDebugLine(GetWorld(), OutStart, OutEnd, OutHit.bBlockingHit ? FColor::Green : FColor::Red, false, 0.5f, 0, 1.f);
}

void AFarmCharacter::OnInteractPressed()
{
	FHitResult Hit;
	FVector Start, End;
	TraceFromCamera(Hit, Start, End);

	if (!Hit.bBlockingHit || !Hit.GetActor())
	{
		return;
	}

	AActor* HitActor = Hit.GetActor();

	// Planting: only on a farm plot. The cell is relative to that plot's origin.
	if (AFarmPlot* Plot = Cast<AFarmPlot>(HitActor))
	{
		const FIntPoint Cell = Plot->WorldToCell(Hit.ImpactPoint);
		ServerPlant(Plot, Cell);
		return;
	}

	// Selling: actor tagged "Sell"
	if (HitActor->ActorHasTag(SellTag))
	{
		ServerSell();
		return;
	}

	// Seed shop: actor tagged "Shop"
	if (HitActor->ActorHasTag(ShopTag))
	{
		ServerBuySeed();
		return;
	}

	// Harvesting: target must be a plant
	if (APlant* Plant = Cast<APlant>(HitActor))
	{
		ServerHarvest(Plant);
	}
}

void AFarmCharacter::ServerPlant_Implementation(AFarmPlot* Plot, FIntPoint Cell)
{
	// Each player may only plant on their own plot.
	if (!Plot || Plot != MyPlot)
	{
		ClientNotify(TEXT("Bu baska oyuncunun tarlasi!"), FLinearColor::Red);
		return;
	}

	if (Plot->IsCellOccupied(Cell))
	{
		ClientNotify(TEXT("Kare dolu!"), FLinearColor::Red);
		return;
	}

	// Seeds are inventory items: consume one from the inventory.
	if (!Inventory || !Inventory->RemoveItem(SeedItemName, 1))
	{
		ClientNotify(TEXT("Tohum kalmadi! (Shop'tan al)"), FLinearColor::Red);
		return;
	}

	Plot->OccupyCell(Cell);
	const FVector SnapLocation = Plot->CellToWorld(Cell, Plot->GetActorLocation().Z);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ARose* NewPlant = GetWorld()->SpawnActor<ARose>(ARose::StaticClass(), SnapLocation, FRotator::ZeroRotator, Params))
	{
		// The planter owns the plant: only this player can harvest it.
		NewPlant->SetOwner(this);
		UE_LOG(LogFarmGame, Log, TEXT("Planted rose at %s (plot %d cell %d,%d) owner %s"),
			*SnapLocation.ToString(), Plot->PlotIndex, Cell.X, Cell.Y, *GetName());
	}
}

void AFarmCharacter::ServerHarvest_Implementation(APlant* Plant)
{
	if (!Plant)
	{
		return;
	}

	// Only the player who planted it can harvest it.
	if (!Plant->CanBeHarvestedBy(this))
	{
		ClientNotify(TEXT("Bu bitki baska oyuncuya ait!"), FLinearColor::Red);
		return;
	}

	if (Plant->Harvest())
	{
		if (Inventory)
		{
			Inventory->AddItem(RoseItemName, 1);
		}
		ClientNotify(TEXT("Gul hasat edildi!"), FLinearColor::Green);
	}
	else
	{
		ClientNotify(TEXT("Gul henuz olgun degil."), FLinearColor::Yellow);
	}
}

void AFarmCharacter::ServerSell_Implementation()
{
	const int32 Count = Inventory ? Inventory->GetItemCount(RoseItemName) : 0;
	if (Count <= 0)
	{
		ClientNotify(TEXT("Satacak gul yok."), FLinearColor::Yellow);
		return;
	}

	if (Inventory->RemoveItem(RoseItemName, Count))
	{
		const int32 Earned = Count * RoseSellPrice;
		Money += Earned;
		ClientNotify(FString::Printf(TEXT("%d gul satildi: +%d para"), Count, Earned), FLinearColor::Green);
	}
}

void AFarmCharacter::ServerBuySeed_Implementation()
{
	if (Money < SeedPrice)
	{
		ClientNotify(TEXT("Yetersiz para!"), FLinearColor::Red);
		return;
	}

	Money -= SeedPrice;
	if (Inventory)
	{
		Inventory->AddItem(SeedItemName, 1);
	}
	ClientNotify(FString::Printf(TEXT("1 tohum alindi (-%d para)"), SeedPrice), FLinearColor::Green);
}

void AFarmCharacter::ClientNotify_Implementation(const FString& Message, FLinearColor Color)
{
	// Shown as a fading toast by the Slate HUD (SFarmHudWidget).
	LastMessage = Message;
	LastMessageColor = Color;
	LastMessageTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

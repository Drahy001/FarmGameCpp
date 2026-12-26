// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmCharacter.h"
#include "FarmGame.h"
#include "FarmGameMode.h"
#include "FarmGameState.h"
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
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

AFarmCharacter::AFarmCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(34.f, 96.f);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	FirstPersonCamera->bUsePawnControlRotation = true;

	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));

	// Slot 0 (key 1): rose seeds -> rose plants
	Hotbar.Add(FHotbarSlot(SeedItemName, ARose::StaticClass()));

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
	DOREPLIFETIME(AFarmCharacter, PlayerSlot);
	DOREPLIFETIME(AFarmCharacter, SelectedHotbarSlot);
}

void AFarmCharacter::SetFarmPlot(AFarmPlot* Plot, int32 InPlayerSlot)
{
	MyPlot = Plot;
	PlayerSlot = InPlayerSlot;
}

FName AFarmCharacter::GetSelectedSeed() const
{
	return Hotbar.IsValidIndex(SelectedHotbarSlot) ? Hotbar[SelectedHotbarSlot].SeedItemName : NAME_None;
}

void AFarmCharacter::ResetForNewGame()
{
	if (!HasAuthority())
	{
		return;
	}

	Money = 0;
	SelectedHotbarSlot = 0;
	if (Inventory)
	{
		Inventory->ClearItems();
		if (StartingSeedCount > 0)
		{
			Inventory->AddItem(SeedItemName, StartingSeedCount);
		}
	}
}

void AFarmCharacter::FarmSleep()
{
	ServerSleep();
}

void AFarmCharacter::FarmSave()
{
	if (AFarmGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AFarmGameMode>() : nullptr)
	{
		GameMode->SaveGame();
	}
}

void AFarmCharacter::FarmSetTime(float Hour)
{
	if (AFarmGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AFarmGameState>() : nullptr)
	{
		GameState->SetTimeOfDay(Hour);
	}
}

void AFarmCharacter::FarmSetDayLength(float Seconds)
{
	if (AFarmGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AFarmGameState>() : nullptr)
	{
		GameState->SetDayLength(Seconds);
	}
}

TSubclassOf<APlant> AFarmCharacter::GetSelectedPlantClass() const
{
	return Hotbar.IsValidIndex(SelectedHotbarSlot) ? Hotbar[SelectedHotbarSlot].PlantClass : nullptr;
}

void AFarmCharacter::OnHotbar1() { SelectHotbarSlot(0); }
void AFarmCharacter::OnHotbar2() { SelectHotbarSlot(1); }
void AFarmCharacter::OnHotbar3() { SelectHotbarSlot(2); }
void AFarmCharacter::OnHotbar4() { SelectHotbarSlot(3); }
void AFarmCharacter::OnHotbar5() { SelectHotbarSlot(4); }

void AFarmCharacter::SelectHotbarSlot(int32 SlotIndex)
{
	// Empty slots cannot be selected; the server validates too.
	if (SlotIndex < 0 || SlotIndex >= GetHotbarNum())
	{
		return;
	}

	ServerSelectHotbarSlot(SlotIndex);
}

void AFarmCharacter::ServerSelectHotbarSlot_Implementation(int32 SlotIndex)
{
	if (SlotIndex < 0 || SlotIndex >= GetHotbarNum())
	{
		return;
	}

	SelectedHotbarSlot = SlotIndex;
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

	// Hotbar: 1-5 selects the seed type
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &AFarmCharacter::OnHotbar1);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AFarmCharacter::OnHotbar2);
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AFarmCharacter::OnHotbar3);
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AFarmCharacter::OnHotbar4);
	PlayerInputComponent->BindKey(EKeys::Five, IE_Pressed, this, &AFarmCharacter::OnHotbar5);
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

	// Bed: actor tagged "Bed" -> sleep until next morning
	if (HitActor->ActorHasTag(SleepTag))
	{
		ServerSleep();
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

	const FName SeedItem = GetSelectedSeed();
	const TSubclassOf<APlant> PlantClass = GetSelectedPlantClass();
	if (SeedItem.IsNone() || !PlantClass)
	{
		ClientNotify(TEXT("Tohum secili degil!"), FLinearColor::Red);
		return;
	}

	// Seeds are inventory items: consume one of the selected seed from the inventory.
	if (!Inventory || !Inventory->RemoveItem(SeedItem, 1))
	{
		ClientNotify(TEXT("Tohum kalmadi! (Shop'tan al)"), FLinearColor::Red);
		return;
	}

	Plot->OccupyCell(Cell);
	const FVector SnapLocation = Plot->CellToWorld(Cell, Plot->GetActorLocation().Z);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (APlant* NewPlant = GetWorld()->SpawnActor<APlant>(PlantClass, SnapLocation, FRotator::ZeroRotator, Params))
	{
		// The planter owns the plant: only this player can harvest it. The slot + cell are saved with the plant.
		NewPlant->SetPlanter(this, PlayerSlot);
		NewPlant->SetPlotCell(Plot->PlotIndex, Cell);
		UE_LOG(LogFarmGame, Log, TEXT("Planted %s at %s (plot %d cell %d,%d) owner %s"),
			*GetNameSafe(NewPlant), *SnapLocation.ToString(), Plot->PlotIndex, Cell.X, Cell.Y, *GetName());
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
		UE_LOG(LogFarmGame, Log, TEXT("%s harvested %s"), *GetName(), *GetNameSafe(Plant));
	}
	else
	{
		ClientNotify(TEXT("Gul henuz olgun degil (yeni gunu bekle)."), FLinearColor::Yellow);
	}
}

void AFarmCharacter::ServerSleep_Implementation()
{
	AFarmGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AFarmGameState>() : nullptr;
	if (!GameState)
	{
		return;
	}

	// Advances the shared day: every plant on the map grows one day and the sun jumps to morning.
	const int32 NewDay = GameState->SleepUntilMorning();

	// Tell every player (the sleeper and the co-op partner) that a new day started.
	const FString Message = FString::Printf(TEXT("Uyudunuz: Gun %d basladi!"), NewDay);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		AFarmCharacter* Other = PC ? Cast<AFarmCharacter>(PC->GetPawn()) : nullptr;
		if (Other)
		{
			Other->ClientNotify(Message, FLinearColor(0.7f, 0.85f, 1.f));
		}
	}

	UE_LOG(LogFarmGame, Log, TEXT("%s slept -> day %d"), *GetName(), NewDay);

	// A new day is a natural checkpoint: save right away (SyncToCurrentDay inside SaveGame grows the plants first).
	if (AFarmGameMode* GameMode = GetWorld()->GetAuthGameMode<AFarmGameMode>())
	{
		GameMode->SaveGame();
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

	const FName SeedItem = GetSelectedSeed();
	if (SeedItem.IsNone())
	{
		ClientNotify(TEXT("Tohum secili degil!"), FLinearColor::Red);
		return;
	}

	Money -= SeedPrice;
	if (Inventory)
	{
		Inventory->AddItem(SeedItem, 1);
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

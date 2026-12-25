// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FarmCharacter.generated.h"

class UCameraComponent;
class APlant;

/**
 *  First person farm character.
 *  Left mouse button: raycast from camera -> if it hits an actor tagged "Soil",
 *  snap the hit point to the 50x100 grid and request planting on the server.
 *  If it hits a plant, request harvest on the server.
 */
UCLASS()
class FARMGAME_API AFarmCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFarmCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Seeds left in this player's pocket (replicated to owner) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm")
	int32 SeedCount;

	/** How many plants this player has harvested (replicated to owner) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm")
	int32 HarvestedCount;

	/** Grid cell width on X axis (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Grid")
	float GridSizeX = 50.f;

	/** Grid cell width on Y axis (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Grid")
	float GridSizeY = 100.f;

	/** Max distance of the planting raycast (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Grid")
	float PlantReach = 300.f;

	/** Tag that marks a plantable surface */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Grid")
	FName SoilTag = FName("Soil");

	/** Called on the server when a plant is successfully harvested */
	UFUNCTION(BlueprintCallable, Category = "Farm")
	void AddHarvest(int32 Amount = 1);

protected:
	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	/** Grid cells that already have a plant. Server-side only. */
	TSet<FIntPoint> OccupiedCells;

	// Input handlers
	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Value);
	void LookUp(float Value);
	void OnInteractPressed();

	/** Ask the server to plant at a snapped grid cell */
	UFUNCTION(Server, Reliable)
	void ServerPlant(FVector SnapLocation, FIntPoint Cell);

	/** Ask the server to harvest a plant */
	UFUNCTION(Server, Reliable)
	void ServerHarvest(APlant* Plant);

	/** Small feedback message shown on the owning player's screen */
	UFUNCTION(Client, Reliable)
	void ClientNotify(const FString& Message, FLinearColor Color);

	/** Line trace from the camera forward, ignoring self */
	void TraceFromCamera(FHitResult& OutHit, FVector& OutStart, FVector& OutEnd) const;
};

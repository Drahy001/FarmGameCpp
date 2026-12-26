// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Plant.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A plant that grows through stage meshes and can be harvested once ripe.
 *  Growth is tied to the in-game day counter (AFarmGameState::Day): the server watches the
 *  day and advances the plant when a new day starts (midnight or sleeping in a bed).
 *  All growth and harvest state is server authoritative and replicated;
 *  the mesh is refreshed locally on every client through OnRep_VisualState.
 */
UCLASS()
class FARMGAME_API APlant : public AActor
{
	GENERATED_BODY()

public:
	APlant();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Meshes for each growth stage, from seedling (0) to ripe (last) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Plant|Meshes")
	TArray<TObjectPtr<UStaticMesh>> StageMeshes;

	/** Meshes shown while the plant is harvested / regrowing */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Plant|Meshes")
	TArray<TObjectPtr<UStaticMesh>> HarvestedMeshes;

	/** In-game days needed to advance one growth stage (1 = one stage per new day) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant|Growth")
	int32 DaysPerStage = 1;

	/** In-game days until a harvested plant is ripe again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plant|Growth")
	int32 RegrowDays = 1;

	/** True when the plant reached its last stage and is not harvested */
	UFUNCTION(BlueprintPure, Category = "Plant")
	bool IsRipe() const;

	/** Only the actor that planted this plant (its Owner) may harvest it. Wild plants (no owner) are free for all. */
	UFUNCTION(BlueprintPure, Category = "Plant")
	bool CanBeHarvestedBy(const AActor* Harvester) const;

	/** Server only: harvest the plant if ripe. Returns true on success. */
	bool Harvest();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plant")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(ReplicatedUsing = OnRep_VisualState)
	int32 GrowthStage = 0;

	UPROPERTY(ReplicatedUsing = OnRep_VisualState)
	bool bHarvested = false;

	UFUNCTION()
	void OnRep_VisualState();

	/** Server only: called once for every new in-game day */
	void OnNewDay();

	/** Current in-game day from the GameState (0 if there is none) */
	int32 GetCurrentDay() const;

	void ApplyMesh();

	/** Last in-game day this plant has processed (server only) */
	int32 LastSeenDay = 0;

	/** Days accumulated toward the next growth stage (server only) */
	int32 StageDays = 0;

	/** Days passed since the last harvest (server only) */
	int32 HarvestedDays = 0;
};

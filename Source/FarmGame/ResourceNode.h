// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ResourceNode.generated.h"

class UStaticMeshComponent;

/**
 *  A gatherable resource world node (wooden tree or stone rock).
 *  Left click on it: the server gives YieldPerHit of ResourceType to the player's inventory and
 *  reduces HitsRemaining. At zero hits the node is depleted (hidden) and respawns at the start
 *  of the next in-game day. HitsRemaining / bDepleted are replicated so every client sees the
 *  same node state; the server owns all changes.
 */
UCLASS()
class FARMGAME_API AResourceNode : public AActor
{
	GENERATED_BODY()

public:
	AResourceNode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Inventory item given per hit: "Wood" or "Stone" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Resource")
	FName ResourceType = FName("Wood");

	/** Hits needed to deplete the node */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Resource")
	int32 MaxHits = 3;

	/** Items given to the harvester per hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Resource")
	int32 YieldPerHit = 1;

	/** Stable index used by the save file (set by the map script) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm|Resource")
	int32 NodeIndex = 0;

	/** Remaining hits before the node is depleted (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_State, BlueprintReadOnly, Category = "Farm|Resource")
	int32 HitsRemaining = 3;

	/** True while depleted; the node respawns on the next in-game day (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_State, BlueprintReadOnly, Category = "Farm|Resource")
	bool bDepleted = false;

	/** Server only: one click on the node. Gives resources to Harvester. Returns true if it yielded something. */
	bool Hit(AActor* Harvester);

	/** Server only: restore a saved node state (load game) */
	void RestoreState(int32 InHitsRemaining, bool bInDepleted, int32 InDepletedDay);

	/** Server only: full hits / visible again (new game) */
	void ResetNode();

	int32 GetHitsRemaining() const { return HitsRemaining; }
	bool IsDepleted() const { return bDepleted; }
	int32 GetDepletedDay() const { return DepletedDay; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm|Resource")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** In-game day the node was depleted; it respawns when the day counter moves past it (server only) */
	int32 DepletedDay = 0;

	UFUNCTION()
	void OnRep_State();

	/** Shows the mesh / collision while the node has hits left, hides it while depleted */
	void ApplyVisual();

	/** Current in-game day from the GameState (0 if there is none) */
	int32 GetCurrentDay() const;
};

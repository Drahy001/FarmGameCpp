// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlacedProp.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UPointLightComponent;
class UInventoryComponent;

/**
 *  A player-built object placed in the world from a build hotbar slot (table, chair, fence,
 *  crate or lamp). Spawned by the server from AFarmCharacter::ServerPlaceBuildItem, replicated
 *  to every client (PropId decides mesh / scale / lamp light through OnRep_PropId) and saved
 *  by AFarmGameMode.
 */
UCLASS()
class FARMGAME_API APlacedProp : public AActor
{
	GENERATED_BODY()

public:
	APlacedProp();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Build item id: "Table", "Chair", "Fence", "Crate" or "Lamp" */
	UPROPERTY(ReplicatedUsing = OnRep_PropId, BlueprintReadOnly, Category = "Farm|Build")
	FName PropId;

	/** Server only: set the prop id and refresh mesh / light */
	void InitProp(FName InPropId);

	/** Static mesh used by a build item id (loaded on demand, nullptr if the pack asset is missing) */
	static UStaticMesh* GetPropMesh(FName InPropId);

	/** Uniform scale used for a build item id */
	static float GetPropScale(FName InPropId);

	/** True for the placeable lamp (adds a warm point light) */
	static bool IsLampProp(FName InPropId);

	/** Lamp switch (replicated). Server: SetLampOn, clients follow OnRep_LampOn. */
	void SetLampOn(bool bInOn);
	bool IsLampOn() const { return bLampOn; }

	/** Crate storage (only used by the "Crate" prop) */
	UInventoryComponent* GetStorage() const { return Storage; }

protected:
	/** Lamp state: switched on and off by clicking the lamp */
	UPROPERTY(ReplicatedUsing = OnRep_LampOn)
	bool bLampOn = true;

	/** Items stored in a crate. Replicated so every player sees what is inside. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm|Build")
	TObjectPtr<UInventoryComponent> Storage;

	UFUNCTION()
	void OnRep_LampOn();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm|Build")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Warm point light, only enabled on the "Lamp" prop */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm|Build")
	TObjectPtr<UPointLightComponent> LampLight;

	UFUNCTION()
	void OnRep_PropId();

	/** Sets mesh, scale and lamp light from PropId (runs on server and clients) */
	void ApplyProp();
};

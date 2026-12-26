// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "FarmGameState.generated.h"

class ADirectionalLight;

/**
 *  The daily co-op order shown on the order board ("3 Buket + 5 Domates -> 250 para").
 *  Both players' inventories count towards it. Replicated with AFarmGameState.
 */
USTRUCT(BlueprintType)
struct FFarmOrder
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Farm|Orders")
	FName ItemA;

	UPROPERTY(BlueprintReadOnly, Category = "Farm|Orders")
	int32 CountA = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Farm|Orders")
	FName ItemB;

	UPROPERTY(BlueprintReadOnly, Category = "Farm|Orders")
	int32 CountB = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Farm|Orders")
	int32 Reward = 0;

	/** True once a player delivered it today */
	UPROPERTY(BlueprintReadOnly, Category = "Farm|Orders")
	bool bDone = false;

	/** In-game day this order belongs to */
	UPROPERTY(BlueprintReadOnly, Category = "Farm|Orders")
	int32 OrderDay = 0;
};

/**
 *  Replicated day / time-of-day state for the whole farm (one per world, server authoritative).
 *  - The server advances TimeOfDay continuously; a full 24h cycle takes DayLengthSeconds.
 *  - Day starts at 1 and increments at midnight or when a player sleeps in a bed.
 *  - Server and clients drive the directional light tagged "Sun" from TimeOfDay
 *    (sunrise 06:00, noon 12:00, sunset 18:00, night in between).
 *  - Plants read GetDay() and grow one stage per new day (see APlant).
 */
UCLASS()
class FARMGAME_API AFarmGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AFarmGameState();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Real seconds for a full in-game day (240 s = one game hour every 10 s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Farm|Day")
	float DayLengthSeconds = 240.f;

	/** Time of day when the game starts, in hours (8 = 08:00) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Farm|Day")
	float StartTimeOfDay = 8.f;

	/** Hour the clock jumps to when a player sleeps in a bed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Farm|Day")
	float WakeUpHour = 6.f;

	/** Sun light intensity at noon */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Farm|Day")
	float DayLightIntensity = 10.f;

	/** Intensity of the moon light (actor tagged "Moon") at midnight */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Farm|Day")
	float NightLightIntensity = 0.6f;

	/** Current day, starting at 1 (replicated) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Day")
	int32 Day = 1;

	/** Current time of day in hours, [0, 24) (replicated) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Day")
	float TimeOfDay = 8.f;

	/** Today's co-op order (replicated). ItemA is None until the first day has started. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Farm|Orders")
	FFarmOrder CurrentOrder;

	/** Server only: mark the current order as delivered */
	void CompleteOrder();

	/** Server only: advance the clock by DeltaSeconds (midnight starts the next day) */
	void AdvanceTime(float DeltaSeconds);

	/** Server only: create the order for the current day when it does not exist yet */
	void EnsureOrderForToday();

	/** Server only: rebuild the order of a saved day and restore whether it was delivered */
	void RestoreOrder(int32 InDay, bool bInDone);

	/** Server only: sleep until WakeUpHour of the next day. Returns the new day. */
	int32 SleepUntilMorning();

	/** Server only: jump the clock to NewHour (0-24), e.g. 19 = 19:00 (used by the dev console commands) */
	void SetTimeOfDay(float NewHour);

	/** Server only: change how many real seconds a full day takes (used by the dev console commands) */
	void SetDayLength(float NewSeconds);

	/** Server only: freeze/unfreeze the clock (paused while the host chooses Continue / New game) */
	void SetClockPaused(bool bPaused) { bClockPaused = bPaused; }

	/** Server only: jump to a saved day and time (used when loading a save) */
	void RestoreTime(int32 InDay, float InHour);

	/** Server only: back to the initial day/time (used by "Yeni oyun") */
	void ResetToNewGame();

	/** Sun height in [-1, 1]: 0 at 06:00 and 18:00, 1 at noon, -1 at midnight */
	UFUNCTION(BlueprintPure, Category = "Farm|Day")
	float GetSunElevation() const;

	/** True while the sun is above the horizon (roughly 06:00 - 18:00) */
	UFUNCTION(BlueprintPure, Category = "Farm|Day")
	bool IsDaytime() const { return GetSunElevation() > 0.f; }

private:
	/** Server only: fill CurrentOrder with the order of ForDay (not delivered) */
	void GenerateOrder(int32 ForDay);

	/** Rotate / tint the directional lights tagged "Sun" and "Moon" to match TimeOfDay */
	void ApplySun();

	UPROPERTY()
	TObjectPtr<ADirectionalLight> SunLight;

	/** Night light; if the map has none, the sun actor doubles as the moon */
	UPROPERTY()
	TObjectPtr<ADirectionalLight> MoonLight;

	/** True once we looked for a "Moon" actor (so we do not scan the level every tick) */
	bool bMoonSearched = false;

	/** Server only: clock does not advance while true (save prompt is open) */
	bool bClockPaused = false;

	/** Day/time the world started with (after launch option overrides), restored by ResetToNewGame */
	int32 InitialDay = 1;
	float InitialTimeOfDay = 8.f;
};

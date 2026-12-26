// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmGameState.h"
#include "FarmGame.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"

AFarmGameState::AFarmGameState()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AFarmGameState::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		Day = 1;
		TimeOfDay = StartTimeOfDay;

		// Optional launch overrides (handy for previewing a time of day):
		//   -FarmStartHour=21  -FarmDayLength=60  -FarmStartDay=3
		float CmdHour = 0.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("FarmStartHour="), CmdHour))
		{
			TimeOfDay = FMath::Clamp(CmdHour, 0.f, 23.99f);
		}

		float CmdDayLength = 0.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("FarmDayLength="), CmdDayLength))
		{
			DayLengthSeconds = FMath::Max(1.f, CmdDayLength);
		}

		int32 CmdDay = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("FarmStartDay="), CmdDay))
		{
			Day = FMath::Max(1, CmdDay);
		}

		InitialDay = Day;
		InitialTimeOfDay = TimeOfDay;

		UE_LOG(LogFarmGame, Log, TEXT("Day %d starts at %.2f (day length %.0f s)"), Day, TimeOfDay, DayLengthSeconds);
	}

	ApplySun();
}

void AFarmGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFarmGameState, Day);
	DOREPLIFETIME(AFarmGameState, TimeOfDay);
	DOREPLIFETIME(AFarmGameState, CurrentOrder);
}

void AFarmGameState::EnsureOrderForToday()
{
	if (!HasAuthority() || CurrentOrder.OrderDay == Day)
	{
		return;
	}

	GenerateOrder(Day);
}

void AFarmGameState::RestoreOrder(int32 InDay, bool bInDone)
{
	if (!HasAuthority() || InDay <= 0)
	{
		return;
	}

	GenerateOrder(InDay);
	CurrentOrder.bDone = bInDone;
}

void AFarmGameState::GenerateOrder(int32 ForDay)
{
	// Fixed order list, picked by day so every player sees the same order on the same day.
	struct FOrderDef
	{
		const TCHAR* ItemA;
		int32 CountA;
		const TCHAR* ItemB;
		int32 CountB;
		int32 Reward;
	};
	static const FOrderDef Orders[] =
	{
		{ TEXT("Bouquet"), 3, TEXT("Tomato"), 5, 250 },
		{ TEXT("Wheat"), 8, TEXT("Corn"), 4, 180 },
		{ TEXT("Strawberry"), 4, TEXT("Sunflower"), 2, 200 },
		{ TEXT("Pumpkin"), 2, TEXT("Rose"), 5, 220 },
		{ TEXT("Tomato"), 6, TEXT("Strawberry"), 3, 260 },
	};

	const FOrderDef& Def = Orders[(FMath::Max(1, ForDay) - 1) % UE_ARRAY_COUNT(Orders)];
	CurrentOrder.ItemA = FName(Def.ItemA);
	CurrentOrder.CountA = Def.CountA;
	CurrentOrder.ItemB = FName(Def.ItemB);
	CurrentOrder.CountB = Def.CountB;
	CurrentOrder.Reward = Def.Reward;
	CurrentOrder.bDone = false;
	CurrentOrder.OrderDay = ForDay;
	UE_LOG(LogFarmGame, Log, TEXT("Order for day %d: %d %s + %d %s -> %d"), ForDay, Def.CountA, Def.ItemA, Def.CountB, Def.ItemB, Def.Reward);
}

void AFarmGameState::CompleteOrder()
{
	if (HasAuthority())
	{
		CurrentOrder.bDone = true;
	}
}

void AFarmGameState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		AdvanceTime(DeltaSeconds);
		EnsureOrderForToday();
	}

	// Server and clients both drive the sun from the (replicated) TimeOfDay.
	ApplySun();
}

void AFarmGameState::AdvanceTime(float DeltaSeconds)
{
	if (bClockPaused || DayLengthSeconds <= 0.f)
	{
		return;
	}

	TimeOfDay += DeltaSeconds * (24.f / DayLengthSeconds);
	if (TimeOfDay >= 24.f)
	{
		TimeOfDay = FMath::Fmod(TimeOfDay, 24.f);
		++Day;
	}
}

int32 AFarmGameState::SleepUntilMorning()
{
	++Day;
	TimeOfDay = FMath::Clamp(WakeUpHour, 0.f, 23.99f);
	ApplySun();
	return Day;
}

void AFarmGameState::SetTimeOfDay(float NewHour)
{
	if (!HasAuthority())
	{
		return;
	}

	TimeOfDay = FMath::Clamp(NewHour, 0.f, 23.99f);
	UE_LOG(LogFarmGame, Log, TEXT("Time set to %.2f (day %d)"), TimeOfDay, Day);
	ApplySun();
}

void AFarmGameState::SetDayLength(float NewSeconds)
{
	if (!HasAuthority())
	{
		return;
	}

	DayLengthSeconds = FMath::Max(1.f, NewSeconds);
}

void AFarmGameState::RestoreTime(int32 InDay, float InHour)
{
	if (!HasAuthority())
	{
		return;
	}

	Day = FMath::Max(1, InDay);
	TimeOfDay = FMath::Clamp(InHour, 0.f, 23.99f);
	ApplySun();
	UE_LOG(LogFarmGame, Log, TEXT("Clock restored to day %d at %.2f"), Day, TimeOfDay);
}

void AFarmGameState::ResetToNewGame()
{
	if (!HasAuthority())
	{
		return;
	}

	Day = InitialDay;
	TimeOfDay = InitialTimeOfDay;
	bClockPaused = false;
	ApplySun();
	UE_LOG(LogFarmGame, Log, TEXT("Clock reset to day %d at %.2f"), Day, TimeOfDay);
}

float AFarmGameState::GetSunElevation() const
{
	// 06:00 -> 0 (sunrise), 12:00 -> 1 (noon), 18:00 -> 0 (sunset), 00:00 -> -1 (midnight)
	return FMath::Sin((TimeOfDay - 6.f) / 12.f * PI);
}

void AFarmGameState::ApplySun()
{
	if (!SunLight)
	{
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(FName("Sun")))
			{
				SunLight = *It;
				break;
			}
		}
	}

	if (!SunLight)
	{
		return;
	}

	if (!bMoonSearched)
	{
		bMoonSearched = true;
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(FName("Moon")))
			{
				MoonLight = *It;
				break;
			}
		}
	}

	// Day: 06:00 sun on the horizon -> 12:00 straight overhead -> 18:00 opposite horizon.
	// Night (18:00 - 06:00): the sun continues below the horizon (so the sky atmosphere turns dark)
	// while the "Moon" actor travels overhead with a dim blue light.
	const float Elevation = GetSunElevation();
	const bool bNight = TimeOfDay < 6.f || TimeOfDay >= 18.f;
	const float NightHours = TimeOfDay >= 18.f ? TimeOfDay - 18.f : (TimeOfDay < 6.f ? TimeOfDay + 6.f : 0.f);

	const float DayAlpha = FMath::SmoothStep(0.f, 0.2f, Elevation);
	// The moon fades in quickly after sunset and out before sunrise, and is kept at least 25 degrees
	// above the horizon so the farm never drops to pitch black right at dusk.
	const float MoonAlpha = bNight ? FMath::SmoothStep(0.f, 0.1f, FMath::Sin(NightHours / 12.f * PI)) : 0.f;
	const float MoonPitch = -(25.f + (NightHours / 12.f) * 130.f);

	UDirectionalLightComponent* SunComp = Cast<UDirectionalLightComponent>(SunLight->GetLightComponent());

	if (MoonLight && MoonLight != SunLight)
	{
		SunLight->SetActorRotation(FRotator(-(TimeOfDay - 6.f) / 12.f * 180.f, 30.f, 0.f));
		MoonLight->SetActorRotation(FRotator(MoonPitch, 30.f, 0.f));

		if (SunComp)
		{
			// Warm orange near the horizon (sunrise / sunset), neutral warm white at noon, off at night.
			SunComp->SetIntensity(DayLightIntensity * DayAlpha);
			SunComp->SetLightColor(FMath::Lerp(
				FLinearColor(1.f, 0.55f, 0.35f),
				FLinearColor(1.f, 0.96f, 0.88f),
				DayAlpha));
		}

		if (UDirectionalLightComponent* MoonComp = Cast<UDirectionalLightComponent>(MoonLight->GetLightComponent()))
		{
			MoonComp->SetIntensity(NightLightIntensity * MoonAlpha);
			MoonComp->SetLightColor(FLinearColor(0.55f, 0.65f, 1.f));
		}
	}
	else if (SunComp)
	{
		// Fallback for maps without a "Moon" actor: the sun itself becomes the moon at night.
		const float LightPitch = bNight
			? MoonPitch
			: -((TimeOfDay - 6.f) / 12.f) * 180.f;
		SunLight->SetActorRotation(FRotator(LightPitch, 30.f, 0.f));

		SunComp->SetIntensity(FMath::Max(DayLightIntensity * DayAlpha, NightLightIntensity * MoonAlpha));
		SunComp->SetLightColor(FMath::Lerp(
			FLinearColor(0.45f, 0.55f, 0.95f),
			FLinearColor(1.f, 0.96f, 0.88f),
			DayAlpha));
	}
}

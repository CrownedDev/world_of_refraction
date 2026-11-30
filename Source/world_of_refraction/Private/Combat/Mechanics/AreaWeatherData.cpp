#include "Combat/Mechanics/AreaWeatherData.h"

#include "EngineUtils.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UnrealType.h"
#include "WoRLog.h"

const FName AreaWeather::SKY_PRESET_PROPERTY(TEXT("Static Weather"));

namespace AreaWeatherInternal
{
	FObjectPropertyBase *FindPresetProperty(const AActor *Actor)
	{
		return Actor ? FindFProperty<FObjectPropertyBase>(Actor->GetClass(), AreaWeather::SKY_PRESET_PROPERTY) : nullptr;
	}
}

FString UAreaWeatherData::GetAreaWeatherString() const
{
	return FString::Printf(TEXT("[AreaWeather] %s: sky look %s"), *GetName(), SkyLook.IsNull() ? TEXT("(none)") : *SkyLook.ToString());
}

void UAreaWeatherData::PrintAreaWeather() const
{
	UE_LOG(LogWoR, Display, TEXT("%s"), *GetAreaWeatherString());
}

AActor *AreaWeather::FindSky(const UWorld *World)
{
	if (!World)
	{
		return nullptr;
	}
	// shortcut: the first sky in the loaded levels; a sky in a sublevel streamed in later, or a second sky, is missed. Upgrade when a map has one.
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (AreaWeatherInternal::FindPresetProperty(*It))
		{
			return *It;
		}
	}
	return nullptr;
}

bool AreaWeather::ApplyBeforeBeginPlay(UWorld *World, const UAreaWeatherData *Weather)
{
	UObject *Look = Weather ? Weather->SkyLook.LoadSynchronous() : nullptr;
	AActor *Sky = FindSky(World);
	FObjectPropertyBase *Preset = AreaWeatherInternal::FindPresetProperty(Sky);
	if (!Look || !Preset)
	{
		UE_LOG(LogWoR, Warning, TEXT("[AreaWeather] %s keeps its sky: %s"), World ? *World->GetMapName() : TEXT("(no world)"),
			   !Weather ? TEXT("no area weather") : !Look ? TEXT("the area weather has no sky look") : TEXT("no sky with a Static Weather in the level"));
		return false;
	}
	if (!Look->IsA(Preset->PropertyClass))
	{
		UE_LOG(LogWoR, Warning, TEXT("[AreaWeather] %s's sky look %s is not a %s; the sky is kept"), *Weather->GetName(), *Look->GetName(),
			   *GetNameSafe(Preset->PropertyClass));
		return false;
	}
	Preset->SetObjectPropertyValue_InContainer(Sky, Look);
	UE_LOG(LogWoR, Log, TEXT("[AreaWeather] %s: %s starts in %s (%s)"), *World->GetMapName(), *Sky->GetName(), *Look->GetName(), *Weather->GetName());
	return true;
}

FString AreaWeather::GetSkyString(const UWorld *World)
{
	const AActor *Sky = FindSky(World);
	const FObjectPropertyBase *Preset = AreaWeatherInternal::FindPresetProperty(Sky);
	return Preset ? FString::Printf(TEXT("[AreaWeather] sky %s, Static Weather %s"), *Sky->GetName(),
									*GetNameSafe(Preset->GetObjectPropertyValue_InContainer(Sky)))
				  : FString(TEXT("[AreaWeather] no sky with a Static Weather in this level"));
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GAreaWeatherPrintCommand(
	TEXT("wor.World.Weather"),
	TEXT("Q-S3: log this level's sky and the weather preset it started in."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World) { UE_LOG(LogWoR, Display, TEXT("%s"), *AreaWeather::GetSkyString(World)); }));
#endif

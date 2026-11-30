// Q-S3 (Crown, 2026-11-30): a place's own weather (the hub, each trial), apart from the leaders' cosmetic weather.
// Applied when the place's level loads: the level's SoStylized sky takes the look as its Static Weather before it
// begins play, so it starts in it with no blend. Debug: GetAreaWeatherString, Print Area Weather, wor.World.Weather.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AreaWeatherData.generated.h"

class AActor;
class UWorld;

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UAreaWeatherData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The sky's look: a SoStylized weather preset (PDA_Weather) made for this place, not a character's cosmetic one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather")
	TSoftObjectPtr<UPrimaryDataAsset> SkyLook;

	FString GetAreaWeatherString() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintAreaWeather() const;
};

namespace AreaWeather
{
	/** The sky's preset property (BP_StylizedSky's Static Weather), read at its BeginPlay. */
	extern WORLD_OF_REFRACTION_API const FName SKY_PRESET_PROPERTY;

	/** The first actor in World whose class has the sky's preset property; null with none. */
	WORLD_OF_REFRACTION_API AActor *FindSky(const UWorld *World);

	/** Sets the sky's preset to Weather's look; call before the level begins play. False (logged) with no sky, no look,
	 *  or a look the property doesn't take. */
	WORLD_OF_REFRACTION_API bool ApplyBeforeBeginPlay(UWorld *World, const UAreaWeatherData *Weather);

	/** Debug: the level's sky and its preset. */
	WORLD_OF_REFRACTION_API FString GetSkyString(const UWorld *World);
}

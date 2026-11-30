
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WoRAbilityDebug.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API UWoRAbilityDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** A header (the switch, the ASC, the loadout skill count) and one line per granted skill spec. */
	UFUNCTION(BlueprintPure, Category = "Debug|GAS")
	static FString GetAbilitiesString(AActor *Actor);

	/** Logs GetAbilitiesString for every combatant; returns the number of skill specs found. */
	UFUNCTION(BlueprintCallable, Category = "Debug|GAS", meta = (WorldContext = "WorldContextObject"))
	static int32 PrintAbilities(const UObject *WorldContextObject);
};

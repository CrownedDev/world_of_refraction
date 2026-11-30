// D-089

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TurnStartEnergyDebug.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API UTurnStartEnergyDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** One line: EP now, the turn-start offer (share and minimum), and the gate that refuses it, if any. */
	UFUNCTION(BlueprintPure, Category = "Debug|Combat")
	static FString GetEnergyString(AActor *Actor);

	/** Logs GetEnergyString for every combatant; returns how many would gain EP at their next turn start. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Combat", meta = (WorldContext = "WorldContextObject"))
	static int32 PrintEnergy(const UObject *WorldContextObject);
};

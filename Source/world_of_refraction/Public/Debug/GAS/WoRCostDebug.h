
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WoRCostDebug.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API UWoRCostDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** One line: the cost path (GAS or the old calls) and its reasons, EP / HP and their attributes, the spec probe. */
	UFUNCTION(BlueprintPure, Category = "Debug|GAS")
	static FString GetCostString(AActor *Actor);

	/** Logs GetCostString for every combatant; returns how many pay through GAS. */
	UFUNCTION(BlueprintCallable, Category = "Debug|GAS", meta = (WorldContext = "WorldContextObject"))
	static int32 PrintCosts(const UObject *WorldContextObject);
};

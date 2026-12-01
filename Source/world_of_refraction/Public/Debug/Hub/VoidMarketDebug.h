// D-288: inspect the Void Market without opening it in PIE.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "VoidMarketDebug.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API UVoidMarketDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Every upgrade (bought or not, cost, kind, amount) and the totals the run reads. */
	UFUNCTION(BlueprintPure, Category = "Debug|Hub", meta = (WorldContext = "WorldContextObject"))
	static FString GetVoidMarketString(const UObject *WorldContextObject);

	/** Logs GetVoidMarketString and shows it on screen. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Hub", meta = (WorldContext = "WorldContextObject"))
	static void PrintVoidMarket(const UObject *WorldContextObject);
};

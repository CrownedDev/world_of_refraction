
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Save/WoRSaveTypes.h"
#include "SaveDebug.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API USaveDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static FString GetSaveString(const FWoRSaveData &Data);

	/** Logs the slot as last captured (at the last save point or level change), without writing. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Save", meta = (WorldContext = "WorldContextObject"))
	static void PrintSaveState(const UObject *WorldContextObject);
};

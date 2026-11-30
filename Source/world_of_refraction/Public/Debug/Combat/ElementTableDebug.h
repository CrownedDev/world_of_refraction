
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ElementTableDebug.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API UElementTableDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** One line per row: type, element, physical, gem, essence, break trigger, immunity, BD flags. */
	UFUNCTION(BlueprintPure, Category = "Debug|Combat")
	static FString GetElementTableString();

	static TArray<FString> CompareElements();

	/** Logs CompareElements (or that every row agrees) and shows the count on screen. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Combat")
	static void PrintCompareElements();
};

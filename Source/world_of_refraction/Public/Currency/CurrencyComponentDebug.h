
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CurrencyComponentDebug.generated.h"

class UCurrencyComponent;

/**
 * Debug utilities for UCurrencyComponent.
 */
UCLASS()
class WORLD_OF_REFRACTION_API UCurrencyComponentDebug : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** One-line wallet dump. */
    UFUNCTION(BlueprintPure, Category = "Currency Debug")
    static FString GetWalletString(const UCurrencyComponent *Wallet);
};

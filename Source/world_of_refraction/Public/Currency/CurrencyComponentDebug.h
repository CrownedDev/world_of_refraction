// CurrencyComponentDebug.h
// Debug formatting for UCurrencyComponent wallets (Resources_Design.md). Matches the
// project debug-tool pattern (CharacterDataDebug): a UBlueprintFunctionLibrary of static
// helpers. This file holds the FORMATTING; the component owns the CallInEditor "Print
// Wallet" button, which calls in here — so the split stays clean (Debug = formatting,
// component = the button + log/on-screen surfacing).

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

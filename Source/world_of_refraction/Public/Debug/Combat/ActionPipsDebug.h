
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ActionPipsDebug.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API UActionPipsDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** e.g. "actions 2 / Max 3 (+75/100) | points 175 (gear 0 + ... ) | regain 2 (Reflex share 0.62)". */
	UFUNCTION(BlueprintPure, Category = "Debug|Actions")
	static FString GetActionsString(AActor *Actor);

	/** Logs and shows GetActionsString for every actor with a CharacterDataComponent. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Actions", meta = (WorldContext = "WorldContextObject"))
	static void PrintActions(const UObject *WorldContextObject);

	/** Adds Points debug action points to every combatant (negative takes them away), then prints. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Actions", meta = (WorldContext = "WorldContextObject"))
	static void AddDebugActionPoints(const UObject *WorldContextObject, int32 Points);

	/** Sets every combatant to its fight-start actions (1, capped at Max; D-274), then prints. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Actions", meta = (WorldContext = "WorldContextObject"))
	static void ResetActionsForFight(const UObject *WorldContextObject);
};

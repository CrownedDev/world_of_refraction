
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "EquipmentRollDebug.generated.h"

/**
 * Debug utilities for the per-instance equipment roll system.
 * OBSOLETE (B-335, D-127; delete in the D-124 sweep): the rolls are retired, so after the sweep there is nothing to inspect.
 */
UCLASS()
class WORLD_OF_REFRACTION_API UEquipmentRollDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Full per-slot roll report for the actor's active loadout: per equipped
	 *  weapon/ring/evolution — the path marker (INSTANCE ROLL vs asset-Base
	 *  fallback), the instance identity (PersistentID where it exists), the
	 *  non-zero StatBonus/ResistanceBonus values, and Pool/MaxPool state —
	 *  plus the GetActiveStatBonus/GetActiveResistanceBonus aggregates combat
	 *  actually consumes. */
	UFUNCTION(BlueprintPure, Category = "Equipment|Debug")
	static FString GetEquipmentRollString(AActor *Actor);

	/** Screen-print GetEquipmentRollString (line-split, reverse-ordered). */
	UFUNCTION(BlueprintCallable, Category = "Equipment|Debug")
	static void PrintEquipmentRoll(AActor *Actor, float Duration = 12.0f, FLinearColor TextColor = FLinearColor::Yellow);

	/** Log GetEquipmentRollString to the output log. */
	UFUNCTION(BlueprintCallable, Category = "Equipment|Debug")
	static void LogEquipmentRoll(AActor *Actor);
};


#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LoadoutRulesDebug.generated.h"

class ULoadoutComponent;
class UPoolSubsystem;
struct FWornGear;

UCLASS()
class WORLD_OF_REFRACTION_API ULoadoutRulesDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Logs what the loadout rules report on every character's active loadout and shows it on screen (wor.Loadout.PrintFindings), e.g. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Loadout", meta = (WorldContext = "WorldContextObject"))
	static void PrintLoadoutFindings(const UObject *WorldContextObject);

	// D-110
	static FString GetCompareSlotsString(const ULoadoutComponent *Loadout);

	/** Logs GetCompareSlotsString for every character in the world and shows it on screen (wor.Loadout.CompareSlots). */
	UFUNCTION(BlueprintCallable, Category = "Debug|Loadout", meta = (WorldContext = "WorldContextObject"))
	static void CompareLoadoutSlots(const UObject *WorldContextObject);

	static FString TryAbilityPick(ULoadoutComponent *Loadout, const FString &AbilityName);

	// D-221
	static FString GetWornGearString(FName CharacterKey, const FWornGear &Worn, const UPoolSubsystem *Pool);

	static void PrintWornGear(const UObject *WorldContextObject, const FString &MemberFilter);
};

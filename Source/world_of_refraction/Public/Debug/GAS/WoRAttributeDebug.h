
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WoRAttributeDebug.generated.h"

class UAbilitySystemComponent;
struct FGameplayAttribute;

UCLASS()
class WORLD_OF_REFRACTION_API UWoRAttributeDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** One "Attribute=value" line per mirrored attribute, or why there are none. */
	UFUNCTION(BlueprintPure, Category = "Debug|GAS")
	static FString GetAttributesString(AActor *Actor);

	/** One line per attribute whose value differs from its source getter, or whose composed base or
	 *  stat-sources effect is wrong; empty when all match. */
	UFUNCTION(BlueprintPure, Category = "Debug|GAS")
	static FString GetAttributeMismatchString(AActor *Actor);

	/** Logs every combatant's mismatches; returns how many combatants differ. */
	UFUNCTION(BlueprintCallable, Category = "Debug|GAS", meta = (WorldContext = "WorldContextObject"))
	static int32 CompareAttributes(const UObject *WorldContextObject);

private:
	static void AddResistanceSourceMismatches(const AActor *Actor, const UAbilitySystemComponent &ASC, const FGameplayAttribute &Attribute,
											  TArray<FString> &Mismatches);
	static void AddComposedMismatches(const AActor *Actor, const UAbilitySystemComponent &ASC, const FGameplayAttribute &Attribute,
									  TArray<FString> &Mismatches);
};

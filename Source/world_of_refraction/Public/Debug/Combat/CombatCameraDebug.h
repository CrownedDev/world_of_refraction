
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Combat/Camera/CombatCameraTypes.h"
#include "CombatCameraDebug.generated.h"

class UCombatCameraDirector;
class USkillDataBase;

UCLASS()
class WORLD_OF_REFRACTION_API UCombatCameraDebug : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static FString GetCameraStateString(const UCombatCameraDirector *Director);

	static UCombatCameraDirector *FindDirector(const UObject *WorldContextObject);

	/** Logs GetCameraStateString and shows it on screen. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Combat", meta = (WorldContext = "WorldContextObject"))
	static void PrintCameraState(const UObject *WorldContextObject);

	static FString GetCameraStyleShotOrderString(ESkillCameraStyle Style);

	static FString GetSkillCameraStyleString(const USkillDataBase *Skill);

	/** Logs GetSkillCameraStyleString. Console: wor.Camera.StylePreview prints every style's order. */
	UFUNCTION(BlueprintCallable, Category = "Debug|Combat")
	static void PrintSkillCameraStyle(const USkillDataBase *Skill);
};

// D-190

#pragma once

#include "CoreMinimal.h"
#include "TextSizeSetting.generated.h"

/** How large the text is; Normal is the default (FSavedSettings::TextSize). */
UENUM(BlueprintType)
enum class ETextSizeLevel : uint8
{
	Normal,
	Large,
	Larger
};

namespace WoRTextSize
{
	WORLD_OF_REFRACTION_API FText GetSettingName();
	WORLD_OF_REFRACTION_API FText GetLevelName(ETextSizeLevel Level);
	WORLD_OF_REFRACTION_API float GetScale(ETextSizeLevel Level);
	WORLD_OF_REFRACTION_API void Apply(ETextSizeLevel Level, const UObject *Owner);
	WORLD_OF_REFRACTION_API void Restore(const UObject *Owner);
	WORLD_OF_REFRACTION_API FString GetTextSizeString(ETextSizeLevel Level);
}

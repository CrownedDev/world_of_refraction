// D-164, D-110, D-111

#pragma once

#include "CoreMinimal.h"
#include "Equipment/EquipmentDataBase.h"
#include "ApparelData.generated.h"

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UApparelData : public UEquipmentDataBase
{
	GENERATED_BODY()

public:
	FEquipmentStatBonus GetStatLines() const;

	bool HasUnusedStatLines() const;

	FString GetApparelString() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintApparel() const;
};

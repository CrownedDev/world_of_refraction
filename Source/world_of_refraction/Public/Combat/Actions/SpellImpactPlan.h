// Q-032d

#pragma once

#include "CoreMinimal.h"

class USpellData;
struct FSkillCastEntry;

struct WORLD_OF_REFRACTION_API FSpellImpactPlan
{
	int32 ImpactsPerTarget = 1;
	int32 AuthoredHitCount = 1;
	bool bUsesDamageSplit = true;
	bool bOffensive = false;
};

namespace SpellImpactPlan
{
	WORLD_OF_REFRACTION_API int32 ArrivalsOf(const FSkillCastEntry &Entry);

	WORLD_OF_REFRACTION_API FSpellImpactPlan Make(const USpellData &Spell);

	WORLD_OF_REFRACTION_API bool IsSingleEntrySingleHit(const USpellData &Spell);

	WORLD_OF_REFRACTION_API bool IsWidened(const USpellData &Spell);

	WORLD_OF_REFRACTION_API int32 CastEntryOfImpact(const USpellData &Spell, int32 ImpactIndex);

	WORLD_OF_REFRACTION_API int32 ImpactBaseSlice(int32 BaseDamage, int32 ImpactCount, const TArray<float> &SplitPercents, int32 ImpactIndex);

	WORLD_OF_REFRACTION_API FString GetPlanString(const USpellData &Spell);
}

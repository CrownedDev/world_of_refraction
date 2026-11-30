
#pragma once

#include "CoreMinimal.h"
#include "Combat/Resistance/EWoRDamageType.h"

enum class ECrystalType : uint8;
enum class EEssenceType : uint8;
enum class ESkillEffectType : uint8;

struct FElementRow
{
	EWoRDamageType Type;
	ESpellElement Element;
	EPhysicalDamageType Physical;
	// Q-145b
	EWoRDamageType AlsoResistedBy;
	ECrystalType Gem;
	// OBSOLETE (B-333b): the typed essences retire (D-125); goes with them in the sweep (D-124).
	EEssenceType Essence;
	ESkillEffectType BreakTrigger;
	ESkillEffectType Immunity;
	FLinearColor Colour;
	bool bBDAbsorbable;
	bool bBDForbidden;
};

namespace ElementTable
{
	WORLD_OF_REFRACTION_API const TArray<FElementRow> &Rows();

	WORLD_OF_REFRACTION_API const FElementRow &For(EWoRDamageType Type);

	WORLD_OF_REFRACTION_API const FElementRow &ForElement(ESpellElement Element);

	WORLD_OF_REFRACTION_API const FElementRow &ForPhysical(EPhysicalDamageType Physical);
}

// D-224

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/SkillGearRequirement.h"

class USkillDataBase;
class UEvolutionItemData;
struct FWeaponInventoryEntry;
struct FRingInventoryEntry;

struct WORLD_OF_REFRACTION_API FSkillGearHost
{
	ESkillGearKind Kind = ESkillGearKind::None;
	EWeaponType WeaponType = EWeaponType::Sword;
	EAdapterForm Form = EAdapterForm::Ring;
	ESpellElement Element = ESpellElement::None;
	const UEvolutionItemData *Evolution = nullptr;

	// D-209
	static FSkillGearHost FromWeapon(const FWeaponInventoryEntry &Entry);
	static FSkillGearHost FromAdapter(const FRingInventoryEntry &Entry);
	static FSkillGearHost FromEvolutionSeat(const UEvolutionItemData *Evolution);
};

namespace SkillRequirementRules
{
	WORLD_OF_REFRACTION_API bool IsMet(const USkillDataBase *Skill, const FSkillGearHost &Host);

	WORLD_OF_REFRACTION_API FText GetNeedText(const USkillDataBase *Skill);

	WORLD_OF_REFRACTION_API FString GetRequirementString(const USkillDataBase *Skill);
}

// D-145, Q-440d

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/SpellSchool.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "Loadout/SkillRequirementRules.h"

class UAbilityData;
class USpellData;

enum class ELoadoutSkillList : uint8
{
	Innate,
	WeaponSkills,
	AdapterSpells
};

struct FLoadoutSkillTab
{
	FText Title;
	int32 Filled = 0;
	ELoadoutSkillList List = ELoadoutSkillList::Innate;
	ESpellSchool School = ESpellSchool::Destruction;
	FLoadoutScreenRow Gear;
	// D-224
	FSkillGearHost Host;
	TArray<FLoadoutScreenRow> Rows;
};

struct FLoadoutSkillsPage
{
	TArray<FLoadoutSkillTab> Tabs;
	int32 Points = 0;
	int32 MaxPoints = 0;
	int32 Discount = 0;
	FText Refusal;
};

namespace WoRLoadoutSkills
{
	WORLD_OF_REFRACTION_API FLoadoutSkillsPage BuildSkillsPage(const FCombatLoadout &Loadout, ECharacterClass Class, int32 Discount,
															   const TArray<USpellData *> &LearnedSpells);

	WORLD_OF_REFRACTION_API FLoadoutSkillsPage BuildSkillsPage(UWorld *World, const FLoadoutScreenMember &Member);

	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenChoice> BuildSkillChoices(const FLoadoutSkillsPage &Page, int32 Tab, const FLoadoutScreenRow &Row,
																		   const TArray<UAbilityData *> &LearnedAbilities,
																		   const TArray<USpellData *> &LearnedSpells, const TArray<UAbilityData *> &BuiltIns,
																		   bool bAllLearned = false);

	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenChoice> BuildSkillChoices(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutSkillsPage &Page,
																		   int32 Tab, const FLoadoutScreenRow &Row, bool bAllLearned = false);

	WORLD_OF_REFRACTION_API bool PutSkill(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutSkillTab &Tab, const FLoadoutScreenRow &Row,
										  USkillDataBase *Skill, FText &OutRefusal);

	WORLD_OF_REFRACTION_API FText ApplySkill(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutSkillTab &Tab, const FLoadoutScreenRow &Row,
											 USkillDataBase *Skill);

	WORLD_OF_REFRACTION_API FString GetSkillsPageString(UWorld *World);
}

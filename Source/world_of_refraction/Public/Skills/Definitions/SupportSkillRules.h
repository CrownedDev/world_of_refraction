
#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Combat/Actions/ActionStructs.h"

namespace SupportSkillRules
{
	inline bool IsSupportSkill(const USkillDataBase *Skill)
	{
		if (!Skill)
		{
			return false;
		}
		if (const USpellData *Spell = Cast<USpellData>(Skill))
		{
			const ESpellSchool School = Spell->GetSchool();
			if (School == ESpellSchool::Enhancement || School == ESpellSchool::Restoration)
			{
				return true;
			}
		}
		return Skill->BaseDamage == 0 && Skill->HasBuffEffects();
	}

	// D-275
	inline bool IsWeaponBuffOrDebuff(const USkillDataBase *Skill)
	{
		return Skill && Skill->IsA<UAbilityData>() && Skill->BaseDamage <= 0 && (Skill->HasBuffEffects() || Skill->HasDebuffEffects());
	}

	inline FAction WithoutWeaponBuffOrDebuffInfusion(const FAction &Action)
	{
		FAction Out = Action;
		if (IsWeaponBuffOrDebuff(Action.SkillData))
		{
			Out.SelectedSource = EInfusionSourceOption::None;
			Out.bIceInfusion = false;
			Out.AbilityInfusionLevel = 0;
			Out.SpellInfusionLevel = 0;
		}
		return Out;
	}

	inline bool IsFriendlyNoDamageSkill(const USkillDataBase *Skill)
	{
		return Skill && Skill->BaseDamage <= 0 &&
			   (Skill->TargetType == ETargetType::Self || Skill->TargetType == ETargetType::Ally);
	}

	inline int32 GetAuthoredStatusBuildup(const USkillDataBase *Skill)
	{
		return Skill && !IsSupportSkill(Skill) ? Skill->StatusBuildup : 0;
	}
}

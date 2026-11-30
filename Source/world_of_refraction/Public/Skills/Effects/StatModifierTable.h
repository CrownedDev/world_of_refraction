
#pragma once

#include "CoreMinimal.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Skills/Effects/ESkillEffectType.h"

struct FStatModifierRow
{
	ESkillEffectType Buff = ESkillEffectType::None;
	ESkillEffectType Debuff = ESkillEffectType::None;
	ESkillEffectType Modify = ESkillEffectType::None;
	bool bBuffNeverNegative = false;
	bool bGenericElementOnly = false;
};

namespace StatModifierTable
{
	inline FStatModifierRow Find(ESubStat Stat)
	{
		using E = ESkillEffectType;
		switch (Stat)
		{
		case ESubStat::Efficiency:       return {E::EfficiencyBuff, E::EfficiencyDebuff};
		case ESubStat::SpellDamage:      return {E::SpellDamageBuff, E::SpellDamageDebuff};
		case ESubStat::StatusMultiplier: return {E::StatusMultiplierBuff, E::StatusMultiplierDebuff, E::None, false, true};
		case ESubStat::CritDamage:       return {E::ModifyCritDamage, E::CritDamageDebuff, E::None, true};
		case ESubStat::SpellSpeed:       return {E::SpellSpeedBuff, E::SpellSpeedDebuff};
		case ESubStat::Defense:          return {E::DefenseBuff, E::DefenseDebuff};
		case ESubStat::ActionSpeed:      return {E::ActionSpeedBuff, E::ActionSpeedDebuff};
		case ESubStat::RawDamage:        return {E::RawDamageBuff, E::RawDamageDebuff};
		case ESubStat::Resistance:       return {E::None, E::None, E::ModifyStatusResist};
		case ESubStat::TurnSpeed:        return {E::TurnSpeedBuff, E::TurnSpeedDebuff, E::ModifyTurnSpeed};
		case ESubStat::Luck:             return {E::LuckBuff, E::LuckDebuff};
		case ESubStat::Reflex:           return {E::ReflexBuff, E::ReflexDebuff};
		case ESubStat::None:
		default:                         return {};
		}
	}
}

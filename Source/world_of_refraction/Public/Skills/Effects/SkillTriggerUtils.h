
#pragma once

#include "Skills/Effects/ESkillTrigger.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/GuardRules.h"

namespace SkillTriggerUtils
{
    inline bool IsThresholdTrigger(ESkillTrigger Trigger)
    {
        return Trigger == ESkillTrigger::OnHPBelowThreshold
            || Trigger == ESkillTrigger::OnHPAboveThreshold
            || Trigger == ESkillTrigger::OnEnergyBelowThreshold
            || Trigger == ESkillTrigger::OnEnergyAboveThreshold;
    }

    inline bool IsDefenseOutcomeTrigger(ESkillTrigger T)
    {
        return T == ESkillTrigger::OnParry || T == ESkillTrigger::OnPerfectParry
            || T == ESkillTrigger::OnBlock || T == ESkillTrigger::OnPerfectBlock
            || T == ESkillTrigger::OnDodge || T == ESkillTrigger::OnPerfectDodge
            || T == ESkillTrigger::OnGuard || T == ESkillTrigger::OnPerfectGuard
            || T == ESkillTrigger::OnTakeDamage
            || T == ESkillTrigger::OnFlawlessParry;
    }

    inline void DefenseOutcomeToTriggers(EDefenseType Type, bool bPerfect,
                                         TArray<ESkillTrigger> &OutTriggers)
    {
        switch (GuardRules::Normalize(Type))
        {
        case EDefenseType::None:  OutTriggers.Add(ESkillTrigger::OnTakeDamage); break;
        // D-084, D-087
        case EDefenseType::Block: OutTriggers.Append({ESkillTrigger::OnGuard, ESkillTrigger::OnBlock});
                                  if (bPerfect)
                                  {
                                      OutTriggers.Append({ESkillTrigger::OnPerfectGuard, ESkillTrigger::OnPerfectBlock,
                                                          ESkillTrigger::OnParry, ESkillTrigger::OnPerfectParry});
                                  }
                                  break;
        case EDefenseType::Dodge: OutTriggers.Add(ESkillTrigger::OnDodge);
                                  if (bPerfect) OutTriggers.Add(ESkillTrigger::OnPerfectDodge); break;
        default: break;
        }
    }
}

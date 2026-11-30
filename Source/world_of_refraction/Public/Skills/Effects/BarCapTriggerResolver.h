
#pragma once

#include "CoreMinimal.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Combat/Elements/ElementTable.h"
#include "Combat/Damage/WoRHitKind.h"

namespace BarCapTriggerResolver
{
    inline ESkillEffectType ResolveTrigger(ESpellElement Element, EPhysicalDamageType PhysicalType,
                                           bool bSourceIsBrokenDarkness)
    {
        if (Element == ESpellElement::Darkness && bSourceIsBrokenDarkness)
        {
            return ESkillEffectType::DrainEnergy;
        }
        const ESkillEffectType ElementTrigger = ElementTable::ForElement(Element).BreakTrigger;
        return ElementTrigger != ESkillEffectType::None ? ElementTrigger
                                                        : ElementTable::ForPhysical(PhysicalType).BreakTrigger;
    }

    // D-090
    inline ESkillEffectType ResolveTrigger(const FWoRHitKind &Kind, bool bSourceIsBrokenDarkness)
    {
        const EWoRDamageType ElementType = Kind.ElementType();
        if (ElementType == WoRDamageType::ElementToDamageType(Kind.Element))
        {
            return ResolveTrigger(Kind.Element, Kind.Physical, bSourceIsBrokenDarkness);
        }
        const ESkillEffectType DealtTrigger = ElementTable::For(ElementType).BreakTrigger;
        return DealtTrigger != ESkillEffectType::None ? DealtTrigger
                                                      : ResolveTrigger(Kind.Element, Kind.Physical, bSourceIsBrokenDarkness);
    }
}

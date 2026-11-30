
#pragma once

#include "Skills/Definitions/ESpellElement.h"

namespace ElementHelpers
{
    constexpr bool IsConcrete(ESpellElement Element)
    {
        return Element != ESpellElement::Generic && Element != ESpellElement::None;
    }

    constexpr bool IsInherit(ESpellElement Element)
    {
        return Element == ESpellElement::Generic;
    }

    constexpr bool IsAnySpellSource(ESpellElement Element)
    {
        return Element == ESpellElement::Reality;
    }

    constexpr bool SpellElementMatchesHost(ESpellElement SpellElement, ESpellElement HostElement)
    {
        return SpellElement == ESpellElement::Generic
            || IsAnySpellSource(HostElement)
            || SpellElement == HostElement;
    }
}

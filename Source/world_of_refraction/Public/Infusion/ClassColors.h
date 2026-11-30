
#pragma once

#include "Character/CharacterData.h"
#include "CoreMinimal.h"
#include "Infusion/ElementColors.h"

namespace ClassColors
{
    inline const FLinearColor ResonatorSilver = FLinearColor(0.75f, 0.78f, 0.82f);

    inline FLinearColor GetColorForCharacter(const UCharacterData *Data)
    {
        if (!Data)
        {
            return FLinearColor::White;
        }

        switch (Data->CharacterClass)
        {
        case ECharacterClass::Caster:
            return ElementColors::GetColorForElement(Data->InnateElement);
        case ECharacterClass::Resonator:
            return ResonatorSilver;
        case ECharacterClass::Generic:
        default:
            return ElementColors::GetColorForElement(ESpellElement::Generic);
        }
    }
}

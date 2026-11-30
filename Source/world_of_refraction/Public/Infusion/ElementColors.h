// ElementColors.h
// Color constants for each element. B-294 (D-106): the tuned palette from analysis/ElementPalette_2026-10-29.md
// section 3a. Each element keeps its identity and the lightness is spread so no two of the nine elements fall under
// CIEDE2000 10 in normal, protan, deutan or tritan vision (WoR.Elements.Palette). Darkness stays a near-black grey
// (Crown) and needs a pale outline where it is text.

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Elements/ElementTable.h"

namespace ElementColors
{
    inline const FLinearColor Fire = FLinearColor(0.434f, 0.023f, 0.009f);
    inline const FLinearColor Lightning = FLinearColor(0.631f, 0.188f, 0.027f);
    inline const FLinearColor Earth = FLinearColor(1.0f, 0.604f, 0.0f);
    inline const FLinearColor Wind = FLinearColor(0.0f, 0.392f, 0.147f);
    inline const FLinearColor Water = FLinearColor(0.023f, 0.188f, 0.745f);
    inline const FLinearColor Ice = FLinearColor(0.552f, 0.880f, 1.0f);
    inline const FLinearColor Reality = FLinearColor(0.102f, 0.027f, 0.658f);  // D-024
    inline const FLinearColor Void = FLinearColor(0.552f, 0.262f, 1.0f);  // D-024
    inline const FLinearColor Light = FLinearColor(1.0f, 0.965f, 0.687f);
    inline const FLinearColor Darkness = FLinearColor(0.02f, 0.02f, 0.02f);  // D-106
    inline const FLinearColor Physical = FLinearColor::White;  // Q-111
    inline const FLinearColor Generic = FLinearColor(0.6f, 0.4f, 0.2f);
    inline const FLinearColor BrokenDarkness = Darkness;

    inline FLinearColor GetColorForElement(ESpellElement Element)
    {
        return ElementTable::ForElement(Element).Colour;
    }

    // D-106
    inline bool NeedsTextOutline(ESpellElement Element)
    {
        return Element == ESpellElement::Darkness;
    }

    inline const FLinearColor TextOutline = FLinearColor(0.791f, 0.863f, 0.905f);

}
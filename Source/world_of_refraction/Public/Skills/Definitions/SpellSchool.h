// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SpellSchool.generated.h"

/** Six schools, each a spell's main identity, shown on spells (WoRGameNames::GetSpellSchoolName): Destruction (damage), Conjuration (creation: a conjured thing, which may deal damage), Enhancement (buffs), Restoration (heals, cleanses), Impairment (weakening: stat debuffs) and Manipulation (control: taunt, forcing a target, loss of control). (D-163, D-146) */
UENUM(BlueprintType)
enum class ESpellSchool : uint8
{
    /** The damage school (D-163: brought back; B-356c had retired it onto Conjuration). */
    Destruction UMETA(DisplayName = "Destruction"),
    Enhancement UMETA(DisplayName = "Enhancement"),
    Restoration UMETA(DisplayName = "Restoration"),
    /** Creation: the conjured thing is the identity, even when it deals damage (D-163). */
    Conjuration UMETA(DisplayName = "Conjuration"),
    /** Crowd and conceptual control: taunt, forcing a target onto someone else, loss of control (D-163, B-374). */
    Manipulation UMETA(DisplayName = "Manipulation"),
    /** Debuff control: weakening the target, stat debuffs (D-163, B-374). */
    Impairment UMETA(DisplayName = "Impairment")
};

namespace SpellSchools
{
    // D-163
    inline ESpellSchool ToCurrent(ESpellSchool School)
    {
        return School;
    }

    // D-163
    inline bool IsRetired(ESpellSchool School)
    {
        return ToCurrent(School) != School;
    }
}

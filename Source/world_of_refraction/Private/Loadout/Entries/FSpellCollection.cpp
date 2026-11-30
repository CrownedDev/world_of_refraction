
#include "Loadout/Entries/FSpellCollection.h"
#include "Skills/Definitions/SpellData.h"

bool FSpellCollection::LearnSpell(USpellData *Spell)
{
    if (!Spell || !CanLearn() || HasSpell(Spell))
    {
        return false;
    }
    FSpellInstance Instance(Spell);
    Instance.Tier = Spell->Tier;
    Instance.Quality = EItemQuality::C_Quality;
    LearnedSpells.Add(Instance);
    return true;
}

TArray<USpellData*> FSpellCollection::GetSpellsByElement(ESpellElement Element) const
{
    TArray<USpellData*> Result;
    for (const FSpellInstance& Instance : LearnedSpells)
    {
        if (Instance.Spell && Instance.Spell->Element == Element)
        {
            Result.Add(Instance.Spell);
        }
    }
    return Result;
}

TArray<USpellData*> FSpellCollection::GetSpellsBySchool(ESpellSchool School) const
{
    TArray<USpellData*> Result;
    const ESpellSchool Wanted = SpellSchools::ToCurrent(School);
    for (const FSpellInstance& Instance : LearnedSpells)
    {
        if (Instance.Spell && Instance.Spell->GetSchool() == Wanted)
        {
            Result.Add(Instance.Spell);
        }
    }
    return Result;
}

TArray<USpellData*> FSpellCollection::GetSpellsByElementAndSchool(ESpellElement Element, ESpellSchool School) const
{
    TArray<USpellData*> Result;
    const ESpellSchool Wanted = SpellSchools::ToCurrent(School);
    for (const FSpellInstance& Instance : LearnedSpells)
    {
        if (Instance.Spell && Instance.Spell->Element == Element && Instance.Spell->GetSchool() == Wanted)
        {
            Result.Add(Instance.Spell);
        }
    }
    return Result;
}


#include "Loadout/Entries/FAbilityCollection.h"
#include "Skills/Definitions/AbilityData.h"

bool FAbilityCollection::LearnAbility(UAbilityData* Ability)
{
    if (!Ability || !CanLearn() || HasAbility(Ability))
    {
        return false;
    }
    if (Ability->IsAttack())
    {
        return false;
    }
    FAbilityInstance Instance(Ability);
    Instance.Tier = Ability->Tier;
    Instance.Quality = EItemQuality::C_Quality;
    LearnedAbilities.Add(Instance);
    return true;
}

TArray<UAbilityData*> FAbilityCollection::GetAbilitiesForWeaponType(EWeaponType WeaponType) const
{
    TArray<UAbilityData*> Result;
    for (const FAbilityInstance& Instance : LearnedAbilities)
    {
        UAbilityData* Ability = Instance.Ability;
        if (Ability && !Ability->IsAttack() && Ability->RequiredWeaponType == WeaponType)
        {
            Result.Add(Ability);
        }
    }
    return Result;
}

int32 FAbilityCollection::GetAbilityCountForWeaponType(EWeaponType WeaponType) const
{
    int32 Count = 0;
    for (const FAbilityInstance& Instance : LearnedAbilities)
    {
        if (Instance.Ability && Instance.Ability->RequiredWeaponType == WeaponType)
        {
            Count++;
        }
    }
    return Count;
}

// D-111, Q-316, Q-316b

#include "Pool/PoolSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/InventoryConstants.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"

namespace
{
    template <class TInstance, class TSkill, class TGetSkill>
    bool MoveSkillInstance(TArray<TInstance> &From, TArray<TInstance> &To, const TSkill *Skill, int32 Capacity, TGetSkill GetSkill)
    {
        const int32 Index = From.IndexOfByPredicate([&](const TInstance &I) { return GetSkill(I) == Skill; });
        if (!Skill || Index == INDEX_NONE || To.Num() >= Capacity ||
            To.ContainsByPredicate([&](const TInstance &I) { return GetSkill(I) == Skill; }))
        {
            return false;
        }
        To.Add(From[Index]);
        From.RemoveAt(Index);
        return true;
    }

    FAutoConsoleCommandWithWorld GPoolPrintSkillsCmd(
        TEXT("wor.Pool.PrintSkills"),
        TEXT("DEBUG: each character's learned spells and abilities in the store (B-316b)."),
        FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
        {
            const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
            const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
            if (!Pool)
            {
                UE_LOG(LogTemp, Warning, TEXT("[Pool] wor.Pool.PrintSkills: no pool subsystem (no PIE world?)."));
                return;
            }
            UE_LOG(LogTemp, Log, TEXT("%s"), *Pool->GetCharacterSkillsString());
        }));
}

bool UPoolSubsystem::BankSkills(FName CharacterKey, const TArray<FSpellInstance> &Spells, const TArray<FAbilityInstance> &Abilities)
{
    if (CharacterKey.IsNone() || CharacterSkills.Contains(CharacterKey))
    {
        return false;
    }
    FPoolSkills &Skills = CharacterSkills.Add(CharacterKey);
    Skills.Spells = Spells;
    Skills.Abilities = Abilities;
    UE_LOG(LogTemp, Log, TEXT("[Pool] %s's skills banked: %d spell(s), %d ability(ies)"), *CharacterKey.ToString(),
           Spells.Num(), Abilities.Num());
    return true;
}

void UPoolSubsystem::SetSkills(FName CharacterKey, const TArray<FSpellInstance> &Spells, const TArray<FAbilityInstance> &Abilities)
{
    FPoolSkills *Skills = CharacterSkills.Find(CharacterKey);
    if (!Skills)
    {
        return;
    }
    Skills->Spells = Spells;
    Skills->Abilities = Abilities;
    OnPoolSkillsChanged.Broadcast(CharacterKey);
}

void UPoolSubsystem::RestoreCharacterSkills(const TMap<FName, FPoolSkills> &Skills)
{
    CharacterSkills = Skills;
    TArray<FName> Keys;
    CharacterSkills.GetKeys(Keys);
    for (const FName Key : Keys)
    {
        OnPoolSkillsChanged.Broadcast(Key);
    }
}

bool UPoolSubsystem::KnowsSpell(FName CharacterKey, const USpellData *Spell) const
{
    const FPoolSkills *Skills = CharacterSkills.Find(CharacterKey);
    return Spell && Skills && Skills->Spells.ContainsByPredicate([Spell](const FSpellInstance &I) { return I.Spell == Spell; });
}

bool UPoolSubsystem::KnowsAbility(FName CharacterKey, const UAbilityData *Ability) const
{
    const FPoolSkills *Skills = CharacterSkills.Find(CharacterKey);
    return Ability && Skills && Skills->Abilities.ContainsByPredicate([Ability](const FAbilityInstance &I) { return I.Ability == Ability; });
}

bool UPoolSubsystem::MoveSpell(FName FromKey, FName ToKey, const USpellData *Spell)
{
    FPoolSkills *From = CharacterSkills.Find(FromKey);
    FPoolSkills *To = CharacterSkills.Find(ToKey);
    if (!From || !To || FromKey == ToKey ||
        !MoveSkillInstance(From->Spells, To->Spells, Spell, InventoryConstants::MAX_LEARNED_SPELLS,
                           [](const FSpellInstance &I) { return I.Spell; }))
    {
        return false;
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Spell %s moved from %s to %s"), *GetNameSafe(Spell), *FromKey.ToString(), *ToKey.ToString());
    OnPoolSkillsChanged.Broadcast(FromKey);
    OnPoolSkillsChanged.Broadcast(ToKey);
    return true;
}

bool UPoolSubsystem::MoveAbility(FName FromKey, FName ToKey, const UAbilityData *Ability)
{
    FPoolSkills *From = CharacterSkills.Find(FromKey);
    FPoolSkills *To = CharacterSkills.Find(ToKey);
    if (!From || !To || FromKey == ToKey ||
        !MoveSkillInstance(From->Abilities, To->Abilities, Ability, InventoryConstants::MAX_LEARNED_ABILITIES,
                           [](const FAbilityInstance &I) { return I.Ability; }))
    {
        return false;
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Ability %s moved from %s to %s"), *GetNameSafe(Ability), *FromKey.ToString(), *ToKey.ToString());
    OnPoolSkillsChanged.Broadcast(FromKey);
    OnPoolSkillsChanged.Broadcast(ToKey);
    return true;
}

int32 UPoolSubsystem::HandOverSkills(FName FromKey, FName ToKey, const TArray<const UObject *> &RunOnly)
{
    FPoolSkills Leaving;
    if (FromKey == ToKey || !CharacterSkills.Contains(FromKey))
    {
        return 0;
    }
    if (!CharacterSkills.Contains(ToKey))
    {
        UE_LOG(LogTemp, Warning, TEXT("[Pool] HandOverSkills: %s has no skills kept yet; %s keeps its own"), *ToKey.ToString(), *FromKey.ToString());
        return 0;
    }
    CharacterSkills.RemoveAndCopyValue(FromKey, Leaving);
    FPoolSkills &To = CharacterSkills[ToKey];
    int32 Moved = 0;
    TArray<FString> Dropped;
    int32 LeftBehind = 0;
    for (const FSpellInstance &Spell : Leaving.Spells)
    {
        if (RunOnly.Contains(Spell.Spell))
        {
            ++LeftBehind;  // Q-S83
            continue;
        }
        const bool bFits = Spell.Spell && To.Spells.Num() < InventoryConstants::MAX_LEARNED_SPELLS &&
                           !To.Spells.ContainsByPredicate([&Spell](const FSpellInstance &I) { return I.Spell == Spell.Spell; });
        if (bFits)
        {
            To.Spells.Add(Spell);
            ++Moved;
        }
        else
        {
            Dropped.Add(GetNameSafe(Spell.Spell));
        }
    }
    for (const FAbilityInstance &Ability : Leaving.Abilities)
    {
        if (RunOnly.Contains(Ability.Ability))
        {
            ++LeftBehind;  // Q-S83
            continue;
        }
        const bool bFits = Ability.Ability && To.Abilities.Num() < InventoryConstants::MAX_LEARNED_ABILITIES &&
                           !To.Abilities.ContainsByPredicate([&Ability](const FAbilityInstance &I) { return I.Ability == Ability.Ability; });
        if (bFits)
        {
            To.Abilities.Add(Ability);
            ++Moved;
        }
        else
        {
            Dropped.Add(GetNameSafe(Ability.Ability));
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] %s's skills go to %s: %d moved, %d run-only kit skill(s) left behind (Q-S83); already known or no room (one copy kept, Q-361c): %s"),
           *FromKey.ToString(), *ToKey.ToString(), Moved, LeftBehind, Dropped.IsEmpty() ? TEXT("none") : *FString::Join(Dropped, TEXT(", ")));
    OnPoolSkillsChanged.Broadcast(FromKey);
    OnPoolSkillsChanged.Broadcast(ToKey);
    return Moved;
}

int32 UPoolSubsystem::HandOverRunLearnedSkills(FName FromKey, FName ToKey, const TArray<const UObject *> &RunOnly)
{
    const FPoolSkills *From = CharacterSkills.Find(FromKey);
    // only a run list that began tells what was learned in the run; without one, all it holds is its asset's own (Q-S83)
    const FPoolSkills *FromHub = RunStartSkills.Find(FromKey);
    FPoolSkills *ToHub = RunStartSkills.Find(ToKey);
    FPoolSkills *To = ToHub ? ToHub : CharacterSkills.Find(ToKey);
    if (FromKey == ToKey || !From || !FromHub || !To)
    {
        return 0;
    }
    TArray<FString> Given;
    TArray<FString> NoRoom;
    for (const FSpellInstance &Spell : From->Spells)
    {
        const auto Same = [&Spell](const FSpellInstance &I) { return I.Spell == Spell.Spell; };
        if (!Spell.Spell || RunOnly.Contains(Spell.Spell) || FromHub->Spells.ContainsByPredicate(Same))
        {
            continue;
        }
        // the instance moves whole, so its tier and progress come along (as HandOverSkills)
        const bool bFits = To->Spells.Num() < InventoryConstants::MAX_LEARNED_SPELLS && !To->Spells.ContainsByPredicate(Same);
        (bFits ? Given : NoRoom).Add(GetNameSafe(Spell.Spell));
        if (bFits)
        {
            To->Spells.Add(Spell);
        }
    }
    for (const FAbilityInstance &Ability : From->Abilities)
    {
        const auto Same = [&Ability](const FAbilityInstance &I) { return I.Ability == Ability.Ability; };
        if (!Ability.Ability || RunOnly.Contains(Ability.Ability) || FromHub->Abilities.ContainsByPredicate(Same))
        {
            continue;
        }
        const bool bFits = To->Abilities.Num() < InventoryConstants::MAX_LEARNED_ABILITIES && !To->Abilities.ContainsByPredicate(Same);
        (bFits ? Given : NoRoom).Add(GetNameSafe(Ability.Ability));
        if (bFits)
        {
            To->Abilities.Add(Ability);
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] %s leaves at the run's end: %d skill(s) learned in the run go to %s's %s list: %s; already known or no room (Q-361c): %s"),
           *FromKey.ToString(), Given.Num(), *ToKey.ToString(), ToHub ? TEXT("hub") : TEXT("own"), Given.IsEmpty() ? TEXT("none") : *FString::Join(Given, TEXT(", ")),
           NoRoom.IsEmpty() ? TEXT("none") : *FString::Join(NoRoom, TEXT(", ")));
    if (!Given.IsEmpty())
    {
        OnPoolSkillsChanged.Broadcast(ToKey);
    }
    return Given.Num();
}

bool UPoolSubsystem::LearnSkillCopy(FName ToKey, const UObject *Skill)
{
    FPoolSkills *To = CharacterSkills.Find(ToKey);
    if (!To)
    {
        return false;
    }
    const bool bLearned = LearnSkillInto(*To, Skill);
    if (bLearned)
    {
        UE_LOG(LogTemp, Log, TEXT("[Pool] %s learns its own copy of %s"), *ToKey.ToString(), *GetNameSafe(Skill));
        OnPoolSkillsChanged.Broadcast(ToKey);
    }
    return bLearned;
}

bool UPoolSubsystem::LearnSkillInto(FPoolSkills &To, const UObject *Skill)
{
    bool bLearned = false;
    if (USpellData *Spell = const_cast<USpellData *>(Cast<USpellData>(Skill)))
    {
        FSpellCollection Learner;
        Learner.LearnedSpells = To.Spells;
        bLearned = To.Spells.Num() < InventoryConstants::MAX_LEARNED_SPELLS && Learner.LearnSpell(Spell);
        if (bLearned)
        {
            To.Spells = Learner.LearnedSpells;
        }
    }
    else if (UAbilityData *Ability = const_cast<UAbilityData *>(Cast<UAbilityData>(Skill)))
    {
        FAbilityCollection Learner;
        Learner.LearnedAbilities = To.Abilities;
        bLearned = To.Abilities.Num() < InventoryConstants::MAX_LEARNED_ABILITIES && Learner.LearnAbility(Ability);
        if (bLearned)
        {
            To.Abilities = Learner.LearnedAbilities;
        }
    }
    return bLearned;
}

bool UPoolSubsystem::BeginRunSkills(FName CharacterKey, const TArray<const UObject *> &Keep, const TArray<const UObject *> &Starting)
{
    FPoolSkills *Skills = CharacterSkills.Find(CharacterKey);
    if (!Skills)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Pool] Run skills: %s was never banked - it keeps what it learns"), *CharacterKey.ToString());
        return false;
    }
    const FPoolSkills &Hub = RunStartSkills.Contains(CharacterKey) ? RunStartSkills[CharacterKey] : RunStartSkills.Add(CharacterKey, *Skills);
    FPoolSkills Run;
    Run.Spells = Hub.Spells.FilterByPredicate([&Keep](const FSpellInstance &I) { return Keep.Contains(I.Spell); });
    Run.Abilities = Hub.Abilities.FilterByPredicate([&Keep](const FAbilityInstance &I) { return Keep.Contains(I.Ability); });
    for (const UObject *Skill : Starting)
    {
        LearnSkillInto(Run, Skill);
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run skills: %s starts the run with %d spell(s), %d ability(ies); %d starting skill(s) (D-224)"),
           *CharacterKey.ToString(), Run.Spells.Num(), Run.Abilities.Num(), Starting.Num());
    *Skills = MoveTemp(Run);
    OnPoolSkillsChanged.Broadcast(CharacterKey);
    return true;
}

int32 UPoolSubsystem::PutBackRunStartSkills()
{
    const TMap<FName, FPoolSkills> Hub = MoveTemp(RunStartSkills);
    RunStartSkills.Reset();
    for (const TPair<FName, FPoolSkills> &Pair : Hub)
    {
        CharacterSkills.Add(Pair.Key, Pair.Value);
    }
    for (const TPair<FName, FPoolSkills> &Pair : Hub)
    {
        OnPoolSkillsChanged.Broadcast(Pair.Key);
    }
    if (Hub.Num() > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[Pool] Run skills: %d hub skill list(s) back (D-224)"), Hub.Num());
    }
    return Hub.Num();
}

FString UPoolSubsystem::GetCharacterSkillsString() const
{
    FString Out = FString::Printf(TEXT("=== Skills per character (%d) ==="), CharacterSkills.Num());
    for (const TPair<FName, FPoolSkills> &Pair : CharacterSkills)
    {
        TArray<FString> Names;
        for (const FSpellInstance &Spell : Pair.Value.Spells)
        {
            Names.Add(GetNameSafe(Spell.Spell));
        }
        for (const FAbilityInstance &Ability : Pair.Value.Abilities)
        {
            Names.Add(GetNameSafe(Ability.Ability));
        }
        Out += FString::Printf(TEXT("\n  %s: %d spell(s), %d ability(ies): %s"), *Pair.Key.ToString(), Pair.Value.Spells.Num(),
                               Pair.Value.Abilities.Num(), *FString::Join(Names, TEXT(", ")));
    }
    for (const TPair<FName, FPoolSkills> &Pair : RunStartSkills)
    {
        Out += FString::Printf(TEXT("\n  %s's hub list, kept aside for the run: %d spell(s), %d ability(ies)"), *Pair.Key.ToString(),
                               Pair.Value.Spells.Num(), Pair.Value.Abilities.Num());
    }
    return Out;
}

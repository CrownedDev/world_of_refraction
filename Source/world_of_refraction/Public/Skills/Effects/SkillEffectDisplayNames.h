
#pragma once

#include "CoreMinimal.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Infusion/ElementColors.h"
#include "WoRGameNames.h"
#include "Skills/Effects/BarCapTriggerResolver.h"

struct FSkillEffectDisplayInfo
{
    FString Name;
    FString Description;
    FLinearColor Color;
};

namespace SkillEffectDisplayNames
{
    inline FString GetDisplayName(ESkillEffectType StatusType, ESpellElement Element)
    {
        switch (StatusType)
        {
        case ESkillEffectType::DOT:
        {
            const FText DoTName = WoRGameNames::GetElementDoTName(Element);
            if (!DoTName.IsEmpty())
            {
                return DoTName.ToString();
            }
            return Element == ESpellElement::Generic ? TEXT("Bleed") // Physical Slash: no element (TODO: Crown, Q-064a3)
                                                     : WoRGameNames::GetSkillEffectTypeName(ESkillEffectType::DOT).ToString();
        }

        case ESkillEffectType::SpeedDebuff:
            switch (Element)
            {
            case ESpellElement::Earth:
                return TEXT("Rooted");
            case ESpellElement::Lightning:
                return TEXT("Paralyzed");
            case ESpellElement::Darkness:
                return TEXT("Withered");
            case ESpellElement::Void:
                return TEXT("Time Crawl");
            default:
                return TEXT("Slowed");
            }

        case ESkillEffectType::DefenseDebuff:
            switch (Element)
            {
            case ESpellElement::Fire:
                return TEXT("Scorched");
            case ESpellElement::Earth:
                return TEXT("Softened");
            case ESpellElement::Darkness:
                return TEXT("Cursed");
            case ESpellElement::Lightning:
                return TEXT("Shattered");
            case ESpellElement::Generic:
                return TEXT("Armor Break");
            default:
                return TEXT("Weakened");
            }

        case ESkillEffectType::SkipTurn:
            switch (Element)
            {
            case ESpellElement::Wind:
                return TEXT("Tripped");
            case ESpellElement::Lightning:
                return TEXT("Stunned");
            case ESpellElement::Generic:
                return TEXT("Staggered");
            default:
                return TEXT("Stunned");
            }

        case ESkillEffectType::EnergyDebuff:
            switch (Element)
            {
            case ESpellElement::Darkness:
                return TEXT("Silenced");
            case ESpellElement::Void:
                return TEXT("Drained");
            case ESpellElement::Light:
                return TEXT("Blinded");
            default:
                return TEXT("Energy Locked");
            }

        case ESkillEffectType::CritDebuff:
        case ESkillEffectType::CritChanceDebuff:
            switch (Element)
            {
            case ESpellElement::Light:
                return TEXT("Dimmed");
            case ESpellElement::Darkness:
                return TEXT("Blinded");
            case ESpellElement::Void:
                return TEXT("Unfocused");
            default:
                return TEXT("Unfocused");
            }

        case ESkillEffectType::RandomDebuff:
            switch (Element)
            {
            case ESpellElement::Void:
                return TEXT("Destabilized");
            case ESpellElement::Reality:
                return TEXT("Warped");
            case ESpellElement::Darkness:
                return TEXT("Confused");
            default:
                return TEXT("Confused");
            }

        case ESkillEffectType::Stun:
            return TEXT("Stunned");
        case ESkillEffectType::HealBlock:
            return TEXT("Heal Blocked");  // D-090
        case ESkillEffectType::RandomSkill:
            return TEXT("Voided");

        case ESkillEffectType::SpellDamageBuff:
            return TEXT("Empowered");
        case ESkillEffectType::SpellDamageDebuff:
            return TEXT("Weakened Magic");
        case ESkillEffectType::SpellSpeedBuff:
            return TEXT("Quickened Casting");
        case ESkillEffectType::SpellSpeedDebuff:
            return TEXT("Slowed Casting");
        case ESkillEffectType::TurnSpeedBuff:
            return TEXT("Hastened");
        case ESkillEffectType::TurnSpeedDebuff:
            return TEXT("Lagging");
        case ESkillEffectType::LuckBuff:
            return TEXT("Fortunate");
        case ESkillEffectType::LuckDebuff:
            return TEXT("Misfortune");
        case ESkillEffectType::ReflexBuff:
            return TEXT("Sharp Reflexes");
        case ESkillEffectType::ReflexDebuff:
            return TEXT("Dulled Reflexes");

        case ESkillEffectType::PushBack:
            return TEXT("Push Back");
        case ESkillEffectType::PullForward:
            return TEXT("Pull Forward");
        case ESkillEffectType::CritDamageDebuff:
            return TEXT("Crit Damage Down");

        case ESkillEffectType::GrantRealityImmunity:
            return TEXT("Reality Immunity");

        default:
            return WoRGameNames::GetSkillEffectTypeName(StatusType).ToString();
        }
    }

    // D-090
    inline FString GetBreakDisplayName(ESkillEffectType StatusType, ESpellElement Element)
    {
        if (Element != ESpellElement::None && BarCapTriggerResolver::ResolveTrigger(Element, EPhysicalDamageType::None, false) == StatusType)
        {
            const FText BreakName = WoRGameNames::GetElementBreakName(Element);
            if (!BreakName.IsEmpty())
            {
                return BreakName.ToString();
            }
        }
        return GetDisplayName(StatusType, Element);
    }

    // D-061
    // OBSOLETE (B-248, DRY audit A8): nothing calls it; remove after Crown's PIE pass of B-248 (a Blueprint check first).
    inline FSkillEffectDisplayInfo GetDisplayInfo(ESkillEffectType StatusType, ESpellElement Element)
    {
        FSkillEffectDisplayInfo Info;
        Info.Name = GetDisplayName(StatusType, Element);

        // D-106
        Info.Color = ElementColors::GetColorForElement(Element);

        switch (StatusType)
        {
        case ESkillEffectType::DOT:
            Info.Description = FString::Printf(TEXT("%s damage each turn"), *Info.Name);
            break;
        case ESkillEffectType::SpeedDebuff:
            Info.Description = TEXT("Reduced action speed");
            break;
        case ESkillEffectType::DefenseDebuff:
            Info.Description = TEXT("Reduced defense");
            break;
        case ESkillEffectType::CritDebuff:
            Info.Description = TEXT("Reduced crit chance");
            break;
        case ESkillEffectType::EnergyDebuff:
            Info.Description = TEXT("Energy generation locked");
            break;
        case ESkillEffectType::SkipTurn:
            Info.Description = TEXT("Cannot act next turn");
            break;
        case ESkillEffectType::RandomDebuff:
            Info.Description = TEXT("Random stat reduction");
            break;
        case ESkillEffectType::BurstDamage:
            Info.Description = TEXT("Burst damage when triggered");
            break;
        default:
            Info.Description = Info.Name;
            break;
        }

        return Info;
    }
}

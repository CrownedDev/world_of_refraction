// D-166

#pragma once

#include "CoreMinimal.h"
#include "UObject/Class.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "EDamageScope.generated.h"

UENUM(BlueprintType)
enum class EDamageScope : uint8
{
	All = 0 UMETA(DisplayName = "All hits"),
	Physical = 1 UMETA(DisplayName = "Physical (attacks and abilities)"),
	Spell = 2 UMETA(DisplayName = "Spells"),
	/** Only hits of the effect's own Element. */
	Element = 3 UMETA(DisplayName = "One element (the effect's Element)")
};

namespace WoRDamageScope
{
	inline bool IsScopedType(ESkillEffectType Type)
	{
		switch (Type)
		{
		case ESkillEffectType::DamageBuff:
		case ESkillEffectType::DamageDebuff:
		case ESkillEffectType::ModifyDamageDealt:
		case ESkillEffectType::RawDamageBuff:
		case ESkillEffectType::RawDamageDebuff:
		case ESkillEffectType::SpellDamageBuff:
		case ESkillEffectType::SpellDamageDebuff:
		case ESkillEffectType::DefenseBuff:
		case ESkillEffectType::DefenseDebuff:
		case ESkillEffectType::ReduceDamageTaken:
		case ESkillEffectType::IncreaseDamageTaken:
			return true;
		default:
			return false;
		}
	}

	inline bool Matches(EDamageScope Scope, ESpellElement EffectElement, ESpellElement HitElement, bool bHitIsSpell)
	{
		switch (Scope)
		{
		case EDamageScope::Physical: return !bHitIsSpell;
		case EDamageScope::Spell: return bHitIsSpell;
		case EDamageScope::Element:
			return EffectElement != ESpellElement::None && EffectElement != ESpellElement::Generic && EffectElement == HitElement;
		default: return true;
		}
	}

	inline FString ToString(EDamageScope Scope, ESpellElement EffectElement)
	{
		switch (Scope)
		{
		case EDamageScope::Physical: return TEXT("Physical");
		case EDamageScope::Spell: return TEXT("Spell");
		case EDamageScope::Element:
			return FString::Printf(TEXT("%s only"), *UEnum::GetDisplayValueAsText(EffectElement).ToString());
		default: return TEXT("All");
		}
	}
}

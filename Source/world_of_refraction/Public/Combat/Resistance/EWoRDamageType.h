// D-037

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "EWoRDamageType.generated.h"

/** Append-only; the nine elements keep ESpellElement's numbers 1-9 for readability. */
UENUM(BlueprintType)
enum class EWoRDamageType : uint8
{
	None = 0 UMETA(ToolTip = "No damage type: pure effects, and the non-elemental resistance bucket"),
	Fire = 1,
	Water = 2,
	Earth = 3,
	Wind = 4,
	Light = 5,
	Darkness = 6,
	Lightning = 7,
	Void = 8,
	Reality = 9,
	Slash = 10 UMETA(ToolTip = "Physical"),
	Pierce = 11 UMETA(ToolTip = "Physical"),
	Impact = 12 UMETA(ToolTip = "Physical"),
	Ice = 13 UMETA(ToolTip = "D-029: keyed Water; no crystal, ring or Caster"),
};

namespace WoRDamageType
{
	inline const TArray<EWoRDamageType> &All()
	{
		static const TArray<EWoRDamageType> Types = {
			EWoRDamageType::None, EWoRDamageType::Fire, EWoRDamageType::Water, EWoRDamageType::Earth,
			EWoRDamageType::Wind, EWoRDamageType::Light, EWoRDamageType::Darkness, EWoRDamageType::Lightning,
			EWoRDamageType::Void, EWoRDamageType::Reality, EWoRDamageType::Slash, EWoRDamageType::Pierce,
			EWoRDamageType::Impact, EWoRDamageType::Ice};
		return Types;
	}

	inline bool IsPhysical(EWoRDamageType Type)
	{
		return Type == EWoRDamageType::Slash || Type == EWoRDamageType::Pierce || Type == EWoRDamageType::Impact;
	}

	// Q-216
	inline EWoRDamageType ElementToDamageType(ESpellElement Element)
	{
		switch (Element)
		{
		case ESpellElement::Fire:      return EWoRDamageType::Fire;
		case ESpellElement::Water:     return EWoRDamageType::Water;
		case ESpellElement::Earth:     return EWoRDamageType::Earth;
		case ESpellElement::Wind:      return EWoRDamageType::Wind;
		case ESpellElement::Light:     return EWoRDamageType::Light;
		case ESpellElement::Darkness:  return EWoRDamageType::Darkness;
		case ESpellElement::Lightning: return EWoRDamageType::Lightning;
		case ESpellElement::Void:      return EWoRDamageType::Void;
		case ESpellElement::Reality:   return EWoRDamageType::Reality;
		case ESpellElement::Generic:
		case ESpellElement::None:
		default:
			return EWoRDamageType::None;
		}
	}

	inline EWoRDamageType PhysicalToDamageType(EPhysicalDamageType PhysicalType)
	{
		switch (PhysicalType)
		{
		case EPhysicalDamageType::Slash:  return EWoRDamageType::Slash;
		case EPhysicalDamageType::Pierce: return EWoRDamageType::Pierce;
		case EPhysicalDamageType::Impact: return EWoRDamageType::Impact;
		case EPhysicalDamageType::None:
		default:
			return EWoRDamageType::None;
		}
	}

	inline EWoRDamageType ToDamageType(ESpellElement Element, EPhysicalDamageType PhysicalType)
	{
		const EWoRDamageType ElementType = ElementToDamageType(Element);
		return ElementType != EWoRDamageType::None ? ElementType : PhysicalToDamageType(PhysicalType);
	}
}

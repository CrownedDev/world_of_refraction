
#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Combat/Resistance/ResistanceColumns.h"

class AActor;

namespace ClassInnateResistanceTable
{

	constexpr float R_STRONG = 15.0f;

	constexpr float R_MED = 10.0f;

	constexpr float R_LIGHT = 5.0f;

	constexpr float RESISTANCE_PERCENT_DIVISOR = 100.0f;

	struct FResistanceRow
	{
		float Fire;
		float Water;
		float Earth;
		float Wind;
		float Light;
		float Darkness;
		float Lightning;
		float Void;
		float Reality;
		float Slash;
		float Pierce;
		float Impact;
		// D-029, Q-145b
		// TODO: tune per profile.
		float Ice = 0.0f;
	};

	inline FResistanceRow GetElementRow(ESpellElement InnateElement)
	{
		switch (InnateElement)
		{
		case ESpellElement::Fire:
			return {  R_STRONG, -R_STRONG,      0.0f, -R_LIGHT,      0.0f,      0.0f,      0.0f,      0.0f, -R_STRONG, 0.0f, 0.0f, 0.0f };
		case ESpellElement::Water:
			return { -R_STRONG,  R_STRONG,      0.0f,      0.0f,      0.0f,      0.0f, -R_STRONG,      0.0f, -R_STRONG, 0.0f, 0.0f, 0.0f };
		case ESpellElement::Earth:
			return {      0.0f, -R_LIGHT,  R_STRONG,      0.0f,      0.0f,      0.0f, -R_STRONG,      0.0f, -R_STRONG, 0.0f, 0.0f, 0.0f };
		case ESpellElement::Wind:
			return {      0.0f,      0.0f, -R_STRONG,  R_STRONG,      0.0f,      0.0f,      0.0f,      0.0f, -R_STRONG, 0.0f, 0.0f, 0.0f };
		case ESpellElement::Light:
			return {      0.0f,      0.0f,      0.0f,      0.0f,  R_STRONG, -R_STRONG,      0.0f,      0.0f, -R_STRONG, 0.0f, 0.0f, 0.0f };
		case ESpellElement::Darkness:
			return {      0.0f,      0.0f,      0.0f,      0.0f, -R_STRONG,  R_STRONG,      0.0f,   -R_MED, -R_STRONG, 0.0f, 0.0f, 0.0f };
		case ESpellElement::Lightning:
			return {      0.0f,  R_STRONG,      0.0f,      0.0f,      0.0f,      0.0f,  R_STRONG,      0.0f, -R_STRONG, 0.0f, 0.0f, 0.0f };
		case ESpellElement::Void:
			return {      0.0f,      0.0f,      0.0f,      0.0f,   -R_MED,   -R_MED,      0.0f,      0.0f,   -R_MED, 0.0f, 0.0f, 0.0f };
		case ESpellElement::Reality:
			return {   R_MED,    R_MED,    R_MED,    R_MED,    R_MED,    R_MED,    R_MED,   -R_MED,      0.0f, 0.0f, 0.0f, 0.0f };
		default:
			return { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		}
	}

	inline FResistanceRow ResolveRow(ECharacterClass Class, ESpellElement InnateElement, bool bIsBrokenDarkness)
	{
		if (bIsBrokenDarkness)
		{
			return { -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_STRONG,      0.0f,      0.0f,      0.0f };
		}
		if (Class == ECharacterClass::Generic)
		{
			return { -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT, -R_LIGHT,  -R_LIGHT,  R_STRONG,  R_STRONG,  R_STRONG };
		}
		if (Class == ECharacterClass::Resonator)
		{
			return {      0.0f,      0.0f,      0.0f,      0.0f,      0.0f,      0.0f,      0.0f,      0.0f,      0.0f, -R_STRONG, -R_STRONG, -R_STRONG };
		}
		return GetElementRow(InnateElement);
	}

	inline float GetElementColumn(const FResistanceRow &Row, ESpellElement IncomingElement)
	{
		return ResistanceColumns::Get(Row, WoRDamageType::ElementToDamageType(IncomingElement));
	}

	inline float GetPhysicalColumn(const FResistanceRow &Row, EPhysicalDamageType PhysicalType)
	{
		return ResistanceColumns::Get(Row, WoRDamageType::PhysicalToDamageType(PhysicalType));
	}

	WORLD_OF_REFRACTION_API float GetClassInnateResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType);

	WORLD_OF_REFRACTION_API float GetClassIceResistance(AActor *Target);
}

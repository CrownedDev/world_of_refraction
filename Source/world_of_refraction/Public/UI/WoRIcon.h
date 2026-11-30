
#pragma once

#include "CoreMinimal.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/ESkillEffectType.h"

enum class EWoRIconKind : uint8
{
	None,
	WeaponType,
	Element,
	EmptySocket,
	Stone,
	Effect,
	// D-229
	Adapter,
	// D-256
	LooseGem
};

struct FWoRIcon
{
	EWoRIconKind Kind = EWoRIconKind::None;
	EWeaponType WeaponType = EWeaponType::Sword;
	ESpellElement Element = ESpellElement::None;
	ESkillEffectType EffectType = ESkillEffectType::None;
	FText Name;
};

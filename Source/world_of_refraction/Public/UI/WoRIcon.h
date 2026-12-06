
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
	LooseGem,
	// S-31c: a ring (adapter) on sale, as a picture of the ring; unset in the table, the adapter's frame
	Ring,
	// S-33i-b: an apparel piece; unset in the table, the empty socket's frame
	Apparel
};

struct FWoRIcon
{
	EWoRIconKind Kind = EWoRIconKind::None;
	EWeaponType WeaponType = EWeaponType::Sword;
	ESpellElement Element = ESpellElement::None;
	ESkillEffectType EffectType = ESkillEffectType::None;
	FText Name;
};

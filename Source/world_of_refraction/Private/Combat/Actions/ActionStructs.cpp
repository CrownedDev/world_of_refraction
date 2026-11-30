
#include "Combat/Actions/ActionStructs.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Combat/Actions/ActionPipsRules.h"

FString FAction::GetActionName() const
{
	switch (ActionType)
	{
	case EActionType::Spell:
		return SpellData ? TEXT("Spell") : TEXT("Unknown Spell");
	case EActionType::Ability:
		if (!SkillData)
			return TEXT("Unknown Ability");
		return SkillData->IsAttack() ? TEXT("Basic Attack") : TEXT("Ability");
	case EActionType::Item:
		return ItemIdentity::GetDisplayName(ItemData);
	case EActionType::Defend:
		return TEXT("Defend");
	case EActionType::SwitchWeapon:
		return TEXT("Switch Weapon");
	case EActionType::Flee:
		return TEXT("Flee");
	case EActionType::EndTurn:
		return TEXT("End Turn");
	default:
		return TEXT("Unknown Action");
	}
}

int32 FAction::GetActionCost() const
{
	if (bIsDeferredFire)
	{
		return 0;
	}
	switch (ActionType)
	{
	case EActionType::Spell:
		return ActionPipsRules::ClampActionCost(SpellData ? SpellData->ActionCost : ActionPipsConstants::ACTION_COST_DEFAULT);  // Q-170j
	case EActionType::Ability:
		return ActionPipsRules::ClampActionCost(SkillData ? SkillData->ActionCost : ActionPipsConstants::ACTION_COST_DEFAULT);  // Q-170j
	case EActionType::Item:
		return ActionPipsRules::ClampActionCost(CrystalEffectTable::GetActionCost(ItemData));  // Q-170j
	case EActionType::Defend:
		return ActionPipsConstants::DEFEND_COST;  // D-282
	default:
		return 0;  // D-282
	}
}

EWoRActionCategory FAction::GetActionCategory() const
{
	if (bIsDeferredFire)
	{
		return EWoRActionCategory::Free;
	}
	switch (ActionType)
	{
	case EActionType::Spell:
	case EActionType::Ability:
		return EWoRActionCategory::Skill;
	case EActionType::Item:
	case EActionType::Flee:
		return EWoRActionCategory::Utility;
	case EActionType::Defend:
		return EWoRActionCategory::Defend;
	default:
		return EWoRActionCategory::Free;
	}
}

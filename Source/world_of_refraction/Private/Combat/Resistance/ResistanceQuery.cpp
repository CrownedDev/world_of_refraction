
#include "Combat/Resistance/ResistanceQuery.h"
#include "GAS/WoRAttributeSets.h"
#include "GAS/WoRAttributeSyncComponent.h"
#include "Combat/Resistance/ClassInnateResistanceTable.h"
#include "Combat/Resistance/ResistanceColumns.h"
#include "Combat/Elements/ElementTable.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "Combat/CombatConstants.h"
#include "Character/CharacterDataComponent.h"
#include "Character/StatLayers.h"
#include "Character/CharacterData.h"
#include "Loadout/LoadoutComponent.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "GameFramework/Actor.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
	USkillEffectManager *EffectManagerFor(const AActor *Target)
	{
		const UWorld *World = Target ? Target->GetWorld() : nullptr;
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return WoRFight::Get<USkillEffectManager>(GI);
	}

	void ToAxes(EWoRDamageType DamageType, ESpellElement &OutElement, EPhysicalDamageType &OutPhysical)
	{
		const FElementRow &Row = ElementTable::For(DamageType);
		OutElement = Row.Element;
		OutPhysical = Row.Physical;
	}

	float GetAlsoResistance(AActor *Target, EWoRDamageType DamageType)
	{
		const EWoRDamageType Also = ElementTable::For(DamageType).AlsoResistedBy;
		return Also != EWoRDamageType::None ? WoRResistance::GetTypeResistance(Target, Also) : 0.0f;
	}

	// Q-216
	bool EffectMatches(const FActiveSkillEffect &Effect, EWoRDamageType DamageType)
	{
		if (Effect.PhysicalType != EPhysicalDamageType::None)
		{
			// D-148
			return WoRDamageType::IsPhysical(DamageType);
		}
		if (Effect.bKeyedIce)
		{
			return DamageType == EWoRDamageType::Ice;
		}
		return WoRDamageType::ElementToDamageType(Effect.Element) == DamageType;
	}

	float EffectTypeResistance(AActor *Target, EWoRDamageType DamageType)
	{
		const USkillEffectManager *EffectMgr = EffectManagerFor(Target);
		if (!EffectMgr)
		{
			return 0.0f;
		}
		float Net = 0.0f;
		for (const FActiveSkillEffect &Effect : EffectMgr->GetEffectsByType(Target, ESkillEffectType::ResistanceBuff))
		{
			if (EffectMatches(Effect, DamageType))
			{
				Net += Effect.GetStackedValue();
			}
		}
		for (const FActiveSkillEffect &Effect : EffectMgr->GetEffectsByType(Target, ESkillEffectType::ResistanceDebuff))
		{
			if (EffectMatches(Effect, DamageType))
			{
				Net -= Effect.GetStackedValue();
			}
		}
		return Net / CombatConstants::STAT_PERCENT_DIVISOR;
	}

	float GearTypeResistance(AActor *Target, EWoRDamageType DamageType, ESpellElement Element, EPhysicalDamageType Physical)
	{
		const ULoadoutComponent *Loadout = Target->FindComponentByClass<ULoadoutComponent>();
		if (!Loadout)
		{
			return 0.0f;
		}
		const FResistanceBonus Gear = Loadout->GetActiveResistanceBonus(Target);
		const float Percent = DamageType == EWoRDamageType::Ice
								  ? ResistanceColumns::Get(Gear, EWoRDamageType::Ice)
								  : ResistanceColumns::Get(Gear, WoRDamageType::ElementToDamageType(Element)) +
										ResistanceColumns::Get(Gear, WoRDamageType::PhysicalToDamageType(Physical));
		return Percent / ClassInnateResistanceTable::RESISTANCE_PERCENT_DIVISOR;
	}
}

namespace WoRResistance
{
	FTypeResistanceSources GetTypeResistanceSources(AActor *Target, EWoRDamageType DamageType)
	{
		FTypeResistanceSources Sources;
		if (!Target)
		{
			return Sources;
		}
		ESpellElement Element;
		EPhysicalDamageType Physical;
		ToAxes(DamageType, Element, Physical);

		Sources.Effect = EffectTypeResistance(Target, DamageType);
		// D-029
		Sources.Class = DamageType == EWoRDamageType::Ice
							? ClassInnateResistanceTable::GetClassIceResistance(Target)
							: ClassInnateResistanceTable::GetClassInnateResistance(Target, Element, Physical);
		Sources.Gear = GearTypeResistance(Target, DamageType, Element, Physical);
		return Sources;
	}

	float GetTypeResistance(AActor *Target, EWoRDamageType DamageType)
	{
		float OnGAS = 0.0f;
		if (UWoRAttributeSyncComponent::ReadComposedOnGAS(Target, UWoRAttributeSet_Resistance::GetTypeAttribute(DamageType), OnGAS))
		{
			return OnGAS;
		}
		return GetTypeResistanceSources(Target, DamageType).Sum();
	}

	float GetElementDamageResistance(AActor *Target, ESpellElement Element)
	{
		return GetHitDamageResistance(Target, FWoRHitKind::FromPair(Element, EPhysicalDamageType::None));
	}

	float GetScopeLineResistance(AActor *Target, bool bHitIsSpell)
	{
		const ULoadoutComponent *Loadout = Target ? Target->FindComponentByClass<ULoadoutComponent>() : nullptr;
		const float Gear = Loadout ? Loadout->GetActiveResistanceBonus(Target).GetScopeLine(bHitIsSpell) /
										 ClassInnateResistanceTable::RESISTANCE_PERCENT_DIVISOR
								   : 0.0f;
		// Q-389
		const float ClassPhysical = bHitIsSpell ? 0.0f
												: ClassInnateResistanceTable::GetClassInnateResistance(Target, ESpellElement::None,
																										 EPhysicalDamageType::Slash);
		return Gear + ClassPhysical;
	}

	float GetHitDamageResistance(AActor *Target, const FWoRHitKind &Hit)
	{
		const EWoRDamageType ElementType = Hit.ElementType();
		if (!Target || ElementType == EWoRDamageType::None)
		{
			return 0.0f;
		}
		return GetTypeResistance(Target, ElementType) + GetAlsoResistance(Target, ElementType);
	}

	float GetHitTypeResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType)
	{
		return GetHitTypeResistance(Target, FWoRHitKind::FromPair(Element, PhysicalType));
	}

	float GetHitTypeResistance(AActor *Target, const FWoRHitKind &Hit)
	{
		const EWoRDamageType ElementType = Hit.ElementType();
		float Resist = GetTypeResistance(Target, ElementType) + GetAlsoResistance(Target, ElementType);
		if (Hit.Physical != EPhysicalDamageType::None)
		{
			Resist += GetTypeResistance(Target, WoRDamageType::PhysicalToDamageType(Hit.Physical));
		}
		return Resist;
	}

	bool GetGeneralStatusResistanceLayers(AActor *Target, FWoRStatLayers &OutLayers)
	{
		const UCharacterDataComponent *TargetComp = Target ? Target->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TargetComp || !TargetComp->CharacterData)
		{
			return false;
		}
		// Never negative: the amplify range comes from the type and bonus layers.
		OutLayers = FWoRStatLayers();
		OutLayers.Min = 0.0f;
		OutLayers.Max = CombatConstants::RESISTANCE_MAX;
		OutLayers.StatBase = TargetComp->GetCrystalResistanceStatCapped();
		if (const ULoadoutComponent *Loadout = Target->FindComponentByClass<ULoadoutComponent>())
		{
			const FEquipmentStatBonus Bonus = Loadout->GetActiveStatBonus(Target);
			OutLayers.GearFactor = 1.0f + Bonus.BonusResistance * CombatConstants::RESISTANCE_PER_POINT;
			OutLayers.StoneFactor = 1.0f + Loadout->GetAttachedStonePercent(ESubStat::Resistance) /
											   CombatConstants::STAT_PERCENT_DIVISOR;
		}
		return true;
	}

	float GetGeneralStatusResistance(AActor *Target)
	{
		float OnGAS = 0.0f;
		if (UWoRAttributeSyncComponent::ReadComposedOnGAS(Target, UWoRAttributeSet_Resistance::GetStatusResistanceAttribute(), OnGAS))
		{
			return OnGAS;
		}
		FWoRStatLayers Layers;
		return GetGeneralStatusResistanceLayers(Target, Layers) ? Layers.Compose() : 0.0f;
	}

	FStatusResistBonusSources GetStatusResistBonusSources(AActor *Target)
	{
		FStatusResistBonusSources Sources;
		if (!Target)
		{
			return Sources;
		}
		if (const USkillEffectManager *EffectMgr = EffectManagerFor(Target))
		{
			Sources.Effect = EffectMgr->GetTotalStatModifier(Target, ESkillEffectType::ModifyStatusResist) /
							 CombatConstants::STAT_PERCENT_DIVISOR;
		}
		if (const UBossPhaseComponent *Boss = Target->FindComponentByClass<UBossPhaseComponent>())
		{
			Sources.Boss = Boss->GetStatusResistanceBonus();
		}
		return Sources;
	}

	float GetStatusResistBonus(AActor *Target)
	{
		float OnGAS = 0.0f;
		if (UWoRAttributeSyncComponent::ReadComposedOnGAS(Target, UWoRAttributeSet_Resistance::GetStatusResistBonusAttribute(), OnGAS))
		{
			return OnGAS;
		}
		return GetStatusResistBonusSources(Target).Sum();
	}

	float GetTotalStatusResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType)
	{
		return GetTotalStatusResistance(Target, FWoRHitKind::FromPair(Element, PhysicalType));
	}

	float GetTotalStatusResistance(AActor *Target, const FWoRHitKind &Hit)
	{
		const UCharacterDataComponent *TargetComp = Target ? Target->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TargetComp || !TargetComp->CharacterData)
		{
			return 0.0f;
		}
		const float Total = GetGeneralStatusResistance(Target) + GetHitTypeResistance(Target, Hit) +
							GetStatusResistBonus(Target);
		return FMath::Clamp(Total, CombatConstants::RESISTANCE_MIN, CombatConstants::RESISTANCE_MAX);
	}
}

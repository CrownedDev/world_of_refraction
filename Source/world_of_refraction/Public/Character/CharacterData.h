// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Infusion/EInfusionMode.h"
#include "Character/ECharacterClass.h"
#include "Character/ECharacterOrigin.h"
#include "Character/StatConstants.h"
#include "Inventory/ItemTier.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Combat/Resistance/ClassInnateResistanceTable.h"
#include "Combat/Actions/EActionType.h"
#include "Combat/Camera/BossFraming.h"
#include "Trial/EnemyKit.h"
#include "Character/Outfit/OutfitPieceData.h"
#include <Combat/CombatConstants.h>

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "CharacterData.generated.h"

class USpellData;
class UEvolutionItemData;
class UInventoryData;
class UCosmeticsData;
class UAnimMontage;

/**
 * Describes what a character loses/gains from evolution
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FEvolutionCostResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	bool bCanEvolve = true;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FString CostDescription;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FString GainDescription;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<FString> Warnings;
};

// S-74 (Crown: not huge, at most about 1.5x our characters)
namespace EnemySizeRules
{
	constexpr float MIN_SCALE = 1.0f;
	constexpr float MAX_SCALE = 1.5f;

	inline float ClampScale(float Scale) { return FMath::Clamp(Scale, MIN_SCALE, MAX_SCALE); }
}

/** Read-only Details-panel mirror of a character's resolved class / innate-element resistance row. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FResistanceProfileDisplay
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Fire = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Water = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Earth = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Wind = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Light = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances",
			  meta = (ToolTip = "Incoming Broken Darkness attacks alias to this Darkness column."))
	float Darkness = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Lightning = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Void = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Reality = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Slash = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Pierce = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Impact = 0.0f;

	/** Ice resistance, which also resists Water hits (Q-145b). (D-029) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resistances")
	float Ice = 0.0f;
};

/**
 * Character Data Asset - Contains all character stats, abilities, and visual data
 * Stats split between Initial (DNA) and World (progression) for clear tracking
 */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UCharacterData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FString Name = TEXT("Unnamed Character");

	/** Character class - determines combat style and equipment options */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	ECharacterClass CharacterClass = ECharacterClass::Caster;

	/** Innate element - only for Casters (locked at creation) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
			  meta = (EditCondition = "CharacterClass == ECharacterClass::Caster", EditConditionHides))
	ESpellElement InnateElement = ESpellElement::Generic;

	/** Character-created ("born") Broken Darkness. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
			  meta = (EditCondition = "InnateElement == ESpellElement::Darkness"))
	bool bBrokenDarknessInnate = false;

	/** How an innate-infused action splits its charge bonus (innate uses the character's own element, so its mode lives here). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
	EInfusionMode InfusionMode = EInfusionMode::Balanced;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
	FString Description = TEXT("Character description...");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	UTexture2D *Portrait = nullptr;

	/** S-22: played once when the character falls in a fight (in place), then DownedIdleMontage holds the pose; both stop on a revive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Downed")
	TSoftObjectPtr<UAnimMontage> DownedEnterMontage;

	/** S-22: plays after the enter montage, again each time it ends, while the character is down. Empty: the enter montage holds its last frame. A fallen character never plays its stance idle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Downed")
	TSoftObjectPtr<UAnimMontage> DownedIdleMontage;

	/** S-27: a light hit taken from in front (in place). Also the fallback for any other side or a heavy hit left empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Hit Reaction")
	TSoftObjectPtr<UAnimMontage> HitLightFrontMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Hit Reaction")
	TSoftObjectPtr<UAnimMontage> HitLightBackMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Hit Reaction")
	TSoftObjectPtr<UAnimMontage> HitLightLeftMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Hit Reaction")
	TSoftObjectPtr<UAnimMontage> HitLightRightMontage;

	/** S-27: a crit or a big hit (HitReaction::HEAVY_SHARE_OF_MAX_HP): a short knockback, in place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Hit Reaction")
	TSoftObjectPtr<UAnimMontage> HitHeavyMontage;

	/** What this character IS, not who is driving it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Origin")
	ECharacterOrigin Origin = ECharacterOrigin::Enemy;

	/** The character's inventory asset. References the items they own and the
	 *  saved loadout configurations they can switch between. Sole source of
	 *  truth for runtime loadout population. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	UInventoryData *Inventory = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|World Bonuses",
			  meta = (ClampMin = "0", ClampMax = "7"))
	int32 WorldMindLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|World Bonuses",
			  meta = (ClampMin = "0", ClampMax = "7"))
	int32 WorldBodyLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|World Bonuses",
			  meta = (ClampMin = "0", ClampMax = "7"))
	int32 WorldSpiritLevel = 0;

	// D-080
	int32 GetAuthoredSpellDiscount() const;

	// ==================== INITIAL SUB-STATS (CHARACTER DNA) ====================
	// ==================== MIND SUB-STATS (4) ====================
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Mind", meta = (ClampMin = "0"))
	int32 Efficiency = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Mind", meta = (ClampMin = "0"))
	int32 SpellDamage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Mind", meta = (ClampMin = "0"))
	int32 CritDamage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Mind", meta = (ClampMin = "0"))
	int32 SpellSpeed = 0;

	// ==================== BODY SUB-STATS (5) ====================
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Body", meta = (ClampMin = "0"))
	int32 Defense = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Body", meta = (ClampMin = "0"))
	int32 ActionSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Body", meta = (ClampMin = "0"))
	int32 RawDamage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Body", meta = (ClampMin = "0"))
	int32 MaxHealth = 0;

	/** As an enemy, max HP x the tier power of this tier (F x1.0 .. S x4.8), on top of rank, zone and difficulty. (Q-224d) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	EItemTier EnemyTier = EItemTier::F_Tier;

	/** As an enemy, how high the turn-view camera sits against it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	EEnemyCameraHeight EnemyCameraHeight = EEnemyCameraHeight::ByRank;

	/** As an enemy, its size against our characters, set at spawn (S-74): 1 is ours, at most 1.5 (EnemySizeRules). Read through GetEnemyScale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "1.0", ClampMax = "1.5", UIMin = "1.0", UIMax = "1.5"))
	float EnemyScale = EnemySizeRules::MIN_SCALE;

	float GetEnemyScale() const { return EnemySizeRules::ClampScale(EnemyScale); }

	/** As an enemy, what it always has and the limits on what it takes from the trial's pool (unset = any; skills 3). Not read by a fight until the roll (stage 4). (D-225) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Kit")
	FEnemyKit EnemyKit;

	/** Widens the real-time defense input window (more Reflex = more lead-in time to land a parry/dodge). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Body", meta = (ClampMin = "0"))
	int32 Reflex = 0;

	// ==================== SPIRIT SUB-STATS (5) ====================
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Spirit", meta = (ClampMin = "0"))
	int32 MaxEnergy = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Spirit", meta = (ClampMin = "0"))
	int32 Resistance = 0;

	/** OBSOLETE (B-170h): Turn Speed is retired with action pips (B-170g, Q-170h): read only by the speed timeline at
	 *  wor.Turns.ActionPips 0; validation warns when it is set. Kept so saved assets load. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Spirit", meta = (ClampMin = "0", DisplayName = "Turn Speed (retired)"))
	int32 TurnSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Spirit", meta = (ClampMin = "0"))
	int32 Luck = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sub-Stats|Spirit", meta = (ClampMin = "0"))
	int32 StatusMultiplier = 0;

	/** Visual/animation data (defense montages, stances, item-use montages,
	 *  infusion VFX, weather variant). Sole source of truth — read sites query
	 *  this asset directly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cosmetics")
	UCosmeticsData *Cosmetics = nullptr;

	/** S-5: worn when the character spawns (V's suit on every mob, a hub NPC's clothes). Empty wears nothing.
	 *  Not worn by a player-origin character: its look is the player's form and outfit (WoRPlayerState, WoRSpiritLook). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cosmetics")
	FOutfitSet Outfit;

	bool WearsOutfitAtSpawn() const { return !IsPlayerOrigin() && !Outfit.IsEmpty(); }

	/** Authored as a player-side character (party member, or a ghost built from a
	 *  player run). Says nothing about who is driving it right now — for that, ask
	 *  the pawn: Pawn->IsPlayerControlled(). */
	UFUNCTION(BlueprintPure, Category = "Character|Origin")
	bool IsPlayerOrigin() const { return Origin == ECharacterOrigin::Player; }

	UFUNCTION(BlueprintPure, Category = "Character|Class")
	bool IsGeneric() const { return CharacterClass == ECharacterClass::Generic; }

	UFUNCTION(BlueprintPure, Category = "Character|Class")
	bool IsCaster() const { return CharacterClass == ECharacterClass::Caster; }

	UFUNCTION(BlueprintPure, Category = "Character|Class")
	bool IsResonator() const { return CharacterClass == ECharacterClass::Resonator; }

	/** OBSOLETE (B-097, D-027; delete in the sweep after the Blueprint check): a class gate nothing in C++ reads. A class
	 *  is made by its slots: ask the loadout (FCombatCapabilities) what it offers. Kept, unchanged, only in case a
	 *  Blueprint still calls it (the deprecation warning names it). */
	UFUNCTION(BlueprintPure, Category = "Character|Class", meta = (DeprecatedFunction, DeprecationMessage = "D-027: no class gate; spells come from the slots (B-097)."))
	bool CanUseSpells() const { return CharacterClass != ECharacterClass::Generic; }

	/** OBSOLETE (B-097, D-027; delete in the sweep after the Blueprint check): as CanUseSpells; any class with a weapon
	 *  gets that weapon's abilities. */
	UFUNCTION(BlueprintPure, Category = "Character|Class", meta = (DeprecatedFunction, DeprecationMessage = "D-027: no class gate; any weapon gives its abilities (B-097)."))
	bool CanUseAbilities() const { return CharacterClass == ECharacterClass::Generic; }

	UFUNCTION(BlueprintPure, Category = "Character|Class")
	bool HasInnateElement() const { return CharacterClass == ECharacterClass::Caster; }

	UFUNCTION(BlueprintPure, Category = "Character|Class")
	bool UsesRings() const { return CharacterClass == ECharacterClass::Resonator; }

	UFUNCTION(BlueprintPure, Category = "Character|Class")
	bool CanDualWield() const { return CharacterClass == ECharacterClass::Generic; }

	/** Get element - Caster returns InnateElement, others return Generic */
	UFUNCTION(BlueprintPure, Category = "Character|Class")
	ESpellElement GetElement() const
	{
		return IsCaster() ? InnateElement : ESpellElement::Generic;
	}

	/** The Reality Refractor (a Caster whose innate element is Reality). Class-gated like GetElement, so a non-Caster's hidden, stale InnateElement never counts. */
	UFUNCTION(BlueprintPure, Category = "Character|Class")
	bool IsRealityRefractor() const { return GetElement() == ESpellElement::Reality; }

	/** Read-only Details-panel mirror of the resolved profile row. */
	UPROPERTY(VisibleAnywhere, Transient, Category = "Resistances",
			  meta = (ToolTip = "Innate class/element resistance profile (percent, +resist / -weak). Design-time view: a live Broken Darkness transform resolves the BD row at runtime."))
	FResistanceProfileDisplay ResistanceProfile;

	/** Resistance fraction (+resist / -weak) to an incoming attack ELEMENT.
	 *  Incoming BrokenDarkness aliases to the Darkness column. */
	UFUNCTION(BlueprintPure, Category = "Resistances")
	float GetElementResistance(ESpellElement IncomingElement) const
	{
		const ClassInnateResistanceTable::FResistanceRow Row =
			ClassInnateResistanceTable::ResolveRow(CharacterClass, GetElement(), bBrokenDarknessInnate);
		return ClassInnateResistanceTable::GetElementColumn(Row, IncomingElement) / ClassInnateResistanceTable::RESISTANCE_PERCENT_DIVISOR;
	}

	/** Resistance fraction (+resist / -weak) to an incoming PHYSICAL type.
	 *  None contributes 0. */
	UFUNCTION(BlueprintPure, Category = "Resistances")
	float GetPhysicalResistance(EPhysicalDamageType PhysicalType) const
	{
		const ClassInnateResistanceTable::FResistanceRow Row =
			ClassInnateResistanceTable::ResolveRow(CharacterClass, GetElement(), bBrokenDarknessInnate);
		return ClassInnateResistanceTable::GetPhysicalColumn(Row, PhysicalType) / ClassInnateResistanceTable::RESISTANCE_PERCENT_DIVISOR;
	}

	// D-123

	/** The most sub-stat points this asset may be authored with; the same at every pillar level (D-123, Q-330). */
	UFUNCTION(BlueprintPure, Category = "Stats|Pool")
	int32 GetSubStatBudget() const { return StatConstants::MAX_AUTHORED_SUBSTAT_POINTS; }

	/** True when the authored sub-stats fit GetSubStatBudget. */
	UFUNCTION(BlueprintPure, Category = "Stats|Validation")
	bool IsWithinSubStatBudget() const { return GetTotalSpent() <= GetSubStatBudget(); }

	/** OBSOLETE (B-330, D-123; delete in the D-124 sweep) as a sub-stat pool: the level-scaled budget
	 *  (30 + 3 per pillar level). Still live as the enemy CALIBER (CombatOrchestrator's WSP per kill,
	 *  UEncounterData's strongest member); the sweep gives the caliber its own read before deleting this. */
	UFUNCTION(BlueprintPure, Category = "Stats|Pool")
	int32 GetTotalPool() const
	{
		return StatConstants::INITIAL_STAT_BUDGET +
			   ((WorldMindLevel + WorldBodyLevel + WorldSpiritLevel) * StatConstants::POINTS_PER_WORLD_STAT_LEVEL);
	}

	UFUNCTION(BlueprintPure, Category = "Stats|Pool")
	int32 GetTotalSpent() const
	{
		return Efficiency + SpellDamage + CritDamage + SpellSpeed +
			   Defense + ActionSpeed + RawDamage + MaxHealth + Reflex +
			   MaxEnergy + Resistance + TurnSpeed + Luck + StatusMultiplier;
	}

	/** OBSOLETE (B-330, D-123; delete in the D-124 sweep): points left in the retired level-scaled pool. */
	UFUNCTION(BlueprintPure, Category = "Stats|Pool")
	int32 GetPointsRemaining() const { return GetTotalPool() - GetTotalSpent(); }

	/** OBSOLETE (B-330, D-123; delete in the D-124 sweep): replaced by IsWithinSubStatBudget. */
	UFUNCTION(BlueprintPure, Category = "Stats|Validation")
	bool IsValidDistribution() const { return GetTotalSpent() <= GetTotalPool(); }

	// ----- MIND (4 stats) -----
	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Mind|Total")
	int32 GetTotalEfficiency() const { return Efficiency; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Mind|Total")
	int32 GetTotalSpellDamage() const { return SpellDamage; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Mind|Total")
	int32 GetTotalCritDamage() const { return CritDamage; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Mind|Total")
	int32 GetTotalSpellSpeed() const { return SpellSpeed; }

	// ----- BODY (4 stats) -----
	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Body|Total")
	int32 GetTotalDefense() const { return Defense; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Body|Total")
	int32 GetTotalActionSpeed() const { return ActionSpeed; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Body|Total")
	int32 GetTotalRawDamage() const { return RawDamage; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Body|Total")
	int32 GetTotalMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Body|Total")
	int32 GetTotalReflex() const { return Reflex; }

	// ----- SPIRIT (4 stats) -----
	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Spirit|Total")
	int32 GetTotalMaxEnergy() const { return MaxEnergy; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Spirit|Total")
	int32 GetTotalResistance() const { return Resistance; }

	// OBSOLETE (B-170h): retired with action pips (B-170g); see TurnSpeed.
	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Spirit|Total")
	int32 GetTotalTurnSpeed() const { return TurnSpeed; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Spirit|Total")
	int32 GetTotalLuck() const { return Luck; }

	UFUNCTION(BlueprintPure, Category = "Sub-Stats|Spirit|Total")
	int32 GetTotalStatusMultiplier() const { return StatusMultiplier; }

	UFUNCTION(BlueprintPure, Category = "Stats|Base")
	int32 GetBaseMind() const
	{
		return GetTotalEfficiency() + GetTotalSpellDamage() + GetTotalCritDamage() + GetTotalSpellSpeed();
	}

	UFUNCTION(BlueprintPure, Category = "Stats|Base")
	int32 GetBaseBody() const
	{
		return GetTotalDefense() + GetTotalActionSpeed() + GetTotalRawDamage() + GetTotalMaxHealth() + GetTotalReflex();
	}

	UFUNCTION(BlueprintPure, Category = "Stats|Base")
	int32 GetBaseSpirit() const
	{
		return GetTotalMaxEnergy() + GetTotalResistance() + GetTotalTurnSpeed() + GetTotalLuck() + GetTotalStatusMultiplier();
	}

	float GetEffectiveMindForLevel(int32 WorldMindLvl) const
	{
		return 1.0f + WorldMindLvl * CombatConstants::WORLD_MIND_SCALING_BONUS;
	}

	float GetEffectiveBodyForLevel(int32 WorldBodyLvl) const
	{
		return 1.0f + WorldBodyLvl * CombatConstants::WORLD_BODY_SCALING_BONUS;
	}

	float GetEffectiveSpiritForLevel(int32 WorldSpiritLvl) const
	{
		return 1.0f + WorldSpiritLvl * CombatConstants::WORLD_SPIRIT_SCALING_BONUS;
	}

	UFUNCTION(BlueprintPure, Category = "Stats|Effective")
	float GetEffectiveMind() const
	{
		return GetEffectiveMindForLevel(WorldMindLevel);
	}

	UFUNCTION(BlueprintPure, Category = "Stats|Effective")
	float GetEffectiveBody() const
	{
		return GetEffectiveBodyForLevel(WorldBodyLevel);
	}

	UFUNCTION(BlueprintPure, Category = "Stats|Effective")
	float GetEffectiveSpirit() const
	{
		return GetEffectiveSpiritForLevel(WorldSpiritLevel);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Mind")
	float CalculateEfficiencyMultiplier() const
	{
		float EffectiveMind = GetEffectiveMind();
		int32 TotalPoints = GetTotalEfficiency();
		return FMath::Clamp(
			1.0f - (EffectiveMind * TotalPoints * CombatConstants::EFFICIENCY_PER_POINT),
			1.0f - CombatConstants::EFFICIENCY_MAX,
			1.0f);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Mind")
	float CalculateEfficiencyRingBreakReduction() const
	{
		if (CharacterClass != ECharacterClass::Resonator)
			return 0.0f;

		float EffectiveMind = GetEffectiveMind();
		int32 TotalPoints = GetTotalEfficiency();
		return FMath::Clamp(
			EffectiveMind * TotalPoints * CombatConstants::EFFICIENCY_RING_BREAK_PER_POINT,
			0.0f,
			CombatConstants::EFFICIENCY_RING_BREAK_MAX);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Spirit")
	float CalculateStatusMultiplier() const
	{
		float EffectiveSpirit = GetEffectiveSpirit();
		int32 TotalPoints = GetTotalStatusMultiplier();
		return FMath::Min(1.0f + (EffectiveSpirit * TotalPoints * CombatConstants::STATUS_MULTIPLIER_PER_POINT), CombatConstants::STAT_MULT_CAP);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Mind")
	float CalculateSpellDamage() const
	{
		float EffectiveMind = GetEffectiveMind();
		int32 TotalPoints = GetTotalSpellDamage();
		return FMath::Min(1.0f + (EffectiveMind * TotalPoints * CombatConstants::SPELL_DAMAGE_PER_POINT), CombatConstants::STAT_MULT_CAP);
	}

	// Display-only crit-DAMAGE multiplier (asset-intrinsic; the live value is UDamageCalculator::GetCritDamageMultiplier).
	UFUNCTION(BlueprintPure, Category = "Combat|Mind")
	float CalculateCritDamage() const
	{
		float EffectiveMind = GetEffectiveMind();
		int32 TotalPoints = GetTotalCritDamage();
		return FMath::Min(
			CombatConstants::CRIT_DMG_BASE + (EffectiveMind * TotalPoints * CombatConstants::CRIT_DAMAGE_PER_POINT),
			CombatConstants::CRIT_DAMAGE_STAT_CAP);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Mind")
	float CalculateSpellSpeed() const
	{
		float EffectiveMind = GetEffectiveMind();
		int32 TotalPoints = GetTotalSpellSpeed();
		return FMath::Min(CombatConstants::SPELL_SPEED_BASE + (EffectiveMind * TotalPoints * CombatConstants::SPELL_SPEED_PER_POINT), CombatConstants::STAT_MULT_CAP);
	}

	// Fraction of incoming damage removed by Defense, in [0, 0.5]. Cluster 4 converted Defense
	// from flat-int subtraction to a capped % (DEFENSE_PER_POINT re-derived in cluster 1 to hit
	// UNIVERSAL_STAT_CAP at max). Gear adds OUTSIDE this clamp (deferred).
	// TODO: rename to CalculateDefenseReduction in a Blueprint-aware pass (UFUNCTION — .uasset
	// graphs may reference it by name; a rename needs a FunctionRedirect).
	UFUNCTION(BlueprintPure, Category = "Combat|Body")
	float CalculateFlatDefense() const
	{
		float EffectiveBody = GetEffectiveBody();
		int32 TotalPoints = GetTotalDefense();
		return FMath::Min(EffectiveBody * TotalPoints * CombatConstants::DEFENSE_PER_POINT, CombatConstants::UNIVERSAL_STAT_CAP);
	}

	// CalculateActionSpeed (the x400 approach-movement variant) was RETIRED — the ApproachData movement gate it fed was removed in the W3/PhaseRunner rework (warp is montage-driven now, see CombatOrchestrator).
	UFUNCTION(BlueprintPure, Category = "Combat|Body")
	float CalculateAnimationSpeed() const
	{
		float EffectiveBody = GetEffectiveBody();
		int32 TotalPoints = GetTotalActionSpeed();
		return FMath::Min(CombatConstants::ANIMATION_SPEED_BASE + (EffectiveBody * TotalPoints * CombatConstants::ANIMATION_SPEED_PER_POINT), CombatConstants::STAT_MULT_CAP);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Body")
	float CalculateReflexWindowBonus() const
	{
		float EffectiveBody = GetEffectiveBody();
		int32 TotalPoints = GetTotalReflex();
		return FMath::Min(EffectiveBody * TotalPoints * CombatConstants::REFLEX_WINDOW_PER_POINT, CombatConstants::WINDOW_CAP_SECONDS);
	}

	/** ATTACKER side of the defense-window duel: how many SECONDS this character's speed shaves off a defender's input window. */
	UFUNCTION(BlueprintPure, Category = "Combat|Body")
	float CalculateSpeedWindowPenalty(EActionType AttackType) const
	{
		const bool bSpell = (AttackType == EActionType::Spell);
		const float EffectivePillar = bSpell ? GetEffectiveMind() : GetEffectiveBody();
		const int32 SpeedPts = bSpell ? GetTotalSpellSpeed() : GetTotalActionSpeed();
		const float Penalty = EffectivePillar * SpeedPts * CombatConstants::WINDOW_PER_SPEED_POINT;
		return FMath::Min(Penalty, CombatConstants::WINDOW_CAP_SECONDS);
	}

	// OBSOLETE (B-170h): the speed timeline's formula, read only at wor.Turns.ActionPips 0 (B-170g).
	float CalculateTurnSpeedWithSpirit(float SpiritValue) const
	{
		return FMath::Min(CombatConstants::TURN_SPEED_BASE + (SpiritValue * GetTotalTurnSpeed() * CombatConstants::TURN_SPEED_PER_POINT), CombatConstants::TURN_SPEED_CAP);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Spirit")
	float CalculateTurnSpeed() const
	{
		return CalculateTurnSpeedWithSpirit(GetEffectiveSpirit());
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Spirit")
	float CalculateLuck() const
	{
		float EffectiveSpirit = GetEffectiveSpirit();
		int32 TotalPoints = GetTotalLuck();
		return FMath::Clamp(
			EffectiveSpirit * TotalPoints * CombatConstants::LUCK_PER_POINT,
			0.0f,
			CombatConstants::UNIVERSAL_STAT_CAP);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Helpers")
	int32 CalculateMaxHealth() const
	{
		return CalculateMaxHealthForLevel(WorldBodyLevel);
	}

	/** S-25: at a world Body level other than the asset's (a run's), as the fight's stat portion counts it. */
	int32 CalculateMaxHealthForLevel(int32 WorldBodyLvl) const
	{
		return FMath::RoundToInt(FMath::Min(CombatConstants::MAX_HEALTH_BASE + (GetEffectiveBodyForLevel(WorldBodyLvl) * GetTotalMaxHealth() * CombatConstants::MAX_HEALTH_PER_POINT), CombatConstants::MAX_HEALTH_CAP));
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Helpers")
	int32 CalculateMaxEnergy() const
	{
		return CalculateMaxEnergyForLevel(WorldSpiritLevel);
	}

	int32 CalculateMaxEnergyForLevel(int32 WorldSpiritLvl) const
	{
		return FMath::RoundToInt(FMath::Min(CombatConstants::MAX_ENERGY_BASE + (GetEffectiveSpiritForLevel(WorldSpiritLvl) * GetTotalMaxEnergy() * CombatConstants::MAX_ENERGY_PER_POINT), CombatConstants::MAX_ENERGY_CAP));
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Helpers")
	float CalculateRawDamage() const
	{
		float EffectiveBody = GetEffectiveBody();
		int32 TotalPoints = GetTotalRawDamage();
		return FMath::Min(1.0f + (EffectiveBody * TotalPoints * CombatConstants::RAW_DAMAGE_PER_POINT), CombatConstants::STAT_MULT_CAP);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Spirit")
	int32 CalculateStatusMultiplierFlat() const
	{
		float EffectiveSpirit = GetEffectiveSpirit();
		int32 TotalPoints = GetTotalStatusMultiplier();
		return FMath::RoundToInt(EffectiveSpirit * TotalPoints);
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Spirit")
	float CalculateResistance() const
	{
		float EffectiveSpirit = GetEffectiveSpirit();
		int32 TotalPoints = GetTotalResistance();
		return FMath::Clamp(
			EffectiveSpirit * TotalPoints * CombatConstants::RESISTANCE_PER_POINT,
			0.0f,
			CombatConstants::UNIVERSAL_STAT_CAP);
	}

	virtual void PostInitProperties() override;
	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent &PropertyChangedEvent) override;
#endif

	/** Logs UCharacterDataDebug::GetCharacterStatsString. */
	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintCharacterData();

	/** Logs EnemyKitRules::GetEnemyKitString (the always-has list, the limits, problems against the class). */
	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintEnemyKit() const;

private:
	void RefreshResistanceProfileDisplay();
};
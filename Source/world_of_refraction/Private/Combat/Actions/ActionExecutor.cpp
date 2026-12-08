// Copyright Epic Games, Inc. All Rights Reserved.

#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Actions/SpellImpactPlan.h"
#include "Combat/Actions/ApproachWarp.h"
#include "Combat/CombatPresentationComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "GAS/WoRTurnEffectTracker.h"
#include "GAS/WoRCombatEvents.h"
#include "GAS/WoRActionCosts.h"
#include "GAS/Abilities/WoRSkillAbilities.h"
#include "Tags/WoRGameplayTags.h"
#include "ActionExecutorInternal.h"
#include "MotionWarpingComponent.h"
#include "WoRLog.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "AI/AIDecisionManager.h"
#include "Skills/Definitions/ElementHelpers.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/SkillConditions.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/EffectIdentity.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/ESpellSource.h"
#include "Combat/CombatConstants.h"
#include "Combat/CombatOrchestrator.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "Kismet/GameplayStatics.h"
#include "Infusion/InfusionConstants.h"
#include "Inventory/ItemExecutor.h"
#include "Equipment/Crystals/CrystalManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Weapons/WeaponPower.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/GuardRules.h"
#include "Combat/Defense/LuckDodge.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Infusion/HybridSpellColors.h"
#include "Combat/Projectile/SkillProjectile.h"
#include "NiagaraFunctionLibrary.h"
#include "Combat/Presentation/ImpactVisuals.h"
#include "Combat/Presentation/CastVisuals.h"
#include "NiagaraSystem.h" // B-394: TSoftObjectPtr from the loose MuzzleVFX pointer
#include "NiagaraComponent.h"
#include "Infusion/EInfusionSourceOption.h"
#include "Equipment/Rings/RingData.h"
#include "Infusion/InfusionVFXComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Inventory/InventoryComponent.h" // ResolveSpellTier/ResolveAbilityTier (spell-instance ii-c)
#include "Equipment/FEquipmentStatBonus.h"
#include "Combat/Damage/TierGapConstants.h"
#include "Combat/Damage/TierPowerConstants.h"
#include "Debug/Combat/TierGapDamageDebug.h"

#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Combat/CombatAnimInstance.h"
#include "Combat/CombatNotify.h"
#include "Animation/AnimMontage.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Combat/TurnManager.h"
#include "Combat/Mechanics/RealityBoost.h"
#include "Skills/Definitions/SupportSkillRules.h"
#include "GameFramework/Character.h"
#include "Combat/CombatControl.h"
#include "Combat/Tuning/CombatTuningData.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	/** B-291: a skill with no montage resolves its impacts / cast at once, defended (the balance simulator turns it on).
	 *  S-80: off, it resolves after MONTAGELESS_RESOLVE_SECONDS with a defense cue, as a montage's impact would; it no
	 *  longer waits for the 8s failsafe and lands undefended. */
	TAutoConsoleVariable<bool> CVarCombatInstantImpacts(
		TEXT("wor.Combat.InstantImpacts"),
		false,
		TEXT("1 = a skill with no montage lands each impact (or releases its spell) at once, through the same defense ")
		TEXT("code as a montage. 0 = the same after a short stand-in swing, with a defense cue (S-80)."));

	/** S-80: a montage-less skill's stand-in swing, so a guard can be timed against it. TODO: tune (Crown). */
	constexpr float MONTAGELESS_RESOLVE_SECONDS = 1.0f;
	/** A remaining impact's share of its slice when the window closed without a successful defense. */
	constexpr float FULL_DAMAGE_SHARE = 1.0f;
}

class UCharacterDataComponent;
class UCharacterData;
class USkillEffectManager;
class USpellData;
class UAbilityData;
class UEvolutionItemData;

// Montage-carrying skill for EITHER async action type: Spell reads SpellData, Ability reads
// SkillData (USpellData derives from USkillDataBase). ResolveActionSkill covers only the
// Ability branch, so the montage-presence test needs its own resolver.
static const USkillDataBase *ResolveActionMontageSource(const FAction &Action)
{
	if (Action.ActionType == EActionType::Spell)
	{
		return Action.SpellData;
	}
	return Action.SkillData;
}

// True when the action will actually play a montage. PlaySkillAnimation / PlaySpellAnimation
// early-return on a null clip WITHOUT unbinding, so binding the montage-end delegate for a
// clipless skill strands bWaitingForAnimationEnd true until the TimeoutDuration failsafe.
static bool ActionPlaysMontage(const FAction &Action)
{
	// B-067: only SkillMontage starts the chain (both play paths early-return without it), so a
	// skill with just a Ritual or Return montage plays nothing here and must not bind the wait.
	const USkillDataBase *Skill = ResolveActionMontageSource(Action);
	return Skill && Skill->SkillMontage;
}

void UActionExecutor::Initialize(FSubsystemCollectionBase &Collection)
{
	// B-336: DefenseSystem first, so the bind below finds it whatever the creation order.
	Collection.InitializeDependency(UDefenseSystem::StaticClass());
	Super::Initialize(Collection);
	BindDefenseSystemEvents();

	UE_LOG(LogTemp, Log, TEXT("[ActionExecutor] Initialized"));
}

void UActionExecutor::Deinitialize()
{
	SkillEffectManagerRef = nullptr;
	UnbindDefenseSystemEvents();
	CancelAsyncAction(); // Clean up any pending action
	EndFallenHomeDash(); // S-40: no move back runs on after the fight

	Super::Deinitialize();
}

// ========================================
// INFUSION MULTIPLIERS (Static)
// ========================================

float UActionExecutor::GetSpellInfusionSizeMultiplier(int32 InfusionLevel)
{
	switch (InfusionLevel)
	{
	case 1:
		return InfusionConstants::SPELL_L1_SIZE_MULT; // Level 1: 50% size increase
	case 2:
		return InfusionConstants::SPELL_L2_SIZE_MULT; // Level 2: 100% size increase
	default:
		return 1.0f; // No infusion
	}
}

float UActionExecutor::GetSpellInfusionCostMultiplier(int32 InfusionLevel)
{
	switch (InfusionLevel)
	{
	case 1:
		return InfusionConstants::SPELL_L1_ENERGY_MULT; // Level 1: x1.5 (+50%)
	case 2:
		return InfusionConstants::SPELL_L2_ENERGY_MULT; // Level 2: x2.0 (+100%)
	default:
		return 1.0f; // No infusion
	}
}

// ========================================
// VALIDATION
// ========================================

FActionValidationResult UActionExecutor::ValidateAction(AActor *Actor, const FAction &InAction) const
{
	const FAction Action = SupportSkillRules::WithoutWeaponBuffOrDebuffInfusion(InAction); // B-620 (D-275): ignored, so never refused for it
	if (!Actor)
	{
		return FActionValidationResult(false, TEXT("Invalid actor"));
	}

	if (!Action.IsValid())
	{
		return FActionValidationResult(false, TEXT("Invalid action data"));
	}

	// D8 8c rev: a deferred fire is a committed last act — stun/silence gained
	// after arming cannot stop it. Target validation below still applies: a
	// ritual with no valid targets fizzles.
	if (!Action.bIsDeferredFire)
	{
		if (!CanActorAct(Actor))
		{
			const ULoadoutComponent *Loadout = GetLoadoutComponent(Actor);
			if (!IsActionAllowedWhileStunned(Action, Loadout ? Loadout->GetCurrentAttack() : nullptr))
			{
				return FActionValidationResult(false, TEXT("Stunned: only Attack or Defend"));
			}
		}

		// Silenced no longer blocks spells: it seals part of the EP, checked with the energy cost below (D-038).
	}

	// Check targets
	if (Action.RequiresTarget() && Action.Targets.Num() == 0)
	{
		return FActionValidationResult(false, TEXT("No targets selected"));
	}

	// Validate targets are alive. Deferred fires bypass the strict
	// any-target-dead rejection: FilterValidTargets in the execution path
	// drops the dead and fires on survivors; zero survivors → fizzle there
	// (single-target ritual whose target died → fizzles, as designed).
	if (!Action.bIsDeferredFire)
	{
		for (AActor *Target : Action.Targets)
		{
			// D-253: the dead can be targeted by one thing, a Sapphire on a dead ally (the revive).
			if (!IsTargetAlive(Target) && !IsReviveOfDeadAlly(Actor, Action.ActionType, Action.ItemData, Target))
			{
				return FActionValidationResult(false, TEXT("Target is dead"));
			}
		}
	}

	// Infusion consistency: Level > 0 requires a real source.
	// None means "no infusion at all" — incompatible with Level > 0.
	// Use Raw for HP-cost infusion without an element.
	const int32 ChargeLevel = Action.GetChargeLevel();
	if (ChargeLevel > 0 && Action.SelectedSource == EInfusionSourceOption::None)
	{
		return FActionValidationResult(
			false,
			TEXT("Infusion level set but no source selected (use Raw for elementless infusion)"));
	}

	// Calculate energy cost
	int32 EnergyCost = CalculateActionEnergyCost(Actor, Action);

	// Energy check against spendable EP: CurrentEP (the unified spend pool for Broken Darkness and
	// regenerating EP alike) minus what Silenced seals (D-038).
	UCharacterDataComponent *CharComp = GetCharacterDataComponent(Actor);
	if (CharComp && GetSpendableEP(Actor) < EnergyCost)
	{
		return FActionValidationResult(false, TEXT("Not enough energy"), EnergyCost);
	}

	// B-429: an item the member's pouch can't supply is refused here, before the orchestrator pays the action cost and
	// notes the skill used (ExecuteItem refuses it again later, too late for both).
	if (Action.ActionType == EActionType::Item)
	{
		const ULoadoutComponent *ItemLoadout = GetLoadoutComponent(Actor);
		if (ItemLoadout && ItemLoadout->UsesPouchItems() && !ItemLoadout->CanUseCarriedItem(Action.ItemData))
		{
			return FActionValidationResult(false, TEXT("Item not in the pouch"));
		}
	}

	// Class / source gates (requirements never refuse, D-041)
	UCharacterData *CharData = GetCharacterData(Actor);
	if (CharData)
	{
		switch (Action.ActionType)
		{
		case EActionType::Spell:
			// Requirements never refuse a skill: an overreach is usable but weaker (requirement-gap
			// scaling) and feeds Broken Darkness strain (D-041).
			// Element gate (Caster-only): Reality and BrokenDarkness sources unlock
			// any-spell access per locked design. Generic and Resonator have no
			// element gate.
			if (Action.SpellData && CharData->CharacterClass == ECharacterClass::Caster)
			{
				// Source-side: Reality / BrokenDarkness infusion sources unlock any element.
				const ESpellElement SourceElement =
					GetElementForSourceOption(Actor, Action.SelectedSource);
				const bool bAnyElement = ElementHelpers::IsAnySpellSource(SourceElement);

				// Character-side capability — innate match for normal Casters,
				// Darkness + absorbed elements for Broken Darkness, plus any
				// element channelled by an equipped crystal. Shared with
				// LoadoutComponent::GetValidationErrors via the same helper.
				const bool bElementCastable = UBrokenDarknessManager::IsElementCastable(
					Actor, CharComp, GetBrokenDarknessManager(Actor), Action.SpellData->Element);

				if (!bAnyElement && !bElementCastable)
				{
					return FActionValidationResult(false, TEXT("Element restricted"));
				}
			}

			// D-083: a spell whose source's crystal broke can't be cast (a broken ring keeps its
			// F-tier spells). The menu shows the same reason; this catches the AI and other paths.
			if (Action.SpellData)
			{
				if (const ULoadoutComponent *SpellLoadout = GetLoadoutComponent(Actor))
				{
					const FText BrokenReason = SpellLoadout->GetBrokenSourceReason(Action.SpellData);
					if (!BrokenReason.IsEmpty())
					{
						return FActionValidationResult(false, BrokenReason.ToString());
					}
					// S-59 (Q-S59)
					const FText OverBudgetReason = SpellLoadout->GetOverBudgetReason(Action.SpellData);
					if (!OverBudgetReason.IsEmpty())
					{
						return FActionValidationResult(false, OverBudgetReason.ToString());
					}
				}
			}

			// 6-5-f: enforce the spell-source binding. An infused spell's SelectedSource must be one
			// its origin allows (GetAllowedInfusionSourcesForSpell — the single source of truth shared
			// with the AI and the UI source cache). Spells are origin-bound; abilities are NOT, so this
			// lives in the Spell case only. Uninfused spells (L0) skip it; the None-source-at-L>0 case is
			// the separate consistency check above. A non-infusable spell (empty allowed set) infused at
			// L>0 is correctly rejected here.
			if (Action.SpellData &&
				Action.GetChargeLevel() > 0 &&
				Action.SelectedSource != EInfusionSourceOption::None)
			{
				const TArray<EInfusionSourceOption> AllowedSources =
					GetAllowedInfusionSourcesForSpell(Actor, Action.SpellData);
				if (!AllowedSources.Contains(Action.SelectedSource))
				{
					return FActionValidationResult(false,
						TEXT("Infusion source not allowed for this spell's origin"));
				}
			}
			break;

		case EActionType::Ability:
			// Requirements never refuse (D-041; see the Spell case).
			// D-083: no elemental ability through a source that isn't on offer (a broken weapon
			// crystal). The UI and AI already filter these; this covers every other path.
			if (Action.IsAbilityInfused() && !GetAvailableInfusionSources(Actor).Contains(Action.SelectedSource))
			{
				return FActionValidationResult(false, TEXT("Infusion source not available"));
			}
			break;

		default:
			break;
		}
	}

	return FActionValidationResult(true, TEXT(""), EnergyCost);
}

bool UActionExecutor::CanActorAct(AActor *Actor) const
{
	USkillEffectManager *StatusManager = GetSkillEffectManager();
	if (StatusManager && StatusManager->IsStunned(Actor))
	{
		return false;
	}
	return true;
}

bool UActionExecutor::IsActionAllowedWhileStunned(const FAction &Action, const USkillDataBase *CurrentAttack)
{
	if (Action.ActionType == EActionType::Defend)
	{
		return true;
	}
	// Basic attacks dispatch as Ability (attack/ability merge); only the active weapon's own
	// attack counts, not any attack-flagged skill. D-023 A: a plain swing only, no infusion charge.
	return Action.ActionType == EActionType::Ability && Action.SkillData &&
		   Action.SkillData->IsAttack() && Action.SkillData == CurrentAttack &&
		   !Action.IsAbilityInfused();
}

int32 UActionExecutor::GetSpendableEP(AActor *Actor) const
{
	if (USkillEffectManager *StatusManager = GetSkillEffectManager())
	{
		return StatusManager->GetSpendableEP(Actor);
	}
	const UCharacterDataComponent *Comp = GetCharacterDataComponent(Actor);
	return Comp ? Comp->CurrentEP : 0;
}

// OBSOLETE (B-148): Silenced seals EP instead of blocking spells (D-038), so nothing blocks a cast
// here any more; true keeps any Blueprint still bound to it from greying spells out. Nothing in
// C++ calls it; remove once PIE confirms no Blueprint binds it.
bool UActionExecutor::CanActorCastSpells(AActor *Actor) const
{
	return true;
}


// ========================================
// TIER-GAP RESOLUTION (D9)
// ========================================

EItemTier UActionExecutor::ResolveActionTier(AActor *Actor, const FAction &Action) const
{
	// Spell: the spell's own tier. Ability/attack: its own authored tier. The one action tier for
	// tier-gap damage and crystal wear alike (B-245, Q-245).
	if (Action.ActionType == EActionType::Spell && Action.SpellData)
	{
		return UInventoryComponent::ResolveSpellTier(Actor, Action.SpellData);
	}

	// Ability/attack: read the action's OWN authored tier (merged ability/attack
	// SkillData), so it can gap against the weapon channel. Falls back to the
	// weapon tier only if the skill can't resolve (safety).
	if (const USkillDataBase *Skill = ResolveActionSkill(Action))
	{
		return UInventoryComponent::ResolveAbilityTier(Actor, Skill);
	}

	// Instance tier from the active weapon's inventory entry (leveling-correct).
	if (const FWeaponInventoryEntry *WeaponEntry = ResolveActiveWeaponEntry(Actor))
	{
		return WeaponEntry->Tier;
	}
	// No entry resolved → keep the base asset-tier fallback so nothing regresses.
	if (ULoadoutComponent *LC = GetLoadoutComponent(Actor))
	{
		if (UWeaponData *Weapon = LC->GetActiveWeapon())
		{
			return Weapon->Tier;
		}
	}
	return EItemTier::F_Tier;
}

TOptional<EItemTier> UActionExecutor::ResolveChannelTier(AActor *Actor, const FAction &Action) const
{
	// Attack/Ability channel through the active weapon.
	if (Action.ActionType != EActionType::Spell)
	{
		// Instance tier from the active weapon's inventory entry (leveling-correct).
		if (const FWeaponInventoryEntry *WeaponEntry = ResolveActiveWeaponEntry(Actor))
		{
			return WeaponEntry->Tier;
		}
		// No entry resolved → keep the base asset-tier fallback so nothing regresses.
		if (ULoadoutComponent *LC = GetLoadoutComponent(Actor))
		{
			if (UWeaponData *Weapon = LC->GetActiveWeapon())
			{
				return Weapon->Tier;
			}
		}
		return TOptional<EItemTier>(); // unarmed — no channel
	}

	switch (Action.SpellSource)
	{
	case ESpellSource::Innate:
	// TODO: Item channel tier when spell items get tier data (consumption itself
	// is still unimplemented — see ProcessPostCastBySource).
	case ESpellSource::Item:
		return TOptional<EItemTier>();

	case ESpellSource::Evolution:
	{
		// Primary-slot evolution: same attachment read as the ApplyCommitCosts
		// evolution block.
		ULoadoutComponent *LC = GetLoadoutComponent(Actor);
		const FWeaponLoadoutEntry *ActiveWeaponLoadout = LC ? LC->GetActiveWeaponLoadout() : nullptr;
		if (ActiveWeaponLoadout &&
			ActiveWeaponLoadout->WeaponEntry.AttachedItem.IsEvolution() &&
			ActiveWeaponLoadout->WeaponEntry.AttachedItem.Evolution.Item)
		{
			return ActiveWeaponLoadout->WeaponEntry.AttachedItem.Evolution.Tier;
		}
		return TOptional<EItemTier>();
	}

	case ESpellSource::RingCrystal:
	case ESpellSource::WeaponCrystal:
	{
		ULoadoutComponent *LC = GetLoadoutComponent(Actor);
		FRuntimeAttachedItem *Attachment = LC ? LC->FindSpellCatalystAttachment(Action.SpellData) : nullptr; // B-516: by the entry
		if (!Attachment || Attachment->IsEmpty())
		{
			return TOptional<EItemTier>();
		}

		// Fusion channels through the GEM half — same keying as the wear path.
		// Broken is intentionally NOT excluded: crystals break at turn end, so
		// the channel is intact for the cast being assembled.
		// D-224 (AssetOverhaulPlan §4, §4.1): the channel is the piece's built tier, its own tier and the socket's
		// averaged. No spell source in the socket = no channel, as before.
		const TOptional<EItemTier> SocketTier = CrystalEffectTable::GetSocketSkillTier(*Attachment);
		if (!SocketTier.IsSet())
		{
			return TOptional<EItemTier>();
		}
		const TOptional<EItemTier> BuiltTier = LC->GetBuiltTierOfSocket(Attachment);
		return BuiltTier.IsSet() ? BuiltTier : SocketTier;
	}
	}

	return TOptional<EItemTier>();
}

float UActionExecutor::GetTierGapDamageMultiplier(AActor *Actor, const FAction &Action) const
{
	// Non-logging on purpose — the AI calls this once per candidate action while
	// scoring. Execution-path logging lives in ResolveTierGapMultiplier.
	const TOptional<EItemTier> ChannelTier = ResolveChannelTier(Actor, Action);
	if (!ChannelTier.IsSet())
	{
		return TierGapDamage::MATCHED_TIER;
	}
	return TierGapDamage::GetTierGapDamageMultiplier(
		ResolveActionTier(Actor, Action), ChannelTier.GetValue());
}

TOptional<EItemTier> UActionExecutor::ResolveElementalChannelTier(AActor *Actor, const FAction &Action) const
{
	if (Action.ActionType != EActionType::Spell)
	{
		if (const FWeaponInventoryEntry *WeaponEntry = ResolveActiveWeaponEntry(Actor))
		{
			return CrystalEffectTable::GetBuiltTier(WeaponEntry->Tier, WeaponEntry->AttachedItem);
		}
	}
	return ResolveChannelTier(Actor, Action);
}

float UActionExecutor::GetElementalTierGapDamageMultiplier(AActor *Actor, const FAction &Action) const
{
	const TOptional<EItemTier> ChannelTier = ResolveElementalChannelTier(Actor, Action);
	if (!ChannelTier.IsSet())
	{
		return TierGapDamage::MATCHED_TIER;
	}
	return TierGapDamage::GetTierGapDamageMultiplier(ResolveActionTier(Actor, Action), ChannelTier.GetValue());
}

float UActionExecutor::GetTierGapCostMultiplier(AActor *Actor, const FAction &Action) const
{
	// Cost-side reciprocal of the damage gap — its OWN ladder (TierGapConstants
	// COST_*), not the damage multipliers. Non-logging, same as the damage accessor.
	const TOptional<EItemTier> ChannelTier = ResolveChannelTier(Actor, Action);
	if (!ChannelTier.IsSet())
	{
		return TierGapDamage::MATCHED_COST;
	}
	return TierGapDamage::GetTierGapCostMultiplier(
		ResolveActionTier(Actor, Action), ChannelTier.GetValue());
}

float UActionExecutor::ResolveTierGapMultiplier(AActor *Actor, const FAction &Action, const FString &ActionName) const
{
	// The APPLIED value comes from the shared accessor — the same one the AI
	// preview uses — so real damage and AI estimates cannot diverge. The tiers
	// are re-resolved below only to format the log line.
	const float Multiplier = GetTierGapDamageMultiplier(Actor, Action);

	const EItemTier ActionTier = ResolveActionTier(Actor, Action);
	const TOptional<EItemTier> ChannelTier = ResolveChannelTier(Actor, Action);
	if (!ChannelTier.IsSet())
	{
		UE_LOG(LogWoRCombat, Verbose,
			   TEXT("[TierGap] %s action=%s channel=NONE -> mult=1.00 (no channel, no scaling)"),
			   *ActionName, *TierHelpers::GetTierName(ActionTier));
	}
	else
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[TierGap] %s %s (applied)"),
			   *ActionName,
			   *UTierGapDamageDebug::GetMultiplierString(ActionTier, ChannelTier.GetValue()));
	}

	return Multiplier;
}

namespace
{
	/** The live run world levels (B-217): the character component's, else the asset's. */
	FWorldPillarLevels GetLiveWorldLevels(AActor *Actor, const UCharacterData &Character)
	{
		const UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		return CharComp ? FWorldPillarLevels::FromComponent(*CharComp) : FWorldPillarLevels::FromAsset(Character);
	}
}

namespace
{
	FAutoConsoleCommandWithWorld GPrintWeaponPowerCmd(
		TEXT("wor.Weapon.Print"),
		TEXT("DEBUG (B-220): every combatant's active weapon: Power, grades, requirement factor and weapon part."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
		{
			const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
			const UActionExecutor *Executor = WoRFight::Get<UActionExecutor>(GI);
			if (!Executor)
			{
				return;
			}
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->FindComponentByClass<ULoadoutComponent>())
				{
					UE_LOG(LogWoRCombat, Log, TEXT("[WeaponPower] %s"), *Executor->GetWeaponPartString(*It));
				}
			}
		}));
}

float UActionExecutor::GetSkillRequirementFactor(AActor *Actor, const USkillDataBase *Skill) const
{
	const UCharacterData *UserData = GetCharacterData(Actor);
	if (!Skill || !UserData)
	{
		return WeaponRequirement::WEAPON_REQ_FACTOR_MAX;
	}
	return Skill->Requirements.GetRequirementFactor(GetLiveWorldLevels(Actor, *UserData));
}

float UActionExecutor::GetWeaponRequirementFactor(AActor *Actor, const FAction &Action) const
{
	if (Action.ActionType == EActionType::Spell)
	{
		return WeaponRequirement::WEAPON_REQ_FACTOR_MAX;
	}
	const ULoadoutComponent *LC = GetLoadoutComponent(Actor);
	const UWeaponData *Weapon = LC ? LC->GetActiveWeapon() : nullptr;
	const UCharacterData *UserData = GetCharacterData(Actor);
	if (!Weapon || !UserData)
	{
		return WeaponRequirement::WEAPON_REQ_FACTOR_MAX;
	}
	return Weapon->Requirements.GetWeaponRequirementFactor(GetLiveWorldLevels(Actor, *UserData));
}

int32 UActionExecutor::GetActionAmp(AActor *Actor, ESpellElement ResolvedElement, bool bIsSpell) const
{
	const ULoadoutComponent *Loadout = GetLoadoutComponent(Actor);
	return Loadout ? Loadout->GetActiveStatBonus(Actor).Amp.GetTotalFor(ResolvedElement, bIsSpell) : 0;
}

float UActionExecutor::GetWeaponPart(AActor *Actor, const FAction &Action) const
{
	if (Action.ActionType == EActionType::Spell)
	{
		return 0.0f;
	}
	const ULoadoutComponent *LC = GetLoadoutComponent(Actor);
	const UWeaponData *Weapon = LC ? LC->GetActiveWeapon() : nullptr;
	const UCharacterData *UserData = GetCharacterData(Actor);
	const TOptional<EItemTier> InstanceTier = ResolveChannelTier(Actor, Action);
	if (!Weapon || !UserData || !InstanceTier.IsSet())
	{
		return 0.0f;
	}
	return WoRWeaponPower::GetWeaponPart(*Weapon, InstanceTier.GetValue(), GetLiveWorldLevels(Actor, *UserData),
										 GetWeaponRequirementFactor(Actor, Action));
}

FString UActionExecutor::GetWaitString(AActor *Actor) const
{
	const UCombatAnimInstance *Anim = GetCombatAnimInstance(Actor);
	const UAnimMontage *Playing = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
	return FString::Printf(TEXT("phase %d, leg %s, arming ritual %d, waiting on animation end %d, defences resolved %d, completion fired %d; anim %s, playing %s at %.2f s"),
						   static_cast<int32>(MontagePhase), *GetNameSafe(CurrentChainMontage), bArmingRitual, bWaitingForAnimationEnd,
						   bAllDefensesResolved, bAsyncCompletionFired, Anim ? TEXT("yes") : TEXT("none"), *GetNameSafe(Playing),
						   Anim && Playing ? Anim->Montage_GetPosition(Playing) : 0.0f);
}

FString UActionExecutor::GetWeaponPartString(AActor *Actor) const
{
	const ULoadoutComponent *LC = GetLoadoutComponent(Actor);
	const UWeaponData *Weapon = LC ? LC->GetActiveWeapon() : nullptr;
	const UCharacterData *UserData = GetCharacterData(Actor);
	if (!Weapon || !UserData)
	{
		return FString::Printf(TEXT("%s: no active weapon"), *GetNameSafe(Actor));
	}
	FAction Attack;
	Attack.ActionType = EActionType::Ability;
	const TOptional<EItemTier> InstanceTier = ResolveChannelTier(Actor, Attack);
	return FString::Printf(TEXT("%s: %s\n%s"), *GetNameSafe(Actor), *Weapon->GetName(),
						   *WoRWeaponPower::GetWeaponPartString(*Weapon, InstanceTier.Get(Weapon->Tier), GetLiveWorldLevels(Actor, *UserData),
																GetWeaponRequirementFactor(Actor, Attack)));
}

FActionDamagePreview UActionExecutor::PreviewActionDamage(AActor *User, const FAction &Action,
														   const FActionStatModifiers &ActionMods, bool bLog) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(WoR_PreviewActionDamage); // B-266: Insights marker (PerfAudit_2026-10-28.md)
	FActionDamagePreview Preview;
	const bool bIsSpell = Action.ActionType == EActionType::Spell;
	const USkillDataBase *Skill = bIsSpell ? Action.SpellData : ResolveActionSkill(Action);
	UCharacterData *UserData = GetCharacterData(User);
	if (!Skill || !UserData)
	{
		return Preview;
	}

	const bool bIsInfused = Action.SelectedSource != EInfusionSourceOption::None;
	if (bIsSpell)
	{
		// Stage c: spells scale the skill BaseDamage (SpellDamage/Mind/element scaling still runs at
		// ApplyHit, ActionType=Spell).
		Preview.BaseDamage = Action.SpellData->CalculateDamage(UserData, ActionMods);
		Preview.Element = GetActionHitElement(User, Action); // the cost reads the same element (B-593)
		// 3a safety net: a still-Generic result means the resolver could not bind a source (e.g. a
		// Generic-innate Caster routing through Innate — a data misconfiguration). Never let Generic
		// ("inherit") reach the damage/colour/resistance pipeline.
		if (Preview.Element == ESpellElement::Generic)
		{
			if (bLog)
			{
				UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] Spell %s resolved to Generic (unbound source) — using None"),
					   *Skill->Name);
			}
			Preview.Element = ESpellElement::None;
		}
	}
	else
	{
		// Element-infusion damage penalty was removed per the locked cost matrix, so bIsInfused no
		// longer changes the base. An infused ability deals its selected source's element (D-007:
		// a Generic + fire crystal deals Fire); uninfused, Raw or an unbound source stay Physical (None).
		Preview.BaseDamage = Skill->CalculateDamage(UserData, bIsInfused);
		Preview.Element = bIsInfused ? GetElementForSourceOption(User, Action.SelectedSource) : ESpellElement::None;
		if (Preview.Element == ESpellElement::Generic)
		{
			if (bLog)
			{
				UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] Ability %s infused through an unbound source (Generic) — using None"),
					   *Skill->Name);
			}
			Preview.Element = ESpellElement::None;
		}
	}

	// B-382 (Q-164b A): Amp adds flat to the base, once per action, so every multiplier after it scales it.
	// Only a damaging action takes it (a 0-damage buff or heal spell stays 0).
	// B-064a (the deckbuilder's Ice reach: Amp is exact): an Ice spell takes no Water Amp line; All and Spell still count.
	const bool bDealsIce = GetActionDealtTypeOverride(Action, Preview.Element) == EWoRDamageType::Ice; // B-593: an Ice infusion too
	const ESpellElement AmpElement = bDealsIce ? ESpellElement::None : Preview.Element;
	Preview.AmpBonus = Preview.BaseDamage > 0 ? GetActionAmp(User, AmpElement, bIsSpell) : 0;
	if (bLog && Preview.AmpBonus != 0)
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[Amp] %s: %d + Amp %d (%s)"), *Skill->Name, Preview.BaseDamage, Preview.AmpBonus,
			   *UEnum::GetDisplayValueAsText(Preview.Element).ToString());
	}

	// 6-3-3: per-mode, stat-scaled charge damage (L0 x1.0), resolved from the action's infusion source.
	const int32 InfusionLevel = bIsSpell ? Action.SpellInfusionLevel : Action.AbilityInfusionLevel;
	const EInfusionMode Mode = ResolveInfusionMode(Action.SelectedSource, User);
	Preview.ChargeMultiplier = GetChargeDamageMultiplier(InfusionLevel, Mode, bIsSpell, GetCharacterDataComponent(User));
	// A negative Amp total never takes the base below zero.
	const int32 ChargeBase = FMath::Max(0, Preview.BaseDamage + Preview.AmpBonus);
	int32 Damage = FMath::RoundToInt(ChargeBase * Preview.ChargeMultiplier);

	// Tier-gap (B2) then tier-power (the skill's OWN tier, F=x1.0 floor); all commutative.
	const float TierGap = bLog ? ResolveTierGapMultiplier(User, Action, Skill->Name) : GetTierGapDamageMultiplier(User, Action);
	// D-224 (AssetOverhaulPlan §4.1): an infused attack or ability splits: the uninfused part on the weapon's own
	// gap, the infusion's share above x1 on the built tier's gap. Equal gaps keep the one-number path.
	const float ElementalGap = bIsSpell ? TierGap : GetElementalTierGapDamageMultiplier(User, Action);
	if (!bIsSpell && Preview.Element != ESpellElement::None && Preview.ChargeMultiplier > 1.0f && ElementalGap != TierGap)
	{
		Damage = FMath::RoundToInt(ChargeBase * TierGap + ChargeBase * (Preview.ChargeMultiplier - 1.0f) * ElementalGap);
		if (bLog)
		{
			UE_LOG(LogWoRCombat, Verbose, TEXT("[TierGap] %s split: physical x%.2f, elemental share x%.2f"), *Skill->Name, TierGap,
				   ElementalGap);
		}
	}
	else
	{
		Damage = FMath::RoundToInt(Damage * TierGap);
	}
	// D-224 (S3 default, §5.3): the own-tier power reads the player's copy (ResolveActionTier), as the gap does.
	Damage = FMath::RoundToInt(Damage * TierPowerScaling::GetTierPowerMultiplier(ResolveActionTier(User, Action)));
	// B-326 (D-119): an unmet skill requirement cuts the skill part by the one flat factor (the skill still works).
	const float SkillRequirementFactor = GetSkillRequirementFactor(User, Skill);
	Damage = FMath::RoundToInt(Damage * SkillRequirementFactor);
	if (bLog && WeaponRequirement::IsUnmetFactor(SkillRequirementFactor))
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[Requirement] %s: requirement unmet, skill part x%.2f, no scaling"), *Skill->Name,
			   SkillRequirementFactor);
	}

	// B-220 (D-101, BaselineNumbers.md "Decided"): the weapon part adds to the skill part; the requirement factor
	// (D-082) cuts the weapon part only. A weapon with Power 0 adds nothing and its requirement cuts nothing.
	Preview.WeaponRequirementFactor = GetWeaponRequirementFactor(User, Action);
	const float WeaponPart = GetWeaponPart(User, Action);
	Damage += FMath::RoundToInt(WeaponPart);
	if (bLog && WeaponPart > 0.0f)
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[WeaponPower] %s: weapon part %.1f (requirement x%.2f)"), *Skill->Name, WeaponPart,
			   Preview.WeaponRequirementFactor);
	}

	Preview.FinalDamage = Damage;
	Preview.HitCount = Skill->HitCount;
	return Preview;
}

// ========================================
// DEFERRED ACTIVATION (D8)
// ========================================

int32 UActionExecutor::GetActionActivationDelay(AActor *Actor, const FAction &Action) const
{
	const USkillDataBase *Skill = nullptr;
	switch (Action.ActionType)
	{
	case EActionType::Spell:
		Skill = Action.SpellData;
		break;
	case EActionType::Ability:
		// Cluster 3: covers attacks (folded into Ability) — reads the merged pointer, populated at
		// construction. (The old weapon-default re-resolution is gone: SkillData is set up front.)
		Skill = ResolveActionSkill(Action);
		break;
	default:
		break;
	}
	return Skill ? Skill->ActivationDelay : 0;
}

bool UActionExecutor::TryArmDeferredActivation(AActor *Actor, const FAction &Action, FOnActionComplete &OnComplete)
{
	const int32 Delay = GetActionActivationDelay(Actor, Action);
	if (Delay <= 0 || Action.bIsDeferredFire)
	{
		// Regression guard: zero-delay actions and fire-time resubmissions
		// never enter the deferral path.
		return false;
	}

	// Freeze the intent: the action's SkillData is resolved at construction (basic attacks pull the
	// active weapon's attack there), so the armed copy already carries what will fire — a weapon switch
	// during the delay can't change it. (Cluster 3: the old null-AttackData re-resolution is gone.)
	FAction ArmedAction = Action;

	// Arming consumes this turn's action and pays FULL costs now; the skill
	// executes at fire time (8c) cost-free (bIsDeferredFire skips both paths).
	const int32 EnergyCost = CalculateActionEnergyCost(Actor, ArmedAction);
	if (!PayActionEnergy(Actor, ArmedAction, EnergyCost))
	{
		FActionResult FailResult;
		FailResult.Executor = Actor;
		FailResult.ActionType = Action.ActionType;
		FailResult.bSuccess = false;
		FailResult.ErrorMessage = TEXT("Failed to spend energy (arm)");
		if (OnComplete.IsBound())
		{
			OnComplete.Execute(FailResult);
		}
		return true;
	}

	// ApplyCommitCosts stashes deferred infusion HP on the execution context —
	// give it a minimal one, then settle the HP immediately: the arm IS the
	// commit, no finalize is coming for this action.
	FActionExecutionContext ArmContext;
	ArmContext.Action = ArmedAction;
	ArmContext.Executor = Actor;
	ArmContext.bInProgress = true;
	// B-624: the arming cast's VFX takes the element the ritual will strike with (its locked infusion; a spell's own).
	const ESpellElement RitualElement = PreviewActionDamage(Actor, ArmedAction, FActionStatModifiers()).Element;
	ArmContext.PartialResult.AttackElement = RitualElement;
	CurrentExecutionContext = ArmContext;
	ApplyCommitCosts(Actor, ArmedAction);
	ApplyPendingInfusionHPCost(Actor);

	OnActionStarted.Broadcast(Actor, ArmedAction, EnergyCost);

	// S-90: Log, with the EP paid, so the arm's cost shows; S-92: the skill's name, not its action type
	const USkillDataBase *ArmedSkill = GetCurrentSkillData();
	UE_LOG(LogTemp, Log, TEXT("[Deferred] %s armed %s: paid %d EP now, fires in %d turn(s)"),
		   *Actor->GetName(), ArmedSkill ? *ArmedSkill->Name : *ArmedAction.GetActionName(), EnergyCost, Delay);

	// The orchestrator owns the queue (NOT TurnManager — its sim is replayed
	// by belt preview) and registers via this broadcast.
	OnActionDeferredArmed.Broadcast(Actor, ArmedAction, Delay);

	FActionResult Result;
	Result.Executor = Actor;
	Result.ActionType = Action.ActionType;
	Result.bSuccess = true;
	Result.EnergySpent = EnergyCost;
	Result.AttackElement = RitualElement; // B-624: the arm reports the element it locked in

	// 2b: the ritual cast montage IS the arm turn — play ONLY it, hold the turn
	// open, and complete the arm when it ends (FinishArmTurn). The cost/commit
	// above is the commit; the montage is the visible channel. Presence-driven:
	// no RitualCastMontage → keep the synchronous immediate-complete (the SC9
	// no-arm-gesture fallback). The skill resolves from the slot just set.
	USkillDataBase *ArmSkill = GetCurrentSkillData();
	UCombatAnimInstance *ArmAnim = GetCombatAnimInstance(Actor);  // S-139: no combat anim, no end to wait for (a headless sim pawn)
	if (ArmSkill && ArmSkill->RitualCastMontage && ArmAnim)
	{
		// Hold the context open (bInProgress = true) across the wait so the
		// next-action guard sees the arm in progress; FinishArmTurn settles it.
		// Cache the armed-success payload + stash the completion in the runner's
		// single-fire slot. PendingExecutionActor lets the montage-end dispatcher
		// resolve the actor (the arm returns before the runner sets it).
		PendingExecutionActor = Actor;
		PendingFinalResult = Result;
		AsyncActionCallback = OnComplete;
		bArmingRitual = true;
		BindActionAnimationEnd(Actor); // sets bWaitingForAnimationEnd
		UE_LOG(LogTemp, Verbose, TEXT("[Montage] PlayArm %s"),
			   *ArmSkill->RitualCastMontage->GetName());
		PlayActionMontageOnActor(Actor, ArmSkill->RitualCastMontage, 1.0f);
		if (!ArmAnim->Montage_IsPlaying(ArmSkill->RitualCastMontage))
		{
			// S-139: Montage_Play refused the clip (CombatAnimInstance::PlayActionMontage sends no end then), so the turn would never close
			UE_LOG(LogTemp, Warning, TEXT("[Deferred] %s: the ritual clip %s did not play; the arm completes now"), *Actor->GetName(),
				   *ArmSkill->RitualCastMontage->GetName());
			FinishArmTurn(Actor);
		}
		return true;
	}

	// No ritual clip — synchronous immediate-complete (today's banked arm).
	CurrentExecutionContext.Reset();
	if (OnComplete.IsBound())
	{
		OnComplete.Execute(Result);
	}
	return true;
}

// ========================================
// EXECUTION - MAIN ENTRY POINT
// ========================================

FActionResult UActionExecutor::ExecuteAction(AActor *Actor, const FAction &Action)
{
	FActionResult Result;
	Result.Executor = Actor;
	Result.ActionType = Action.ActionType;

	// Validate first
	FActionValidationResult Validation = ValidateAction(Actor, Action);
	if (!Validation.bIsValid)
	{
		Result.bSuccess = false;
		Result.ErrorMessage = Validation.ErrorMessage;
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] Action validation failed: %s"), *Validation.ErrorMessage);
		return Result;
	}

	// Broadcast start
	OnActionStarted.Broadcast(Actor, Action, Validation.EnergyCost);

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] %s executing %s (Cost: %d EP)"),
		   *Actor->GetName(), *Action.GetActionName(), Validation.EnergyCost);

	// Check for Broken Darkness break triggers BEFORE executing
	UCharacterData *CharData = GetCharacterData(Actor);
	CheckBrokenDarknessBreak(Actor, Action, CharData);

	// Activate infusion VFX if applicable
	int32 MaxInfusionLevel = FMath::Max(Action.SpellInfusionLevel, Action.AbilityInfusionLevel);
	if (UInfusionVFXComponent *InfusionVFX = Actor->FindComponentByClass<UInfusionVFXComponent>())
	{
		// Set on every action, so an Ice cast's flag never carries into the next glow (AI and charge paths included)
		const ESpellElement GlowElement = GetElementForSourceOption(Actor, Action.SelectedSource);
		InfusionVFX->SetDealsIce(GetActionDealtTypeOverride(Action, GlowElement) == EWoRDamageType::Ice);
		if (MaxInfusionLevel > 0)
		{
			InfusionVFX->SetWeaponInfusion(Action.ActionType == EActionType::Ability);
			InfusionVFX->SetInfusionLevel(MaxInfusionLevel);
		}
	}

	// Apply commit-time costs (HP / crystal wear / etc.) based on infusion source.
	// Costs are paid at commit, not at cast success — wear/HP loss happens even
	// if the action subsequently fails to land.
	ApplyCommitCosts(Actor, Action);

	// Route to appropriate executor.
	// Phase D: Spell/Ability/Attack sync paths retired — async + ApplyHit is the only path
	// for those action types. Sync ExecuteAction now only handles instant-resolution actions
	// (Item, Defend). Spell/Ability/Attack callers must use ExecuteActionAsync; reaching this
	// switch with one of those types is a caller bug.
	switch (Action.ActionType)
	{
	case EActionType::Item:
		Result = ExecuteItem(Actor, Action.ItemData, Action.Targets);
		break;

	case EActionType::Defend:
		Result = ExecuteDefend(Actor);
		break;

	case EActionType::Spell:
	case EActionType::Ability:
		UE_LOG(LogTemp, Warning,
			   TEXT("[ActionExecutor::ExecuteAction] %s called sync for action type %d — Spell/Ability/Attack must go through ExecuteActionAsync (Phase D)"),
			   *Actor->GetName(), static_cast<int32>(Action.ActionType));
		Result.bSuccess = false;
		Result.ErrorMessage = TEXT("Spell/Ability/Attack must use ExecuteActionAsync");
		break;

	default:
		Result.bSuccess = false;
		Result.ErrorMessage = TEXT("Unhandled action type");
		break;
	}

	// Broadcast completion
	OnActionCompleted.Broadcast(Actor, Result);

	return Result;
}

// ========================================
// EXECUTION - ASYNC
// ========================================
void UActionExecutor::ExecuteActionAsync(AActor *Actor, const FAction &InAction, FOnActionComplete OnComplete)
{
	// B-620 (D-275): a weapon buff or debuff can't be infused; any infusion it carries is dropped, not refused.
	const FAction Action = SupportSkillRules::WithoutWeaponBuffOrDebuffInfusion(InAction);
	// B-622b (Crown: "buffs cannot be infused"): its look stays untinted too.
	if (Action.AbilityInfusionLevel != InAction.AbilityInfusionLevel || Action.SelectedSource != InAction.SelectedSource)
	{
		UE_LOG(LogWoR, Log, TEXT("[ActionExecutor] %s: %s is a weapon buff or debuff, its infusion is ignored and its look stays untinted (D-275)"),
			   *GetNameSafe(Actor), *GetNameSafe(Action.SkillData));
	}

	// Lazy-bind to DefenseSystem on first use. Subsystem init order is alphabetical, so
	// ActionExecutor::Initialize runs before DefenseSystem exists; binding there silently no-ops.
	// By the time any action runs, DefenseSystem exists. Idempotent — bDefenseEventsBound guards re-binding.
	if (!bDefenseEventsBound)
	{
		BindDefenseSystemEvents();
	}

	// Check for existing async action
	if (CurrentExecutionContext.IsSet() && CurrentExecutionContext->bInProgress)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] Cannot start async action - another in progress"));

		FActionResult FailResult;
		FailResult.bSuccess = false;
		FailResult.ErrorMessage = TEXT("Another async action in progress");
		if (OnComplete.IsBound())
		{
			OnComplete.Execute(FailResult);
		}
		return;
	}
	// B-474 (D-207): an ability of the weapon not in hand makes that weapon active first (ET-19), so it is validated
	// and runs with its own weapon. The player's setting decides what the menu offers (a local, per-player choice the
	// server can't read for a guest); an action that names the other weapon's skill always switches.
	ULoadoutComponent *SkillLoadout = nullptr;
	bool bSkillWeaponSwitched = false;
	if (Action.ActionType == EActionType::Ability && Actor && !Action.bIsDeferredFire)
	{
		SkillLoadout = Actor->FindComponentByClass<ULoadoutComponent>();
		bSkillWeaponSwitched = SkillLoadout && SkillLoadout->SwitchToWeaponOfSkill(Action.SkillData);
	}
	// Validate action
	FActionValidationResult Validation = ValidateAction(Actor, Action);
	if (!Validation.bIsValid)
	{
		if (bSkillWeaponSwitched)
		{
			SkillLoadout->RevertSkillWeaponSwitch(); // B-474: a refused action leaves the weapon in hand as it was
		}
		FActionResult FailResult;
		FailResult.bSuccess = false;
		FailResult.ErrorMessage = Validation.ErrorMessage;

		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] Async action validation failed: %s"),
			   *Validation.ErrorMessage);

		if (OnComplete.IsBound())
		{
			OnComplete.Execute(FailResult);
		}
		return;
	}

	// D8 Stage 8b: a skill with ActivationDelay > 0 ARMS instead of executing —
	// costs paid now, queued on the orchestrator, fired in 8c. Zero-delay and
	// fire-time resubmissions fall through to the normal path unchanged.
	if (TryArmDeferredActivation(Actor, Action, OnComplete))
	{
		return;
	}

	// Create execution context
	FActionExecutionContext Context;
	Context.Action = Action;
	Context.Executor = Actor;
	Context.bInProgress = true;
	Context.StartTime = FPlatformTime::Seconds();

	// Initialize partial result
	Context.PartialResult.Executor = Actor;
	Context.PartialResult.ActionType = Action.ActionType;
	Context.PartialResult.bSuccess = true;

	// Store context and callback
	CurrentExecutionContext = Context;
	AsyncActionCallback = OnComplete;
	++AsyncActionSerial;

	// Reset coordination flags. FinalizeAsyncAction fires only when both flip true:
	// bAllDefensesResolved (set by CheckAndFinalizeAsyncAction) and !bWaitingForAnimationEnd
	// (cleared by UnbindActionAnimationEnd in OnActionAnimationEnded).
	bWaitingForAnimationEnd = false;
	bAllDefensesResolved = false;
	bAsyncCompletionFired = false;

	// Broadcast start
	OnActionStarted.Broadcast(Actor, Action, Validation.EnergyCost);

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Starting async action: %s by %s"),
		   *Action.GetActionName(), *Actor->GetName());

	// Get character data for calculations
	UCharacterData *CharData = GetCharacterData(Actor);

	// === BROKEN DARKNESS & INFUSION HOOKS ===
	// Check for Broken Darkness break triggers
	CheckBrokenDarknessBreak(Actor, Action, CharData);

	// Cache for approach completion callback
	PendingExecutionActor = Actor;
	PendingExecutionCharData = CharData;

	// Handle instant actions (no animation, no movement)
	if (Action.ActionType == EActionType::Defend ||
		Action.ActionType == EActionType::SwitchWeapon ||
		Action.ActionType == EActionType::Flee)
	{
		FActionResult Result = ExecuteAction(Actor, Action);
		CurrentExecutionContext.Reset();
		PendingExecutionActor = nullptr;
		PendingExecutionCharData = nullptr;
		if (OnComplete.IsBound())
		{
			OnComplete.Execute(Result);
		}
		return;
	}

	// Handle Item - has animation but no movement
	if (Action.ActionType == EActionType::Item)
	{
		ExecuteItemAsync(Actor, Action, CharData);
		return;
	}

	// Apply commit-time costs for Attack / Ability / Spell.
	// Placed AFTER instant-action and Item early-returns so:
	//   - Defend/SwitchWeapon/Flee path goes through synchronous ExecuteAction,
	//     which calls ApplyCommitCosts there (avoiding double-charge here).
	//   - Items have no infusion cost path.
	//   - Attack/Ability/Spell pay exactly once, here, before movement starts.
	ApplyCommitCosts(Actor, Action);

	// Per-action stat modifiers accumulated from all active sources
	// (Reality innate/slotted/infused, Evolution slotted/infused).
	// Stashed on context so all consumers across the async lifecycle
	// (movement → animation → damage → defense) read the same snapshot.
	const FActionStatModifiers ActionMods = ComputeActionStatModifiers(Action, Actor);
	if (CurrentExecutionContext.IsSet())
	{
		CurrentExecutionContext->ActionMods = ActionMods;
		CurrentExecutionContext->GearEvolutionPassives = PutOnGearEvolutionPassives(Actor, Action);
	}

	if (ActionMods.IsActive())
	{
		UE_LOG(LogTemp, Verbose,
			   TEXT("[ActionExecutor] %s ActionMods active — CritDmg:%.1f%% RawDmg:%.1f%% SpellDmg:%.1f%% StatusMult:%.1f%% ActSpd:%.1f%%"),
			   *Actor->GetName(),
			   ActionMods.CritDamage, ActionMods.RawDamage,
			   ActionMods.SpellDamage, ActionMods.StatusMultiplier, ActionMods.ActionSpeed);
	}

	// Execution start (W3/SC-D): ALL action types take one path — record the
	// warp-origin snapshot (the pre-action pose the ReturnMontage warp targets),
	// then begin the skill. No lerp-approach branch: the skill montage's root
	// motion (warped, if the montage carries a window) carries melee to the
	// target; the ReturnMontage carries it back. Un-warped montages attack in
	// place (the interim). The snapshot lives on the runner now — the component
	// is gone (SC-D); the snapshot target/arena-center are no longer recorded
	// (they were never read by the warp-return).
	if (FallenDashActor.Get() == Actor)
	{
		EndFallenHomeDash();  // S-107: still moving home from its last action: it lands at its slot before this one starts
	}
	GridPosition = Actor->GetActorLocation();
	GridRotation = Actor->GetActorRotation();
	bHasGridPosition = true;
	GridPositionOwner = Actor;
	BeginSkillExecution(Actor);
}

// ========================================
// ASYNC EXECUTOR SHARED HELPERS
// ========================================

bool UActionExecutor::ValidateInfusionGate(const FAction &Action, bool bImmuneToInfusion, int32 InfusionLevel)
{
	const bool bWantsInfusion =
		(Action.SelectedSource != EInfusionSourceOption::None) ||
		(InfusionLevel > 0);
	if (bWantsInfusion && bImmuneToInfusion)
	{
		CurrentExecutionContext->PartialResult.bSuccess = false;
		CurrentExecutionContext->PartialResult.ErrorMessage = TEXT("This action cannot be infused.");
		FinalizeAsyncAction();
		return false;
	}
	return true;
}

bool UActionExecutor::IsInfusionImmune(AActor *User, bool bActionImmune) const
{
	if (bActionImmune)
	{
		return true;
	}
	if (!User)
	{
		return false;
	}
	if (ULoadoutComponent *UserLoadout = GetLoadoutComponent(User))
	{
		if (UWeaponData *Weapon = UserLoadout->GetActiveWeapon())
		{
			if (Weapon->bImmuneToInfusion)
			{
				return true;
			}
		}
		if (URingData *Ring = UserLoadout->GetActiveRing())
		{
			if (Ring->bImmuneToInfusion)
			{
				return true;
			}
		}
	}
	return false;
}

// ==================== HYBRID PER-HIT FLAGS (B1) ====================

// Resolve authored per-hit flags into a full per-impact table (length HitCount), parallel to
// ResolveImpactDifficulty: each authored FDamageSplitEntry places its flags at HitNumber-1; unauthored
// hits keep all-false defaults. Sparse → full so ApplyOneImpact reads by ImpactIndex.
static TArray<FResolvedHitFlags> ResolveImpactFlags(int32 HitCount, const TArray<FDamageSplitEntry> &Split)
{
	TArray<FResolvedHitFlags> Table;
	Table.SetNum(FMath::Max(1, HitCount)); // all-false defaults
	for (const FDamageSplitEntry &E : Split)
	{
		const int32 Idx = E.HitNumber - 1;
		if (Table.IsValidIndex(Idx))
		{
			Table[Idx].bIgnoreDamage = E.bIgnoreDamage;
			Table[Idx].bIgnoreStatus = E.bIgnoreStatus;
			Table[Idx].bInterruptable = E.bInterruptable;
		}
	}
	return Table;
}

// Spell analog — per cast-entry (index i = CastArray[i]'s flags), parallel to ResolveCastDifficulty.
static TArray<FResolvedHitFlags> ResolveCastFlags(const TArray<FSkillCastEntry> &CastArray)
{
	TArray<FResolvedHitFlags> Table;
	Table.Reserve(CastArray.Num());
	for (const FSkillCastEntry &E : CastArray)
	{
		FResolvedHitFlags F;
		F.bIgnoreDamage = E.bIgnoreDamage;
		F.bIgnoreStatus = E.bIgnoreStatus;
		F.bInterruptable = E.bInterruptable;
		Table.Add(F);
	}
	return Table;
}

void UActionExecutor::FinalizeDamageInputs(const USkillDataBase *Skill, int32 FinalDamage, int32 HitCount, int32 &OutDamagePerHit)
{
	CurrentExecutionContext->PartialResult.BaseDamageBeforeDefense = FinalDamage;

	// The even DamagePerHit out-param feeds the PRE-defense consumers only
	// (defense-window/AI heuristic inputs) — a representative average. The
	// APPLIED per-hit damage consumes ResolvedDamageSplit below in
	// ApplyDamageAfterDefense (D1 reader switch, Stage 12 SC4).
	OutDamagePerHit = FinalDamage / FMath::Max(1, HitCount);

	CurrentExecutionContext->ResolvedDamageSplit = ResolveDamageSplit(
		HitCount, Skill ? Skill->DamageSplit : TArray<FDamageSplitEntry>());

	// Resolve per-impact defense difficulty from the SAME DamageSplit array — one source for both
	// damage and difficulty, so a hit's two halves can't drift. Null/unauthored skill → empty split +
	// all-Inherit default → ResolveImpactDifficulty fills the table with Easy (×1.0) per impact, so
	// cluster 4 multiplies by ×1.0 and existing attacks are unchanged. Read at ResolveImpactDefense by ImpactIndex.
	CurrentExecutionContext->ResolvedDifficulty = ResolveImpactDifficulty(
		HitCount,
		Skill ? Skill->DamageSplit : TArray<FDamageSplitEntry>(),
		Skill ? Skill->DefaultDifficulty : FDefenseDifficultyTriple());

	// Per-hit hybrid flags (B1), HitNumber-matched in lockstep with ResolvedDifficulty above.
	CurrentExecutionContext->ResolvedHitFlags = ResolveImpactFlags(
		HitCount, Skill ? Skill->DamageSplit : TArray<FDamageSplitEntry>());
}

void UActionExecutor::LogActionDispatch(
	EActionType ActionType,
	int32 InfusionLevel,
	int32 FinalDamage,
	int32 NumTargets) const
{
	UE_LOG(LogTemp, Verbose,
		   TEXT("[ActionExecutor] %s async L%d - %d damage, opened %d defense windows"),
		   *UEnum::GetValueAsString(ActionType),
		   InfusionLevel,
		   FinalDamage,
		   NumTargets);
}

void UActionExecutor::ExecuteSpellAsync(AActor *Caster, const FAction &Action, UCharacterData *CasterData)
{
	USpellData *Spell = Action.SpellData;
	if (!Spell || !CasterData)
	{
		CancelAsyncAction();
		return;
	}

	UCharacterDataComponent *CasterComp = GetCharacterDataComponent(Caster);
	if (!CasterComp)
	{
		CancelAsyncAction();
		return;
	}

	// Commit 3: reject early when bImmuneToInfusion is true but the action carries
	// infusion (source selection OR charge level). No energy spent, no damage dealt.
	// Equipment-level immunity (active weapon / ring) ORs in via IsInfusionImmune.
	if (!ValidateInfusionGate(Action, IsInfusionImmune(Caster, Spell->bImmuneToInfusion), Action.SpellInfusionLevel))
	{
		return;
	}

	// Calculate and spend energy. Single source of truth: the validator.
	// Honours the ring/weapon-crystal waiver (0 EP) and applies the same
	// base * infusion-multiplier * efficiency for innate/evolution spells.
	const int32 FinalEnergyCost = CalculateActionEnergyCost(Caster, Action);

	if (!PayActionEnergy(Caster, Action, FinalEnergyCost))
	{
		CurrentExecutionContext->PartialResult.bSuccess = false;
		CurrentExecutionContext->PartialResult.ErrorMessage = TEXT("Failed to spend energy");
		FinalizeAsyncAction();
		return;
	}
	CurrentExecutionContext->PartialResult.EnergySpent = FinalEnergyCost;

	// Broken Darkness pays durability wear on every evolution-source cast
	// (the EP-waiver counterpart in CalculateActionEnergyCost). Universal
	// hook — the wear formula self-returns 0 for matched-tier uninfused
	// casts, so no extra gating is required here.
	if (CasterComp->IsBrokenDarkness() && Action.SpellSource == ESpellSource::Evolution)
	{
		if (ULoadoutComponent *LC = GetLoadoutComponent(Caster))
		{
			if (UCrystalManager *CrystalMgr = GetGameInstance()
												  ? GetGameInstance()->GetSubsystem<UCrystalManager>()
												  : nullptr)
			{
				CrystalMgr->ProcessPostCastEvolutionWear(
					Caster, LC, Spell->Tier, Action.SpellInfusionLevel, /*bIsSpell=*/true,
					GetIceInfusionCostMultiplier(Action, GetActionHitElement(Caster, Action))); // B-593b: Ice wears more
			}
		}
	}

	// Spell size — D6 reader switch (SC6): the primary Cast entry's
	// VisualScale (= old BaseSize for migrated content), scaled by infusion.
	// VisualScale, NOT Size: Size is the hitbox (BaseSize×HitboxRatio) and
	// would shrink every defense window ×0.8 — Size-keyed defense sizing is a
	// banked future balance decision. Empty CastArray (necessarily all-default
	// per the migration guard) → DEFAULT_SPELL_SIZE = the old BaseSize default.
	const float BaseVisualScale = Spell->CastArray.Num() > 0
									  ? Spell->CastArray[0].VisualScale
									  : CombatConstants::DEFAULT_SPELL_SIZE;
	float FinalSpellSize = BaseVisualScale * GetSpellInfusionSizeMultiplier(Action.SpellInfusionLevel);

	// Per-action stat modifiers (Reality, Evolution, future buffs) — populated
	// on the execution context by ExecuteActionAsync via ComputeActionStatModifiers.
	const FActionStatModifiers ActionMods = CurrentExecutionContext.IsSet()
												? CurrentExecutionContext->ActionMods
												: FActionStatModifiers();

	// Calculate damage with charge infusion multiplier. Stage c: spells resolve damage via the SAME
	// scale-then-split path as abilities — the scaled skill BaseDamage, sliced by the shared DamageSplit
	// %-table (or even fallback) at ResolveImpactDefense. The old single-cast FSkillCastEntry::Damage
	// base override was RETIRED here (its value migrates to BaseDamage in USpellData::PostLoad); the
	// field itself is removed in stage d. No override → use Spell->BaseDamage. SpellDamage/Mind/element
	// scaling still runs at ApplyHit (ActionType=Spell).
	// Base x charge x tier-gap x tier-power and the resolved element, from the one calculation the AI
	// estimate shares (B-029).
	const FActionDamagePreview DamagePreview = PreviewActionDamage(Caster, Action, ActionMods, /*bLog*/ true);
	const int32 BaseDamage = DamagePreview.BaseDamage;
	const float DamageMultiplier = DamagePreview.ChargeMultiplier;
	int32 FinalDamage = DamagePreview.FinalDamage;
	// Mode resolved once from the action's infusion source (ring/weapon/innate/evolution), for the
	// status multiplier below.
	const EInfusionMode SpellMode = ResolveInfusionMode(Action.SelectedSource, Caster);

	// 6-4: the live spell status multiplier — per-mode, stat-scaled (L0 → ×1.0). Logged here and
	// applied to SpellBaseBuildup below (replaces the retired inline L1 +50%).
	float StatusMultiplier = GetChargeStatusMultiplier(Action.SpellInfusionLevel, SpellMode, CasterComp) *
							 InfusionConstants::SameElementBuildupMultiplier(GetSameElementSourceCount(Caster, Action)); // B-435b

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Spell charge L%d - Size: %.1fx, Damage: %d (%.1fx), Status: %.1fx"),
		   Action.SpellInfusionLevel,
		   GetSpellInfusionSizeMultiplier(Action.SpellInfusionLevel),
		   FinalDamage,
		   DamageMultiplier,
		   StatusMultiplier);

	// Cluster 3c: resolve a Generic spell to its source/pool element ONCE, here, before
	// any consumer reads it. Non-Generic spells pass through unchanged. This single
	// resolved value feeds AttackElement, the forbidden-cast self-damage, the defense
	// window, and (via PendingResolvedElement below) the deferred VFX readers.
	// (PreviewActionDamage resolved it and already replaced an unbound Generic with None.)
	ESpellElement ResolvedElement = DamagePreview.Element;

	// Store in result for reference. BaseDamageBeforeDefense receives the
	// infused damage because that is what defense will reduce — "before defense"
	// refers to the defense pipeline, not "before infusion".
	CurrentExecutionContext->PartialResult.AttackSize = FinalSpellSize;
	CurrentExecutionContext->PartialResult.BaseDamageBeforeDefense = FinalDamage;
	CurrentExecutionContext->PartialResult.AttackElement = ResolvedElement;

	// Get valid targets
	TArray<AActor *> ValidTargets = FilterValidTargets(Action.Targets);

	if (ValidTargets.Num() == 0)
	{
		CurrentExecutionContext->PartialResult.bSuccess = false;
		CurrentExecutionContext->PartialResult.ErrorMessage = TEXT("No valid targets");
		FinalizeAsyncAction();
		return;
	}

	// S-12: a cast that never reached its animation end (no SkillMontage, or a cut chain) left its notify bound
	if (PendingSpellCaster)
	{
		UE_LOG(LogTemp, Log, TEXT("[ActionExecutor] %s's last spell never reached its animation end; releasing its notify"),
			   *GetNameSafe(PendingSpellCaster));
		ClearPendingSpellData();
	}

	// Cache spell data for notify-triggered VFX
	PendingSpellCaster = Caster;
	PendingSpellData = Spell;
	PendingSpellTargets = ValidTargets;
	PendingSpellSize = FinalSpellSize;
	PendingSpellDamage = FinalDamage;

	bPendingSpellIsBrokenDarkness = UBrokenDarknessManager::IsInBDForm(Caster);
	// Mirror bPendingSpellIsBrokenDarkness: cache the resolved element for the deferred
	// notify-triggered VFX (muzzle + delivery colours). Set here, reset in ClearPendingSpellData.
	PendingResolvedElement = ResolvedElement;

	// Bind to notify for VFX timing
	BindSpellNotify(Caster);

	// Play animation - VFX spawns on SpellRelease notify (NOT here)
	PlaySpellAnimation(Caster, Spell, FinalSpellSize, ActionMods);

	// Calculate damage per hit (infused total split across hits)
	int32 DamagePerHit = FinalDamage / FMath::Max(1, Spell->HitCount);

	// Check for forbidden element self-damage (BD casting Dark Light/Void).
	// Backlash scales with the spell's intrinsic power, NOT the infused amount —
	// infusion multiplies output damage, not the metaphysical strain of the cast.
	// Exact-attunement waiver: a BD whose world pillars exactly match the spell's
	// requirements casts the forbidden element cleanly — no self-damage, no self-buildup.
	const bool bExactAttunement = CasterData && Spell->Requirements.ExactlyMatchedBy(GetLiveWorldLevels(Caster, *CasterData));
	if (bExactAttunement)
	{
		UE_LOG(LogWoRCombat, Verbose,
			   TEXT("BrokenDarkness: %s exact-attuned to %s — forbidden-cast backlash waived"),
			   *Caster->GetName(), *Spell->GetName());
	}
	else
	{
		ProcessForbiddenElementCast(Caster, ResolvedElement, static_cast<float>(BaseDamage));
	}

	// Phase C1: Spell buildup flows through the defense pipeline. Session Y
	// moved trigger resolution into UStatusBuildupManager (resolves from Element
	// + PhysicalType), so no StatusType is plumbed through the pipeline anymore.
	// Spells have no physical type - PhysicalDamageType::None.
	// Rules page 03: a heal / buff / support spell builds no status, on anyone.
	const int32 SpellAuthoredBuildup = SupportSkillRules::GetAuthoredStatusBuildup(Spell);
	int32 SpellBaseBuildup = 0;
	if (SpellAuthoredBuildup > 0)
	{
		// 6-4: apply the unified per-mode stat-scaled status multiplier (computed above for the
		// log) — replaces the retired inline L1 +50%. L0 → ×1.0; L1/L2 → progressive per-mode bonus.
		// Own-tier power scales status buildup too (everything but effects).
		// Tier-gap (Cluster 2): status buildup now gaps against the channel on the
		// same ladder/direction as damage — reuse the shared damage accessor.
		// D-224 (§5.3): the own-tier power reads the player's copy, as the gap does.
		SpellBaseBuildup = FMath::RoundToInt(SpellAuthoredBuildup * StatusMultiplier *
											 TierPowerScaling::GetTierPowerMultiplier(UInventoryComponent::ResolveSpellTier(Caster, Spell)) *
											 GetTierGapDamageMultiplier(Caster, Action));
	}

	FinalizeDamageInputs(Spell, FinalDamage, Spell->HitCount, DamagePerHit);
	PendingSpellDamage = FinalDamage; // Spell-specific: cached for VFX notify

	// Stage 6 cluster 2: resolve per-cast-entry defense difficulty (Option A — keyed by cast-entry
	// index, not impact ordinal). Parallel to the melee ResolvedDifficulty fill in FinalizeDamageInputs;
	// inert until cluster 4 reads it at projectile arrival (cluster 3 stamps the index on the projectile).
	CurrentExecutionContext->ResolvedCastDifficulty =
		ResolveCastDifficulty(Spell->CastArray, Spell->DefaultDifficulty);

	// Per-cast-entry hybrid flags (B1), parallel to ResolvedCastDifficulty (indexed by CastEntryIndex).
	CurrentExecutionContext->ResolvedCastFlags = ResolveCastFlags(Spell->CastArray);

	// B-621: a no-damage Self / Ally spell (a buff or heal) lands no hit, as the ability path: no defend window, no
	// damage; its targets are the affected ones and its effects apply at finalize (the support VFX still plays).
	if (SupportSkillRules::IsFriendlyNoDamageSkill(Spell))
	{
		PendingSpellDamage = 0;
		CurrentExecutionContext->PartialResult.BaseDamageBeforeDefense = 0;
		for (AActor *Target : ValidTargets)
		{
			CurrentExecutionContext->PartialResult.AffectedTargets.AddUnique(Target);
		}
		UE_LOG(LogWoRCombat, Log, TEXT("[ActionExecutor] %s is a no-damage %s spell: no hit, %d picked target(s); each effect resolves its own (B-621)"),
			   *Spell->Name, *UEnum::GetDisplayValueAsText(Spell->TargetType).ToString(), ValidTargets.Num());
		LogActionDispatch(EActionType::Spell, Action.SpellInfusionLevel, 0, ValidTargets.Num());
		return;
	}

	// Open defense windows for all targets (damage and buildup both applied after defense resolves)
	OpenDefenseWindowsForTargets(
		Caster,
		ValidTargets,
		FinalSpellSize,
		FinalDamage,
		DamagePerHit,
		Spell->HitCount,
		ResolvedElement,
		true,					   // Can crit
		EActionType::Spell,		   // ActionType — drives post-defense stat selection
		Action.SpellInfusionLevel, // InfusionLevel
		Action.SelectedSource,	   // SelectedSource
		SpellBaseBuildup,		   // BaseStatusBuildup (Phase C1)
		EPhysicalDamageType::None, // PhysicalDamageType - spells have none (Session Y)
		0.3f					   // Default window duration - TODO: get from spell data
	);

	// Per-impact spell windows (Stage 6 clusters 4/6, B-032; widened by B-032d, Q-032d). Each target's just-opened
	// lumped window (0.3s timer-close) becomes COUNT-BASED: ExpectedImpacts = the target's arrivals (a projectile
	// entry's Count, one per AOE / Instant entry, summed over the cast entries: SpellImpactPlan), closed by the last
	// arrival (ResolveSpellArrival) with the 8s failsafe covering cast + flight. Done HERE (action start), NOT at
	// dispatch: the cast-time window would otherwise auto-close at 0.3s before the SpellRelease notify fires.
	// B-032 converts one cast entry with HitCount 1; B-032d every other offensive shape (several entries, HitCount
	// above 1, no entries). A support spell of several hits keeps its timer close and lands them there.
	//
	// Damage: window BaseDamage stays the FULL FinalDamage and the runtime Ctx.HitCount = the impact count. When
	// HitCount equals it, the ResolvedDamageSplit table (sized Spell->HitCount) gives each impact the same slice the
	// lumped path cut; otherwise ResolveImpactDefense's even split (remainder on the first impacts) applies, as for
	// a burst. Spell->HitCount (the asset field) is NOT touched.
	//
	// The open window turns count-based in place (S-80: no close + reopen, so no lumped apply and no second window);
	// the per-impact arrivals are the ONLY apply.
	const bool bSingleEntrySingleHit = SpellImpactPlan::IsSingleEntrySingleHit(*Spell);
	const bool bWidenedPerImpact = !bSingleEntrySingleHit && SpellImpactPlan::IsWidened(*Spell);
	if (bSingleEntrySingleHit || bWidenedPerImpact)
	{
		const FSpellImpactPlan Plan = SpellImpactPlan::Make(*Spell);
		if (bWidenedPerImpact)
		{
			UE_LOG(LogWoRCombat, Log, TEXT("[PerImpact] %s"), *SpellImpactPlan::GetPlanString(*Spell));
			if (!Plan.bUsesDamageSplit && Plan.AuthoredHitCount > 1)
			{
				UE_LOG(LogWoRCombat, Warning, TEXT("[PerImpact] %s has HitCount %d but lands %d impact(s) per target: the damage splits evenly (match HitCount to the arrivals to use its DamageSplit)"),
					   *Spell->Name, Plan.AuthoredHitCount, Plan.ImpactsPerTarget);
			}
		}
		if (UDefenseSystem *DefenseSys = GetDefenseSystem(); DefenseSys && CurrentExecutionContext.IsSet())
		{
			for (AActor *Target : ValidTargets)
			{
				FPendingDefenseContext *PDC = CurrentExecutionContext->PendingDefenses.Find(Target);
				// S-80: the same window turns count-based (it reopened before: two windows per cast); the close is the
				// last per-impact arrival, with the 8s failsafe covering cast + flight.
				if (PDC && DefenseSys->MakeWindowCountBased(Target))
				{
					UE_LOG(LogWoRCombat, Log, TEXT("[ActionExecutor] %s's window on %s closes per impact (%d arrival(s))"),
						   *Spell->Name, *Target->GetName(), Plan.ImpactsPerTarget);
					PDC->ExpectedImpacts = Plan.ImpactsPerTarget; // close after the last arrival
					PDC->HitCount = Plan.ImpactsPerTarget;		  // runtime per-impact count (NOT the asset HitCount)
					PDC->ImpactsLanded = 0;
				}
			}
		}
	}

	LogActionDispatch(EActionType::Spell, Action.SpellInfusionLevel, FinalDamage, ValidTargets.Num());
}

void UActionExecutor::ExecuteSkillAsync(AActor *User, const FAction &Action, UCharacterData *UserData)
{
	// Merged attack+ability dispatch (Cluster 2). Reads the unified skill pointer (base type). An
	// attack is just an ability with AbilityInfusionLevel=0 — every charge multiplier is L0-neutral
	// (cost ×1.0, damage ×1.0, status 0), so this body produces the attack's prior numbers. The local
	// stays named `Ability`: every field it touches (BaseDamage/HitCount/StatusBuildup/
	// DamageSplit/bImmuneToInfusion, CalculateDamage/CalculateEnergyCost) lives on USkillDataBase now.
	USkillDataBase *Ability = ResolveActionSkill(Action);

	// SkillData is populated at construction (basic attacks resolve the active weapon's attack there),
	// so a null skill here is a genuinely malformed action → cancel. (Cluster 3 dropped the old
	// Attack-gated weapon-default re-resolution; the enum no longer distinguishes attacks.)
	if (!Ability || !UserData)
	{
		CancelAsyncAction();
		return;
	}

	UCharacterDataComponent *UserComp = GetCharacterDataComponent(User);
	if (!UserComp)
	{
		CancelAsyncAction();
		return;
	}

	// Commit 3: reject early when bImmuneToInfusion is true but the action carries
	// infusion (source selection OR charge level). No energy spent, no damage dealt.
	// Equipment-level immunity (active weapon / ring) ORs in via IsInfusionImmune.
	if (!ValidateInfusionGate(Action, IsInfusionImmune(User, Ability->bImmuneToInfusion), Action.AbilityInfusionLevel))
	{
		return;
	}

	// Calculate and spend energy
	// Cost is DRY-sourced from CalculateActionEnergyCost (ability branch) — the exact
	// formula this used to inline (BaseCost × charge × efficiency × tier-power; crystal
	// sources → 0; same rounding), so the spend stays equal to preview/validation.
	// Consolidation also inherits the bIsDeferredFire → 0 early-out: a deferred ability
	// fire now correctly SKIPS the spend here (it already paid full cost at arm via
	// TryArmDeferredActivation), closing the latent double-charge the inline path had.
	const int32 FinalEnergyCost = CalculateActionEnergyCost(User, Action);

	if (!PayActionEnergy(User, Action, FinalEnergyCost))
	{
		CurrentExecutionContext->PartialResult.bSuccess = false;
		CurrentExecutionContext->PartialResult.ErrorMessage = TEXT("Failed to spend energy");
		FinalizeAsyncAction();
		return;
	}
	CurrentExecutionContext->PartialResult.EnergySpent = FinalEnergyCost;

	// Calculate base damage. Element-infusion damage penalty was removed per
	// the locked cost matrix — infusion now pays its tax via durability wear /
	// HP backlash / status build / energy multipliers, not flat damage tax.
	// Base x charge x tier-gap x tier-power and the element (infused: the selected source's; otherwise
	// None), from the one calculation the AI estimate shares (B-029). Abilities don't read ActionMods
	// for their base.
	const FActionDamagePreview DamagePreview = PreviewActionDamage(User, Action, FActionStatModifiers(), /*bLog*/ true);
	const ESpellElement Element = DamagePreview.Element;
	int32 FinalDamage = DamagePreview.FinalDamage;
	// Mode resolved once from the action's infusion source, for the status site below.
	const EInfusionMode AbilityMode = ResolveInfusionMode(Action.SelectedSource, User);

	// Spell Size (fixed, no character scaling)
	float AttackSize = 1.0f;

	// Store in result. BaseDamageBeforeDefense receives the post-multiplier damage —
	// "before defense" refers to the defense pipeline, not "before infusion".
	CurrentExecutionContext->PartialResult.AttackSize = AttackSize; // remove attack size its pointless for abilities
	CurrentExecutionContext->PartialResult.BaseDamageBeforeDefense = FinalDamage;
	CurrentExecutionContext->PartialResult.AttackElement = Element;

	// Per-action stat modifiers (stashed on context by ExecuteActionAsync).
	const FActionStatModifiers ActionMods = CurrentExecutionContext.IsSet()
												? CurrentExecutionContext->ActionMods
												: FActionStatModifiers();

	// Get valid targets BEFORE animating — zero survivors fizzles cleanly
	// without a wasted cast animation (matches the spell path's ordering).
	TArray<AActor *> ValidTargets = FilterValidTargets(Action.Targets);

	if (ValidTargets.Num() == 0)
	{
		CurrentExecutionContext->PartialResult.bSuccess = false;
		CurrentExecutionContext->PartialResult.ErrorMessage = TEXT("No valid targets");
		FinalizeAsyncAction();
		return;
	}

	// Play animation (merged path — PlaySkillAnimation reads the unified base SkillMontage)
	PlaySkillAnimation(User, Ability, ActionMods);

	// B-621: a no-damage Self / Ally ability (a buff) lands no hit. No defend window opens, so no prompt, no damage
	// and no hit reaction; its targets are the affected ones, and its effects apply to them at finalize.
	if (SupportSkillRules::IsFriendlyNoDamageSkill(Ability))
	{
		CurrentExecutionContext->PartialResult.BaseDamageBeforeDefense = 0;
		for (AActor *Target : ValidTargets)
		{
			CurrentExecutionContext->PartialResult.AffectedTargets.AddUnique(Target);
		}
		UE_LOG(LogWoRCombat, Log, TEXT("[ActionExecutor] %s is a no-damage %s ability: no hit, %d picked target(s); each effect resolves its own (B-621)"),
			   *Ability->Name, *UEnum::GetDisplayValueAsText(Ability->TargetType).ToString(), ValidTargets.Num());
		LogActionDispatch(Action.ActionType, Action.AbilityInfusionLevel, 0, ValidTargets.Num());
		return;
	}

	// Buildup amount only. Session Y: trigger type resolves in the manager from
	// (Element, PhysicalType). Abilities have no physical type - if the action
	// is non-infused (Element=None, Physical=None) the resolver returns None
	// and nothing fires on cap; if infused, Element drives the trigger.
	// TODO: a future ability-specific override (via Effects[]) could route a
	// different trigger when uninfused — wire when the design lands.
	// Rules page 03: a heal / buff / support ability builds no status, on anyone.
	const int32 AbilityAuthoredBuildup = SupportSkillRules::GetAuthoredStatusBuildup(Ability);
	int32 AbilityBaseBuildup = 0;
	if (AbilityAuthoredBuildup > 0)
	{
		// 6-4: scale ability status by the per-mode stat-scaled charge multiplier (L0 → ×1.0,
		// uninfused unchanged; L>0 → the mode's status bonus). Same getter as the damage path.
		const float StatusMult = GetChargeStatusMultiplier(Action.AbilityInfusionLevel, AbilityMode, UserComp) *
								 InfusionConstants::SameElementBuildupMultiplier(GetSameElementSourceCount(User, Action)); // B-435 (D-174)
		// Own-tier power scales status buildup too (everything but effects).
		// Tier-gap (Cluster 2): status buildup now gaps against the channel on the
		// same ladder/direction as damage — reuse the shared damage accessor.
		// D-224 (§4.1): an elemental hit's build-up (infused, Element set) gaps against the weapon's built tier, a
		// physical one against the weapon's own (one status bar per target, so one number). The own-tier power
		// reads the player's copy (§5.3).
		const float BuildupGap = Element != ESpellElement::None ? GetElementalTierGapDamageMultiplier(User, Action)
																: GetTierGapDamageMultiplier(User, Action);
		AbilityBaseBuildup = FMath::RoundToInt(AbilityAuthoredBuildup * StatusMult *
											   TierPowerScaling::GetTierPowerMultiplier(UInventoryComponent::ResolveAbilityTier(User, Ability)) *
											   BuildupGap);
	}

	int32 DamagePerHit = 0;
	FinalizeDamageInputs(Ability, FinalDamage, Ability->HitCount, DamagePerHit);

	// Ability buildup-bar source resolution (per locked design):
	//   - PhysicalDamageType: from the executing ability/attack itself —
	//     Cluster C moved the field off the weapon (same swing, same type,
	//     any weapon)
	//   - Element: from Action.SelectedSource — per-action infusion choice
	//     (a crystal, ring or innate source's element; None when uninfused),
	//     the same element the damage uses (D-007)
	const ESpellElement AbilityElement = Element;

	// Cluster C: the ability/attack is the sole PhysicalDamageType source; the
	// weapon no longer carries it.
	const UAbilityData *AbilityData = Cast<UAbilityData>(Ability);
	EPhysicalDamageType AbilityPhysicalType = AbilityData ? AbilityData->PhysicalDamageType : EPhysicalDamageType::None;
	if (AbilityPhysicalType == EPhysicalDamageType::None)
	{
		UE_LOG(LogTemp, Warning, TEXT("ActionExecutor: '%s' resolved PhysicalDamageType None — physical bar-cap trigger will not fire."),
			Ability ? *Ability->Name : TEXT("<unknown>"));
	}

	OpenDefenseWindowsForTargets(
		User,
		ValidTargets,
		AttackSize,
		FinalDamage,
		DamagePerHit,
		Ability->HitCount,
		AbilityElement,
		true,						 // Can crit
		Action.ActionType,			 // ActionType (Attack/Ability both scale RawDamage)
		Action.AbilityInfusionLevel, // InfusionLevel
		Action.SelectedSource,		 // SelectedSource
		AbilityBaseBuildup,			 // BaseStatusBuildup
		AbilityPhysicalType,		 // PhysicalDamageType - the ability's own authored type
		0.3f);

	LogActionDispatch(Action.ActionType, Action.AbilityInfusionLevel, FinalDamage, ValidTargets.Num());
}

// ========================================
// EXECUTION - ITEM ASYNC
// ========================================

void UActionExecutor::ExecuteItemAsync(AActor *Actor, const FAction &Action, UCharacterData *CharData)
{
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] ExecuteItemAsync - Invalid actor"));
		FinalizeAsyncAction();
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Executing item async: %s by %s"),
		   *ItemIdentity::GetDisplayName(Action.ItemData), *Actor->GetName());

	// Face target (if not self)
	AActor *Target = Action.Targets.Num() > 0 ? Action.Targets[0] : Actor;
	bool bIsSelfTarget = (Target == Actor);

	if (!bIsSelfTarget)
	{
		FVector Direction = Target->GetActorLocation() - Actor->GetActorLocation();
		Direction.Z = 0;
		if (!Direction.IsNearlyZero())
		{
			Actor->SetActorRotation(Direction.GetSafeNormal().Rotation());
			UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Item user facing toward %s"), *Target->GetName());
		}
	}

	// Get and play animation
	ULoadoutComponent *Loadout = GetLoadoutComponent(Actor);
	UAnimMontage *ItemMontage = Loadout ? Loadout->GetItemUseAnimation(bIsSelfTarget) : nullptr;

	if (ItemMontage)
	{
		BindActionAnimationEnd(Actor);
		PlayItemMontage(Actor, ItemMontage);
	}

	// Execute item logic (healing, damage, buffs)
	FActionResult Result = ExecuteItem(Actor, Action.ItemData, Action.Targets);

	// Store result for finalization
	if (CurrentExecutionContext.IsSet())
	{
		CurrentExecutionContext->PartialResult = Result;
	}

	// Set timeout as failsafe
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			AsyncTimeoutHandle,
			this,
			&UActionExecutor::OnAsyncActionTimeout,
			5.0f,
			false);
	}

	// If no animation, gate on defenses via TryFinalize.
	// Items typically don't open defense windows; if none pending, mark resolved.
	if (!bWaitingForAnimationEnd)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] No item animation"));
		if (CurrentExecutionContext.IsSet() && CurrentExecutionContext->AreAllDefensesResolved())
		{
			bAllDefensesResolved = true;
		}
		TryFinalizeAsyncAction();
	}
	// Otherwise OnActionAnimationEnded will handle finalization
}

// ============================================================
// 6. DEFENSE WINDOW INTEGRATION
// ============================================================

void UActionExecutor::OpenDefenseWindowsForTargets(
	AActor *Attacker,
	const TArray<AActor *> &Targets,
	float AttackSize,
	int32 BaseDamage,
	int32 DamagePerHit,
	int32 HitCount,
	ESpellElement Element,
	bool bCanCrit,
	EActionType ActionType,
	int32 InfusionLevel,
	EInfusionSourceOption SelectedSource,
	int32 BaseStatusBuildup,
	EPhysicalDamageType PhysicalDamageType,
	float WindowDuration)
{
	if (!CurrentExecutionContext.IsSet())
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] No execution context for defense windows"));
		return;
	}

	UDefenseSystem *DefenseSys = GetDefenseSystem();
	if (!DefenseSys)
	{
		// Q-031 = A: a setup error, not a game state; no undefended damage fallback.
		UE_LOG(LogTemp, Error, TEXT("[ActionExecutor] DefenseSystem missing - melee damage not applied"));
		return;
	}

	// Count-based close now covers attacks AND abilities (step 1 of the attack/ability
	// merge): both play montages that can carry Impact notifies (the impact counter that
	// drives the close). Abilities WITHOUT authored Impact notifies degrade gracefully —
	// ImpactsLanded stays 0, and LandFallbackImpacts lands them at the animation's end. Spells
	// open with the timer close here; the spell dispatch re-opens offensive ones count-based.
	// ExpectedImpacts>0 doubles as the "this window is count-based" sentinel read by the
	// Impact-notify handler; 0 leaves the window on its normal timer.
	// Attack collapsed into Ability (Cluster 3) — count-based close is the not-Spell / bPerImpact gate.
	const bool bUseCountBasedClose = (ActionType == EActionType::Ability);

	// B-064a (D-029): a Water spell that deals Ice, or an Ice infusion (B-593, D-271); its hits carry the Ice hit kind
	// (B-273b) while Element stays Water, so the source gate and "On Water hit" triggers hear it as before.
	const USpellData *CastSpell = ActionType == EActionType::Spell ? Cast<USpellData>(GetCurrentSkillData()) : nullptr;
	const EWoRDamageType SpellDealtType = CastSpell ? CastSpell->GetDealtTypeOverride(Element) : EWoRDamageType::None;
	const EWoRDamageType DealtTypeOverride = SpellDealtType != EWoRDamageType::None ? SpellDealtType
											 : (CurrentExecutionContext && IsIceInfusion(CurrentExecutionContext->Action, Element) ? EWoRDamageType::Ice : EWoRDamageType::None);

	// Create pending defense context for each target
	for (AActor *Target : Targets)
	{
		FPendingDefenseContext DefenseContext;
		DefenseContext.Attacker = Attacker;
		DefenseContext.Target = Target;
		DefenseContext.BaseDamage = BaseDamage;
		DefenseContext.DamagePerHit = DamagePerHit;
		DefenseContext.AttackSize = AttackSize;
		DefenseContext.Element = Element;
		DefenseContext.HitCount = HitCount;
		DefenseContext.ExpectedImpacts = bUseCountBasedClose ? HitCount : 0;
		DefenseContext.bCanCrit = bCanCrit;
		DefenseContext.WindowDuration = WindowDuration;
		DefenseContext.ActionType = ActionType;
		DefenseContext.InfusionLevel = InfusionLevel;
		DefenseContext.SelectedSource = SelectedSource;
		DefenseContext.BaseStatusBuildup = BaseStatusBuildup;
		DefenseContext.PhysicalDamageType = PhysicalDamageType;
		DefenseContext.DealtTypeOverride = DealtTypeOverride;

		CurrentExecutionContext->PendingDefenses.Add(Target, DefenseContext);

		// Open defense window in DefenseSystem. Melee → manual (count-based) close: the
		// last landed hit closes it; the per-window timer is armed at MaxWindowDuration
		// as a failsafe. WindowDuration is still passed as the AI reaction-delay seed.
		DefenseSys->OpenDefenseWindow(
			Attacker,
			Target,
			AttackSize,
			BaseDamage,
			WindowDuration,
			bUseCountBasedClose);

		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Opened defense window for %s (Size: %.1f, Damage: %d, CountClose: %s, Expected: %d)"),
			   *Target->GetName(), AttackSize, BaseDamage,
			   bUseCountBasedClose ? TEXT("yes") : TEXT("no"), DefenseContext.ExpectedImpacts);
	}
}

void UActionExecutor::OnDefenseWindowClosed(AActor *Defender, const FDefenseResult &DefenseResult)
{
	UE_LOG(LogWoRCombat, Verbose, TEXT("[ActionExecutor] OnDefenseWindowClosed for %s"),
		   Defender ? *Defender->GetName() : TEXT("null"));

	if (!CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] Defense window closed but no async action in progress"));
		return;
	}

	// Find the pending defense context for this defender
	FPendingDefenseContext *ContextPtr = CurrentExecutionContext->PendingDefenses.Find(Defender);
	if (!ContextPtr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] Defense resolved for unknown target: %s"), *Defender->GetName());
		return;
	}

	FPendingDefenseContext Context = *ContextPtr;

	// Apply damage based on defense result
	ApplyDamageAfterDefense(
		Context.Attacker.Get(),
		Defender,
		Context,
		DefenseResult);

	// Broken Darkness absorption from defense
	if (UBrokenDarknessManager::IsInBDForm(Defender))
	{
		UBrokenDarknessManager *BDManager = GetBrokenDarknessManager(Defender);
		// Get attack info from pending context
		if (CurrentExecutionContext.IsSet())
		{
			FPendingDefenseContext *BDContext = CurrentExecutionContext->PendingDefenses.Find(Defender);
			if (BDContext)
			{
				// Get spell/ability energy cost for absorption calculation
				float EnergyCost = 0.0f;
				if (CurrentExecutionContext->Action.SpellData)
				{
					EnergyCost = CurrentExecutionContext->Action.SpellData->BaseEnergyCost;
				}
				else if (CurrentExecutionContext->Action.SkillData)
				{
					EnergyCost = CurrentExecutionContext->Action.SkillData->BaseEnergyCost;
				}

				BDManager->OnDefenseResolved(
					DefenseResult.DefenseType,
					DefenseResult,
					BDContext->Element,
					EnergyCost,
					BDContext->bResolvedPerfect);
			}
		}
	}
	// Remove from pending list
	CurrentExecutionContext->PendingDefenses.Remove(Defender);

	// S-84: hits that landed at their own moment used their own matched input; the close's damage reaches only the rest
	const int32 ImpactsLeftAtClose = FMath::Max(0, FMath::Max(1, Context.HitCount) - Context.ImpactsLanded);
	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Defense resolved for %s - Type: %d, %d of %d hit(s) landed at impact; the close's FinalDamage %d applies to the %d left, Pending: %d"),
		   *Defender->GetName(),
		   static_cast<int32>(DefenseResult.DefenseType),
		   FMath::Max(1, Context.HitCount) - ImpactsLeftAtClose,
		   FMath::Max(1, Context.HitCount),
		   DefenseResult.FinalDamage,
		   ImpactsLeftAtClose,
		   CurrentExecutionContext->GetPendingCount());

	if (Context.ExpectedImpacts > 0 && Context.ImpactsLanded >= Context.ExpectedImpacts && CurrentExecutionContext->AreAllDefensesResolved())
	{
		ScheduleSpellRecoveryCut();  // S-123: closed by its own hits, the last one
	}
	// Check if all defenses resolved
	CheckAndFinalizeAsyncAction();
}

void UActionExecutor::ScheduleSpellRecoveryCut()
{
	UWorld *World = GetWorld();
	if (!World || !CurrentExecutionContext.IsSet() || CurrentExecutionContext->Action.ActionType != EActionType::Spell || !bWaitingForAnimationEnd ||
		MontagePhase != EMontagePhase::Skill || HasBurstQueued())
	{
		return;
	}
	const int32 ActionSerial = AsyncActionSerial;
	World->GetTimerManager().SetTimer(SpellRecoveryCutTimer, FTimerDelegate::CreateWeakLambda(this, [this, ActionSerial]() { CutSpellRecovery(ActionSerial); }),
									  SPELL_RECOVERY_AFTER_LAST_HIT_SECONDS, false);
}

void UActionExecutor::CutSpellRecovery(int32 ActionSerial)
{
	AActor *Actor = ChainActor.Get();
	if (ActionSerial != AsyncActionSerial || !bWaitingForAnimationEnd || MontagePhase != EMontagePhase::Skill || !Actor || bArmingRitual)
	{
		return;  // the animation already ended, or another action runs
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[ActionExecutor] %s's %s: every hit has landed (or a no-hit cast has cast); the rest of its cast animation is cut %.1f s after"), *Actor->GetName(),
		   *GetNameSafe(ChainSkill), SPELL_RECOVERY_AFTER_LAST_HIT_SECONDS);
	if (ChainSkill && ChainSkill->ReturnMontage)
	{
		PlayReturnStep(Actor, ChainSkill);  // stops the cast montage itself; the return's end finishes the chain
		return;
	}
	if (UCombatAnimInstance *Anim = GetCombatAnimInstance(Actor))
	{
		Anim->StopActionMontage();  // its own end no longer reports (the anim instance has let go of it)
	}
	FinishMontageChain(Actor);
}

void UActionExecutor::ResolveImpactDefense(AActor *Defender, int32 ImpactIndex, double ImpactTime, const FDefenseDifficultyTriple &ImpactDifficulty)
{
	// Stage 3 per-impact resolution (replaces EnsureResultResolved at the impact frame).
	// SPLIT-THEN-REDUCE: this impact takes its slice of the BASE damage FIRST, then the
	// matched defense input reduces that slice. Contrast Stage 2, which reduced the whole
	// total once and sliced the reduced figure — splitting first lets each impact carry its
	// own defense outcome (one parried, the next blocked) instead of one locked decision.
	if (!CurrentExecutionContext.IsSet() || !Defender)
	{
		return;
	}
	FPendingDefenseContext *Ctx = CurrentExecutionContext->PendingDefenses.Find(Defender);
	if (!Ctx)
	{
		return;
	}
	UDefenseSystem *DefenseSys = GetDefenseSystem();
	if (!DefenseSys)
	{
		return;
	}
	// S-118: a new impact ends the last one's Too late wait first, so an AI press synthesized for this impact is not taken as late
	DefenseSys->ResolveMissedImpact(Defender);

	const FDefenseState State = DefenseSys->GetDefenseState(Defender);

	// This impact's slice of the BASE (pre-defense) damage. Same FloorToInt + 0.01 epsilon
	// as ApplyOneImpact so the split math is identical on both sides; size-mismatched table
	// → even split. The even-fallback also distributes the integer remainder (State.BaseDamage %
	// HitCount) across the first R arrivals (+1 each) so the N spell-burst shares sum EXACTLY to
	// FinalDamage — e.g. 50/3 → 17,17,16. Melee never reaches this fallback: ResolveDamageSplit
	// always returns a table sized HitCount, so bUseSplit is true for melee (its even split + remainder
	// live in ResolveDamageSplit). The fallback fires only for the spell burst (table sized to
	// Spell->HitCount==1, mismatching the runtime Ctx.HitCount=Count) — so this remainder-add is
	// spell-burst-only by construction, melee untouched.
	// B-032d: the formula lives in SpellImpactPlan::ImpactBaseSlice, shared with the per-impact close tail.
	const int32 HitCount = FMath::Max(1, Ctx->HitCount);
	const int32 BaseSlice = SpellImpactPlan::ImpactBaseSlice(State.BaseDamage, HitCount, CurrentExecutionContext->ResolvedDamageSplit, ImpactIndex);

	// Per-impact defense difficulty for THIS impact is now CALLER-SUPPLIED (the concrete resolved
	// triple): melee passes ResolvedDifficulty[ImpactIndex], spells pass ResolvedCastDifficulty
	// [CastEntryIndex] (Stage 6 cluster 4). Both guard with IsValidIndex at the call site → an
	// all-Inherit default triple → DefenseDifficultyMultiplier resolves it to Easy ×1.0 (no window
	// change). One resolver body, the difficulty source differs by caller.

	// AI defenders synthesize a per-impact press HERE — before the match below judges it. Each
	// impact independently re-rolls attempt/type/direction and submits an impact-anchored timestamped
	// input (SubmitDefenseInput's InputTime), so MatchAndConsumeInput evaluates it for THIS impact
	// against the SAME band. Supersedes the old single per-window timer (ScheduleDefenseDecision).
	// Who is DRIVING decides this, not what the character is: a human defender
	// presses their own input, a bot-driven one needs a synthesized press. Read
	// from possession or the party member's Player flag (B-071).
	const APawn *DefenderPawn = Cast<APawn>(Defender);
	if (DefenderPawn && !CombatControl::IsPlayerDriven(DefenderPawn))
	{
		if (UAIDecisionManager *AIMgr = WoRFight::Get<UAIDecisionManager>(this))
		{
			AIMgr->TrySynthesizeImpactDefense(
				Defender, Ctx->Attacker.Get(), Ctx->ActionType,
				BaseSlice, State.AttackSize, ImpactDifficulty, ImpactTime);
		}
	}

	// Match-and-consume this impact against the timestamped input buffer (Stage 3). No
	// in-window press → bMatched=false → resolves as undefended (full slice, no reduction).
	// Ctx->ActionType selects the attacker's speed stat for the window duel (physical →
	// ActionSpeed, spell → SpellSpeed); attacker is read from the live state inside. The duel
	// window is scaled per-press by ImpactDifficulty inside MatchAndConsumeInput.
	const FDefenseInputMatch Match = DefenseSys->MatchAndConsumeInput(Defender, ImpactTime, Ctx->ActionType, ImpactDifficulty);

	FDefenseResult Result = DefenseSys->CalculateDefenseResult(
		BaseSlice,
		Match.bMatched ? Match.Type : EDefenseType::None,
		Match.bMatched,
		Match.bPerfect); // D-084: a Perfect Guard takes less

	// Luck dodge (D-085): only a hit that would land, so timing still matters most.
	const bool bLuckDodged = !Result.bSuccess && TryLuckDodge(Defender);
	if (bLuckDodged)
	{
		Result = DefenseSys->CalculateDefenseResult(BaseSlice, EDefenseType::Dodge, true, false);
		// B-198: show a dodge (over a missed Guard's block montage too), unless a mistimed Dodge
		// press already played one toward the side the player chose.
		const bool bDodgePressed = State.InputBuffer.ContainsByPredicate(
			[](const FTimestampedDefenseInput &Press) { return Press.Type == EDefenseType::Dodge; });
		if (!bDodgePressed)
		{
			DefenseSys->PlayDefenseAnimation(Defender, EDefenseType::Dodge, LuckDodge::Direction(ImpactIndex));
		}
	}

	// S-136 (Q-S136a): a Too early press already played its guard or dodge pose, which reads as a guard while the hit lands
	// in full; drop the pose at the impact so the hit reaction plays instead. Only that pose (never the attacker's own swing),
	// and not while a press is still kept for a later hit of this attack (S-118)
	auto IsPressKeptForLaterHit = [DefenseSys, Defender]()
	{
		return DefenseSys->GetDefenseState(Defender).InputBuffer.ContainsByPredicate([](const FTimestampedDefenseInput &Press) { return !Press.bConsumed; });
	};
	if (Match.bTooEarly && !bLuckDodged && Defender != Ctx->Attacker.Get() && !IsPressKeptForLaterHit())
	{
		UCombatAnimInstance *DefenderAnim = GetCombatAnimInstance(Defender);
		const ULoadoutComponent *DefenderLoadout = GetLoadoutComponent(Defender);
		if (DefenderAnim && DefenderLoadout)
		{
			for (UAnimMontage *Pose : {DefenderLoadout->GetGuardMontage(), DefenderLoadout->GetDodgeLeftMontage(), DefenderLoadout->GetDodgeRightMontage()})
			{
				if (Pose && DefenderAnim->Montage_IsPlaying(Pose))
				{
					DefenderAnim->StopActionMontage();
					break;
				}
			}
		}
	}

	// B-202 (Q-182 changed by Crown): the Guard press already played the block montage, and every
	// Guard keeps it; a Perfect Guard adds a flash and a sound at the impact.
	if (GuardRules::PlaysPerfectGuardFeedback(Result.DefenseType, Result.bSuccess, Match.bPerfect))
	{
		DefenseSys->PlayPerfectGuardFeedback(Defender);
	}

	// Stash the PER-IMPACT result — ResolvedFinalDamage now holds the reduced SLICE (not the
	// full total), which ApplyOneImpact applies as it is.
	Ctx->ResolvedDefenseType = Result.DefenseType;
	Ctx->ResolvedFinalDamage = Result.FinalDamage;
	Ctx->ResolvedGuardFactor = BaseSlice > 0 ? static_cast<float>(Result.FinalDamage) / BaseSlice : 1.0f; // B-293d
	Ctx->bResolvedSuccess = Result.bSuccess;
	Ctx->bResolvedPerfect = Match.bPerfect;
	Ctx->bResolvedLuckDodge = bLuckDodged;
	Ctx->bResultResolved = true;

	AActor *Attacker = Ctx->Attacker.Get();
	// S-118: every impact's result, misses too (an undefended one waits briefly for a Too late press)
	DefenseSys->ReportImpactAttempt(Defender, Attacker, ImpactIndex, ImpactTime, UDefenseSystem::ClassifyAttempt(Match, Result.DefenseType, Result.bSuccess),
									Match.TimingSeconds);

	// Unreachable since B-168 (no defense reflects, D-087; ReflectedDamage stays 0). Remove after PIE.
	// Piece 5: per-impact parry reflect. Each parried impact reflects ITS OWN slice — the
	// close-time lumped reflect is gated OFF for count-based windows (bCountBasedClose) so this
	// is the only reflect path for melee.
	if (Result.bSuccess && Result.DefenseType == EDefenseType::Parry && Result.ReflectedDamage > 0)
	{
		DefenseSys->ApplyParryReflect(Attacker, Defender, Result.ReflectedDamage);
	}

	// Piece 6: broadcast the per-impact outcome (payoffs are content, later). AttackEnergyCost =
	// the attack's BASE (pre-efficiency) energy cost — the inherent worth, NOT the post-efficiency
	// paid cost (efficiency only discounts what the ATTACKER pays, never the basis). Mirrors BD's
	// absorb basis exactly (the raw SpellData/SkillData->BaseEnergyCost read at the BD branch above),
	// guarded by CurrentExecutionContext.IsSet() the same way. 0 when unresolved.
	float AttackEnergyCost = 0.0f;
	if (CurrentExecutionContext.IsSet())
	{
		if (CurrentExecutionContext->Action.SpellData)
		{
			AttackEnergyCost = CurrentExecutionContext->Action.SpellData->BaseEnergyCost;
		}
		else if (CurrentExecutionContext->Action.SkillData)
		{
			AttackEnergyCost = CurrentExecutionContext->Action.SkillData->BaseEnergyCost;
		}
	}
	// B-042j3 (D-092 rule 8): an unguarded impact's outcome (None: On Take Damage) waits for the hit itself, so an
	// impact the absorbers stop entirely fires no On Take Damage conditional (ApplyOneImpact broadcasts it after
	// the damage). A guard's outcome is known here and fires now.
	Ctx->bTakeDamageOutcomePending = Result.DefenseType == EDefenseType::None;
	Ctx->PendingAttackEnergyCost = AttackEnergyCost;
	if (!Ctx->bTakeDamageOutcomePending)
	{
		DefenseSys->OnDefenseResolved.Broadcast(Defender, Attacker, Result.DefenseType, Match.bPerfect, ImpactIndex, AttackEnergyCost);
	}
	if (Match.bPerfect)
	{
		DefenseSys->OnDefensePerfect.Broadcast(Defender, Attacker, Result.DefenseType, Match.bPerfect, ImpactIndex);
	}
	// B-365 (D-158): every hit of this attack Perfect Guarded is a Flawless Parry (a dodge never counts, B-367b), reported at the last hit.
	// A luck dodge is not the player's timing: it never counts, even after a Perfect-timed press that failed.
	if (Ctx->FlawlessTally.AddHit(!bLuckDodged && FlawlessParry::IsPerfectHit(Result.DefenseType, Result.bSuccess, Match.bPerfect), HitCount))
	{
		UE_LOG(LogTemp, Log, TEXT("[Defense] Flawless Parry: %s against %s (%s)"), *GetNameSafe(Defender), *GetNameSafe(Attacker),
			   *FlawlessParry::GetTallyString(Ctx->FlawlessTally, HitCount));
		DefenseSys->OnFlawlessParry.Broadcast(Defender, Attacker);
	}

	UE_LOG(LogTemp, Verbose, TEXT("[Stage3] impact %d defense for %s — Type: %d, Slice: %d → %d, %s"),
		   ImpactIndex, *Defender->GetName(), static_cast<int32>(Result.DefenseType),
		   BaseSlice, Result.FinalDamage, Match.bPerfect ? TEXT("PERFECT") : TEXT("normal"));
}

bool UActionExecutor::TryLuckDodge(AActor *Defender) const
{
	const UCharacterDataComponent *DefenderData = Defender ? Defender->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!DefenderData)
	{
		return false;
	}
	const float LuckNorm = DefenderData->GetEquipmentModifiedLuck();
	if (!LuckDodge::Rolls(LuckNorm, UBattleRandomSubsystem::FRand(this)))
	{
		return false;
	}

	// Placeholder pop-up until the combat HUD has floating text (Q-169).
	constexpr int32 LUCK_DODGE_MESSAGE_KEY = -1;
	constexpr float LUCK_DODGE_MESSAGE_SECONDS = 2.0f;
	UE_LOG(LogTemp, Log, TEXT("[LuckDodge] Lucky dodge! %s (chance %.1f%%)"),
		   *Defender->GetName(), LuckDodge::Chance(LuckNorm) * 100.0f);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(LUCK_DODGE_MESSAGE_KEY, LUCK_DODGE_MESSAGE_SECONDS, FColor::Yellow,
										 FString::Printf(TEXT("Lucky dodge! (%s)"), *Defender->GetName()));
	}
	return true;
}

void UActionExecutor::ApplyOneImpact(AActor *Attacker, AActor *Target, const FPendingDefenseContext &Context, int32 ImpactIndex,
									 bool bProjectileArrival)
{
	if (!CurrentExecutionContext.IsSet() || !Target)
	{
		return;
	}

	// Death guard — a prior impact this combo may have killed the target; mirror the old
	// loop's bTargetDied early-out so impacts after the kill don't apply.
	if (!IsTargetAlive(Target))
	{
		return;
	}

	// Successful dodge — no damage, no buildup, no ApplyHit (parity with the lumped dodge
	// skip). A FAILED dodge (attack too big) has bResolvedSuccess=false and ResolvedFinalDamage
	// = base → falls through to a normal hit.
	if (Context.bResolvedSuccess && Context.ResolvedDefenseType == EDefenseType::Dodge)
	{
		ImpactVisuals::SpawnForImpact(Target, EImpactOutcome::Dodge, GetCurrentSkillData(), Context.Element, bProjectileArrival); // B-369
		return;
	}

	const int32 HitCount = FMath::Max(1, Context.HitCount);

	// Bounds guard — Impact notifies must be authored 0..HitCount-1 (the authoring contract).
	// A stray index would read the wrong / no split — skip it loudly.
	if (ImpactIndex < 0 || ImpactIndex >= HitCount)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Stage2] impact index %d out of range (HitCount %d) for %s — skipping stray (authoring-contract violation)"),
			   ImpactIndex, HitCount, *Target->GetName());
		return;
	}

	// ResolvedFinalDamage is already this impact's reduced slice (ResolveImpactDefense or ApplyRemainingImpacts).
	const TArray<float> &Split = CurrentExecutionContext->ResolvedDamageSplit;
	const bool bUseSplit = (Split.Num() == HitCount) && Split.IsValidIndex(ImpactIndex);
	const int32 ImpactDamage = Context.ResolvedFinalDamage;

	// Status now distributes per-hit (parallel to damage), not all on hit 0 — each impact applies its
	// SHARE by the SAME fraction the damage slice uses above (Split[i]/100 when authored, else 1/HitCount).
	// Sum of shares ≈ the full BaseStatusBuildup. Block/parry reduce THIS hit's share (per-hit defense →
	// per-hit status); dodge already returned above. Single hit (HitCount==1) → fraction 1.0 → unchanged.
	const float BuildupFraction = bUseSplit ? (Split[ImpactIndex] / 100.0f) : (1.0f / FMath::Max(1, HitCount));
	int32 EffectiveBuildup = FMath::RoundToInt(Context.BaseStatusBuildup * BuildupFraction);
	// Guard (D-084): 50% through on normal timing, 30% on Perfect (the old block / parry shares).
	if (Context.bResolvedSuccess && GuardRules::IsGuard(Context.ResolvedDefenseType))
	{
		EffectiveBuildup = FMath::RoundToInt(EffectiveBuildup * GuardRules::GuardBuildupMultiplier(Context.bResolvedPerfect));
	}

	FActionHitInput Input;
	Input.Attacker = Attacker;
	Input.Target = Target;
	Input.ActionType = Context.ActionType;
	Input.BaseDamage = Context.bIgnoreDamage ? 0 : ImpactDamage; // B1: per-hit no-damage moment
	Input.GuardFactor = Context.ResolvedGuardFactor; // B-293d: the damage floor measures from the unguarded hit
	Input.bPerfectGuard = Context.bResolvedSuccess && Context.bResolvedPerfect && GuardRules::IsGuard(Context.ResolvedDefenseType); // S-27
	Input.bCanCrit = Context.bCanCrit;
	Input.Element = Context.Element;
	Input.InfusionLevel = Context.InfusionLevel;
	Input.SelectedSource = Context.SelectedSource;
	Input.BaseStatusBuildup = Context.bIgnoreStatus ? 0 : EffectiveBuildup; // B1: per-hit no-status moment
	// Per-hit physical type, now that status distributes per-hit (B0): each hit's nonzero status share must
	// carry its real PhysicalDamageType so a physical attack's bar-cap trigger resolves on EVERY hit, not
	// just hit 0 (was hit-0-only — harmless when later hits applied zero buildup; now they don't).
	Input.PhysicalDamageType = Context.PhysicalDamageType;
	Input.DealtTypeOverride = Context.DealtTypeOverride; // B-273b: an Ice hit stays Ice
	Input.ActionMods = CurrentExecutionContext->ActionMods;

	// Read before the hit: Context may be the PendingDefenses entry, which a death inside ApplyHit can remove.
	const bool bTakeDamageOutcomePending = Context.bTakeDamageOutcomePending;
	const float PendingAttackEnergyCost = Context.PendingAttackEnergyCost;
	const EDefenseType ResolvedDefenseType = Context.ResolvedDefenseType; // B-369
	const bool bResolvedSuccess = Context.bResolvedSuccess;
	const bool bResolvedPerfect = Context.bResolvedPerfect;
	const FCombatHitResult HitResult = ApplyHit(Input);

	// B-369 (Q-369): the impact's visual from its outcome, now that the crit is known (Context read above).
	ImpactVisuals::SpawnForImpact(Target, ImpactVisuals::OutcomeFor(ResolvedDefenseType, bResolvedSuccess, bResolvedPerfect, HitResult.bWasCritical),
								  GetCurrentSkillData(), Input.Element, bProjectileArrival);

	// B-042j3 (D-092 rule 8): the unguarded outcome fires once the hit is known: a hit the absorbers stopped
	// entirely is a hit, not damage, so its On Take Damage conditionals stay quiet. Not on a corpse either (as On Guard).
	if (bTakeDamageOutcomePending)
	{
		UDefenseSystem *DefenseSys = WoRFight::Get<UDefenseSystem>(this);
		const UCharacterDataComponent *TargetComp = IsValid(Target) ? Target->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (HitResult.DamageDealt > 0 && DefenseSys && TargetComp && TargetComp->bIsAlive)
		{
			DefenseSys->OnDefenseResolved.Broadcast(Target, Attacker, EDefenseType::None, false, ImpactIndex, PendingAttackEnergyCost);
		}
		else if (HitResult.DamageDealt <= 0)
		{
			UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] %s took no damage from impact %d (stopped): no On Take Damage (B-042j3)"),
				   *GetNameSafe(Target), ImpactIndex);
		}
	}

	// Incremental aggregation into the running PartialResult — spread across impact frames +
	// the close-time tail, instead of one synchronous loop.
	FActionResult &PartialResult = CurrentExecutionContext->PartialResult;
	PartialResult.TotalDamageDealt += HitResult.DamageDealt;
	PartialResult.DamagePerTarget.FindOrAdd(Target) += HitResult.DamageDealt;
	PartialResult.AffectedTargets.AddUnique(Target);
	if (HitResult.bWasCritical)
	{
		PartialResult.bWasCritical = true;
	}

	// Death — broadcast EXACTLY ONCE, at the killing impact. The death guard at the top
	// prevents any later impact from re-entering ApplyHit for this target, so bTargetDied
	// can only be true once.
	if (HitResult.bTargetDied)
	{
		PartialResult.bCausedDeath = true;
		OnTargetKilled.Broadcast(Attacker, Target);
	}
}

void UActionExecutor::ApplyDamageAfterDefense(
	AActor *Attacker,
	AActor *Target,
	const FPendingDefenseContext &Context,
	const FDefenseResult &DefenseResult)
{
	if (!CurrentExecutionContext.IsSet() || !Target)
	{
		return;
	}

	// Local mutable copy — callers pass a const-ref snapshot.
	FPendingDefenseContext Ctx = Context;
	Ctx.bTakeDamageOutcomePending = false; // B-042j3: the tail resolves no defense of its own; no stale deferred outcome

	// Whatever the window still expects lands one impact at a time (B-032d; B-032b retired the lumped tail). A
	// count-based window (an ability, an offensive spell) has landed its earlier impacts at their own moments; a
	// timer-close one (a support spell of several hits) lands every hit here, the same slices the lumped tail cut.
	ApplyRemainingImpacts(Attacker, Target, Ctx, DefenseResult);
}

void UActionExecutor::ApplyRemainingImpacts(AActor *Attacker, AActor *Target, FPendingDefenseContext &Ctx, const FDefenseResult &CloseResult)
{
	const int32 ImpactCount = FMath::Max(1, Ctx.HitCount);
	if (!CurrentExecutionContext.IsSet() || !Target || Ctx.ImpactsLanded >= ImpactCount)
	{
		return; // every impact already landed at its own moment
	}

	// No moment of their own is left for these impacts: the close's outcome (the window's press, or none on a
	// timeout) reduces each one's slice by the same share. Never Perfect, no luck roll (D-085 rolls at an impact).
	const float CloseShare = (CloseResult.bSuccess && Ctx.BaseDamage > 0)
								 ? static_cast<float>(CloseResult.FinalDamage) / Ctx.BaseDamage
								 : FULL_DAMAGE_SHARE;
	Ctx.ResolvedDefenseType = CloseResult.DefenseType;
	Ctx.bResolvedSuccess = CloseResult.bSuccess;
	Ctx.bResolvedPerfect = false;
	Ctx.bResolvedLuckDodge = false;
	Ctx.ResolvedGuardFactor = CloseShare; // B-293d: the floor measures from the unguarded hit
	Ctx.bResultResolved = true;

	UE_LOG(LogWoRCombat, Log, TEXT("[PerImpact] %s: impacts %d-%d of %d land at the window's close, one by one (defense %d, share %.2f)"),
		   *Target->GetName(), Ctx.ImpactsLanded, ImpactCount - 1, ImpactCount, static_cast<int32>(CloseResult.DefenseType), CloseShare);

	// Each impact's own no-damage / no-status flags (B1), not the last landed impact's: a spell's from the cast entry
	// the impact belongs to (SpellImpactPlan's arrival order), an ability's from its hit.
	const USpellData *ImpactSpell = Ctx.ActionType == EActionType::Spell ? Cast<USpellData>(GetCurrentSkillData()) : nullptr;
	// S-128: a hit on a defender (a count-based window) gets its word here too, from the close's outcome; a support
	// spell's timer-close hits (ExpectedImpacts 0) are no attack and get none.
	UDefenseSystem *AttemptReporter = Ctx.ExpectedImpacts > 0 ? GetDefenseSystem() : nullptr;
	const EDefenseAttemptResult CloseAttempt = UDefenseSystem::ClassifyAttempt(FDefenseInputMatch(), CloseResult.DefenseType, CloseResult.bSuccess);
	for (int32 Index = Ctx.ImpactsLanded; Index < ImpactCount; ++Index)
	{
		if (!CurrentExecutionContext.IsSet() || !IsTargetAlive(Target))
		{
			break; // a kill stops the rest, as at the impact frames (a kill can also end the action)
		}
		if (AttemptReporter)
		{
			AttemptReporter->ReportImpactAttempt(Target, Attacker, Index, UDefenseSystem::GetDefenseClockSeconds(this), CloseAttempt, 0.0f);
		}
		if (Ctx.ActionType == EActionType::Spell)
		{
			StashHitFlags(Ctx, CurrentExecutionContext->ResolvedCastFlags,
						  ImpactSpell ? SpellImpactPlan::CastEntryOfImpact(*ImpactSpell, Index) : INDEX_NONE);
		}
		else
		{
			StashHitFlags(Ctx, CurrentExecutionContext->ResolvedHitFlags, Index);
		}
		const int32 Slice = SpellImpactPlan::ImpactBaseSlice(Ctx.BaseDamage, ImpactCount, CurrentExecutionContext->ResolvedDamageSplit, Index);
		Ctx.ResolvedFinalDamage = FMath::RoundToInt(Slice * CloseShare);
		ApplyOneImpact(Attacker, Target, Ctx, Index);
	}
}

// ============================================================
// 7. ASYNC FINALIZATION
// ============================================================

void UActionExecutor::CheckAndFinalizeAsyncAction()
{
	if (!CurrentExecutionContext.IsSet())
	{
		return;
	}

	if (CurrentExecutionContext->AreAllDefensesResolved())
	{
		bAllDefensesResolved = true;
		TryFinalizeAsyncAction();
	}
}

void UActionExecutor::TryFinalizeAsyncAction()
{
	if (bWaitingForAnimationEnd)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] TryFinalize: waiting for animation"));
		return;
	}

	// No-pending fold (turn-hang fix): the bAllDefensesResolved bool is raised by a
	// window-CLOSE event (CheckAndFinalizeAsyncAction) or the no-animation dispatch
	// blocks — both of which a montage-carrying action that opens ZERO defense windows
	// never reaches (the dispatch block is gated on !bWaitingForAnimationEnd). Without
	// this, such an action (e.g. a deferred ritual with no resolving window) strands
	// finalize on gate 2 forever → turn hangs. Animation has already ended here (gate 1
	// passed), so raise the flag when nothing is pending — symmetric with the window path.
	if (CurrentExecutionContext.IsSet() && CurrentExecutionContext->AreAllDefensesResolved())
	{
		bAllDefensesResolved = true;
	}

	if (!bAllDefensesResolved)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] TryFinalize: waiting for defenses"));
		return;
	}

	// Hardening (return-skip fix): MontagePhase is the authoritative chain-progress
	// signal - finalize only once the chain has fully ended (Done) or never ran
	// (None: instant / validation-fail / no-animation paths). Guards against a stray
	// early unbind clearing bWaitingForAnimationEnd while a leg is still mid-chain.
	if (MontagePhase != EMontagePhase::Done && MontagePhase != EMontagePhase::None)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] TryFinalize: chain not complete (phase=%d)"),
			   (int32)MontagePhase);
		return;
	}

	FinalizeAsyncAction();
}

void UActionExecutor::FinalizeAsyncAction()
{
	if (!CurrentExecutionContext.IsSet())
	{
		return;
	}

	// Clear timeout timer + any pending telegraph timers (normally already fired by now, but
	// clear so none can fire into the next action).
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AsyncTimeoutHandle);
		World->GetTimerManager().ClearTimer(SpellRecoveryCutTimer);  // S-123
		for (FTimerHandle &H : TelegraphTimerHandles)
		{
			World->GetTimerManager().ClearTimer(H);
		}
	}
	TelegraphTimerHandles.Empty();
	PredictedImpacts.Reset();  // S-17b
	PredictedProjectileHits.Reset();

	// Get final result
	FActionResult FinalResult = CurrentExecutionContext->PartialResult;
	FAction Action = CurrentExecutionContext->Action;
	AActor *Executor = CurrentExecutionContext->Executor.Get();
	BringFallenHome(Executor); // S-40: also the cancel, the interrupt without a return animation and the timeout

	// Apply post-action effects (status effects, etc.)
	if (FinalResult.bSuccess && Executor)
	{
		// Apply Effects[] for any action type that carries them.
		// All three data assets (UAbilityData, USpellData, UWeaponAttackData)
		// expose Effects[] in the same shape after Job 2. Runs post-defense,
		// post-damage so Result.TotalDamageDealt / bWasCritical / bCausedDeath
		// are populated for OnHit / OnCrit / OnKill condition checks.
		TArray<FGatheredEffect> EffectsToApply; // carrier — each effect tagged with its def id + bundle index for per-definition ID packing
		FString SourceName;

		switch (Action.ActionType)
		{
		case EActionType::Ability:
			// Cluster 3: covers attacks (folded into Ability) — reads the merged pointer.
			if (USkillDataBase *Skill = ResolveActionSkill(Action))
			{
				EffectsToApply = Skill->GetAllEffectsGathered();
				SourceName = Skill->Name;
			}
			break;

		case EActionType::Spell:
			if (Action.SpellData)
			{
				EffectsToApply = Action.SpellData->GetAllEffectsGathered();
				SourceName = Action.SpellData->Name;
			}
			break;

		default:
			break;
		}

		if (EffectsToApply.Num() > 0)
		{
			// Resolve the cast's effective element for sweep-4's status-bar
			// manipulation effects (StatusIncrease / StatusDecrease). Spells
			// carry an inherent element; infusion overrides it. Abilities and
			// attacks only have an element when infused. Other (non-gauge-
			// manipulating) effect types stay element=Generic inside the loop
			// to preserve historical behaviour.
			ESpellElement ResolvedElement = ESpellElement::None;
			if (Action.ActionType == EActionType::Spell && Action.SpellData)
			{
				ResolvedElement = (Action.SelectedSource != EInfusionSourceOption::None)
									  ? GetElementForSourceOption(Executor, Action.SelectedSource)
									  : Action.SpellData->Element;
			}
			else if (Action.SelectedSource != EInfusionSourceOption::None)
			{
				ResolvedElement = GetElementForSourceOption(Executor, Action.SelectedSource);
			}

			// Physical type for the ability/attack authored-DoT branch — the skill's
			// own authored type (Cluster C; the weapon no longer carries one).
			EPhysicalDamageType ActionPhysicalType = EPhysicalDamageType::None;
			if (Action.ActionType != EActionType::Spell)
			{
				// Cluster C: read the ability/attack directly; the weapon no longer
				// carries the type. Spells stay None (handled elsewhere).
				const UAbilityData *AbilityData = Cast<UAbilityData>(Action.SkillData);
				ActionPhysicalType = AbilityData ? AbilityData->PhysicalDamageType : EPhysicalDamageType::None;
				if (ActionPhysicalType == EPhysicalDamageType::None)
				{
					UE_LOG(LogTemp, Warning, TEXT("ActionExecutor: authored-DoT action resolved PhysicalDamageType None — physical DoT trigger suppressed."));
				}
			}

			// Def-identity packing: each gathered effect carries its def id + bundle index,
			// so cast EffectIDs window per-definition (same def cast from any skill merges).
			// No per-skill SourceID needed.
			ApplySkillEffects(
				Executor,
				FinalResult.AffectedTargets,
				EffectsToApply,
				SourceName,
				FinalResult,
				FinalResult.bCausedDeath,
				ResolvedElement,
				Action.ActionType,
				ActionPhysicalType);
		}

		// Process post-cast by source (durability wear, etc.)
		if (Action.ActionType == EActionType::Spell && Action.SpellData)
		{
			ProcessPostCastBySource(Executor, Action.SpellData, Action.SpellSource, Action.SpellInfusionLevel);
		}
	}

	// Deferred infusion HP cost — deducted HERE, on the ALWAYS-RUN finalize path
	// (outside the bSuccess block above), so it pays on hit AND miss, mirroring the
	// commit path's unconditional charge. Runs after the infused effect, damage and
	// animation have resolved; a lethal cost kills the caster now, post-action.
	ApplyPendingInfusionHPCost(Executor);

	TakeOffGearEvolutionPassives(Executor, CurrentExecutionContext->GearEvolutionPassives); // B-357d: after the action's own effects, on every finalize path

	// Mark complete
	CurrentExecutionContext->bInProgress = false;

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Async action finalized - Success: %s, Damage: %d, Targets: %d"),
		   FinalResult.bSuccess ? TEXT("Yes") : TEXT("No"),
		   FinalResult.TotalDamageDealt,
		   FinalResult.AffectedTargets.Num());

	// Cache result for after return
	PendingFinalResult = FinalResult;
	Executor = CurrentExecutionContext->Executor.Get();

	// Clear context now (action is done, just waiting for return)
	CurrentExecutionContext.Reset();

	// Return already happened (W3): the montage chain's ReturnMontage (via
	// PlayReturnStep + warp) ran INSIDE the animation phase, before finalize —
	// bWaitingForAnimationEnd spanned it. There is no movement travel to wait
	// for and no component state to reset (SC-D), so finalize falls straight to
	// completion.
	CompleteAsyncActionFinal(Executor);
}

TArray<FGatheredEffect> UActionExecutor::PutOnGearEvolutionPassives(AActor *Actor, const FAction &Action)
{
	const ULoadoutComponent *Loadout = GetLoadoutComponent(Actor);
	USkillEffectManager *Effects = GetSkillEffectManager();
	if (!Loadout || !Effects)
	{
		return {};
	}
	TArray<FGatheredEffect> Passives = Loadout->GetGearEvolutionPassivesForAction(Action.ActionType, Action.SelectedSource, Action.GetChargeLevel());
	if (Passives.Num() > 0)
	{
		Effects->SwapEquipmentEffects(Actor, {}, Passives);
		UE_LOG(LogWoREffects, Log, TEXT("[ActionExecutor] %s: %s at charge %d gets %d gear evolution passive(s) (B-357d)"),
			   *Actor->GetName(), *Action.GetActionName(), Action.GetChargeLevel(), Passives.Num());
	}
	return Passives;
}

void UActionExecutor::TakeOffGearEvolutionPassives(AActor *Actor, const TArray<FGatheredEffect> &Passives)
{
	USkillEffectManager *Effects = GetSkillEffectManager();
	if (Actor && Effects && Passives.Num() > 0)
	{
		Effects->SwapEquipmentEffects(Actor, Passives, {});
	}
}

void UActionExecutor::CompleteAsyncActionFinal(AActor *Executor)
{
	// Settle facing — the action is fully done (montage → ReturnMontage →
	// return movement all complete); reassert the one rule so the actor ends
	// facing the nearest living enemy (arena center when none alive).
	if (Executor)
	{
		if (UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(GetWorld()))
		{
			Grid->UpdateActorFacing(Executor, CachedArenaCenter);
		}
	}

	// Snapshot the pending handles BEFORE the callback can re-enter. Execute below
	// can advance the turn and launch the next action (deferred fire), which sets
	// fresh PendingExecutionActor/CharData. Snapshot-compare lets the teardown null
	// only when no re-entrant action replaced them (mirrors the callback guard).
	AActor *ActorAtEntry = PendingExecutionActor;

	// Fire callback — one-shot latch guarantees exactly one completion per action,
	// so a double finalize (timeout failsafe + legitimate finalize) can neither
	// double-fire nor swallow the advance.
	if (!bAsyncCompletionFired)
	{
		bAsyncCompletionFired = true;
		// Execute synchronously advances the turn, which can launch the next action (deferred fire) and RE-BIND
		// AsyncActionCallback. Unbinding AFTER Execute would clobber that fresh binding — so capture a local,
		// clear the member, then run the local. The re-entrant binding then survives to its own finalize.
		FOnActionComplete PendingCallback = AsyncActionCallback;
		AsyncActionCallback.Unbind();
		if (PendingCallback.IsBound())
		{
			PendingCallback.Execute(PendingFinalResult);
		}
	}

	// Broadcast completion
	if (Executor)
	{
		OnAsyncActionCompleted.Broadcast(Executor, PendingFinalResult);
		OnActionCompleted.Broadcast(Executor, PendingFinalResult);
	}

	// Clear pending state — but only if a re-entrant deferred fire didn't already
	// replace the handle. If PendingExecutionActor != ActorAtEntry, a new action
	// owns it now; leave it for that action's own finalize (root fix: VFX/Cast on a
	// deferred ritual fire would otherwise read null here).
	if (PendingExecutionActor == ActorAtEntry)
	{
		PendingExecutionActor = nullptr;
		PendingExecutionCharData = nullptr;
	}
}

void UActionExecutor::OnAsyncActionTimeout()
{
	if (!CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress)
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] Async action timed out with %d pending defenses"),
		   CurrentExecutionContext->GetPendingCount());

	// Apply full damage to any remaining targets, their remaining impacts one by one (ApplyRemainingImpacts). Over a copy: a kill's OnTargetKilled
	// listeners may change PendingDefenses, and a ranged-for over a changing TMap asserts.
	TArray<FPendingDefenseContext> Remaining;
	CurrentExecutionContext->PendingDefenses.GenerateValueArray(Remaining);
	for (const FPendingDefenseContext &Context : Remaining)
	{
		if (!CurrentExecutionContext.IsSet())
		{
			return; // a kill ended the action (and its fight) on the way
		}

		// Create failed defense result (full damage)
		FDefenseResult FailedDefense;
		FailedDefense.bSuccess = false;
		FailedDefense.FinalDamage = Context.BaseDamage;

		ApplyDamageAfterDefense(
			Context.Attacker.Get(),
			Context.Target.Get(),
			Context,
			FailedDefense);
	}

	if (!CurrentExecutionContext.IsSet())
	{
		return;
	}
	CurrentExecutionContext->PendingDefenses.Empty();
	FinalizeAsyncAction();
}

void UActionExecutor::CancelAsyncAction()
{
	if (!CurrentExecutionContext.IsSet())
	{
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Cancelling async action"));

	// Clear timers (failsafe + any pending burst chain + any pending telegraph cues — a cancelled
	// action must not fire telegraphs for impacts that never land).
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AsyncTimeoutHandle);
		World->GetTimerManager().ClearTimer(SpellRecoveryCutTimer);  // S-123
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
		for (FTimerHandle &H : TelegraphTimerHandles)
		{
			World->GetTimerManager().ClearTimer(H);
		}
	}
	BurstSpawnQueue.Empty();
	TelegraphTimerHandles.Empty();
	PredictedImpacts.Reset();  // S-17b
	PredictedProjectileHits.Reset();
	ActiveBurstSpell = nullptr;

	// Unbind animation + notify spine bindings
	if (PendingExecutionActor)
	{
		UnbindActionAnimationEnd(PendingExecutionActor);
		UnbindCombatNotify(PendingExecutionActor);
		PendingExecutionActor = nullptr;
		PendingExecutionCharData = nullptr;
	}
	MontagePhase = EMontagePhase::None;
	PendingMontagePlayRate = 1.0f;
	bArmingRitual = false;
	ChainActor = nullptr; // teardown hygiene - drop the chain-owned handles
	ChainSkill = nullptr;

	// Close any open defense windows
	UDefenseSystem *DefenseSys = GetDefenseSystem();
	if (DefenseSys)
	{
		for (auto &Pair : CurrentExecutionContext->PendingDefenses)
		{
			if (Pair.Key.IsValid())
			{
				DefenseSys->CloseDefenseWindow(Pair.Key.Get());
			}
		}
	}

	// Mark failed
	CurrentExecutionContext->PartialResult.bSuccess = false;
	CurrentExecutionContext->PartialResult.ErrorMessage = TEXT("Action cancelled");

	FinalizeAsyncAction();
}

void UActionExecutor::ResetForCombat()
{
	AsyncActionCallback.Unbind();
	if (CurrentExecutionContext.IsSet())
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Reset: cancelling the action in flight"));
		// Resolving the windows now could reflect parry damage after the fight ended. An action cut off
		// by the fight ending pays no infusion HP cost (D-075).
		CurrentExecutionContext->PendingDefenses.Empty();
		CurrentExecutionContext->PendingInfusionHPCost = 0;
		CancelAsyncAction();
	}
	EndFallenHomeDash(); // S-40: a fallen actor still on its way lands now, not in the next fight

	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
	}
	BurstSpawnQueue.Empty();
	ActiveBurstSpell = nullptr;
	ActiveBurstCaster.Reset();
	ClearPendingSpellData();
	bHasGridPosition = false;
}

bool UActionExecutor::AllInterruptSucceeded() const
{
	if (!CurrentExecutionContext.IsSet())
	{
		return false;
	}
	const auto &Pending = CurrentExecutionContext->PendingDefenses;
	if (Pending.Num() == 0)
	{
		return false;
	}
	for (const auto &Pair : Pending)
	{
		const FPendingDefenseContext &Ctx = Pair.Value;
		if (!Ctx.bResultResolved)
		{
			return false; // not every defender has resolved this hit yet → don't abort
		}
		if (!GuardRules::StopsInterruptableHit(Ctx.ResolvedDefenseType, Ctx.bResolvedSuccess, Ctx.bResolvedPerfect && !Ctx.bResolvedLuckDodge))
		{
			return false; // any defender without a perfect defense → no abort, the attack continues
		}
	}
	return true; // every defender resolved AND Perfect Guarded the interrupt point (D-161, B-367b)
}

bool UActionExecutor::RecordChokeAndShouldAbort(AActor *Target, bool bDefended)
{
	if (!CurrentExecutionContext.IsSet())
	{
		return false;
	}
	FActionExecutionContext &Exec = *CurrentExecutionContext;
	Exec.ChokeOutcomes.Add(Target, bDefended);
	if (Exec.ChokeExpectedCount <= 0 || Exec.ChokeOutcomes.Num() < Exec.ChokeExpectedCount)
	{
		return false; // no active choke, or not every target has resolved this entry yet
	}
	for (const auto &O : Exec.ChokeOutcomes)
	{
		if (!O.Value)
		{
			return false; // some target failed to parry/dodge → no abort, the spell continues
		}
	}
	return true; // every target resolved AND Perfect Guarded the choke point (B-367b)
}

void UActionExecutor::InterruptAsyncAction(AActor *Attacker, USkillDataBase *Skill)
{
	if (!CurrentExecutionContext.IsSet())
	{
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Interrupt — every target perfectly defended an interrupt point; aborting the rest"));

	// 1. Stop further spawns + cue timers — no more hits/casts land.
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
		for (FTimerHandle &H : TelegraphTimerHandles)
		{
			World->GetTimerManager().ClearTimer(H);
		}
	}
	BurstSpawnQueue.Empty();
	TelegraphTimerHandles.Empty();
	PredictedImpacts.Reset();  // S-17b
	PredictedProjectileHits.Reset();
	ActiveBurstSpell = nullptr;

	// 2. Clear the pending contexts FIRST, then close their windows — so the close callbacks find no
	//    context and apply no tail (the aborted remainder must NOT land). The interruptable hit's own
	//    (parried) damage already applied at the resolve site before this call.
	TArray<AActor *> Defenders;
	TArray<TPair<AActor *, AActor *>> Flawless; // B-367 (D-161): defender, attacker
	TSet<TWeakObjectPtr<AActor>> ChokeFlawless = MoveTemp(CurrentExecutionContext->ChokeFlawless);
	CurrentExecutionContext->ChokeFlawless.Reset();
	for (auto &Pair : CurrentExecutionContext->PendingDefenses)
	{
		if (Pair.Key.IsValid())
		{
			Defenders.Add(Pair.Key.Get());
			// Ended through an interrupt point with every hit so far perfectly defended: a Flawless Parry.
			if (Pair.Value.FlawlessTally.EndAtInterrupt())
			{
				Flawless.Emplace(Pair.Key.Get(), Pair.Value.Attacker.Get());
			}
		}
		ChokeFlawless.Remove(Pair.Key); // a live context answered for itself
	}
	// A spell target whose window already closed after its choke arrival (ResolveSpellArrival recorded it).
	for (const TWeakObjectPtr<AActor> &Closed : ChokeFlawless)
	{
		if (Closed.IsValid())
		{
			Flawless.Emplace(Closed.Get(), Attacker);
		}
	}
	CurrentExecutionContext->PendingDefenses.Empty();
	if (UDefenseSystem *DefenseSys = GetDefenseSystem())
	{
		for (const TPair<AActor *, AActor *> &Parry : Flawless)
		{
			UE_LOG(LogTemp, Log, TEXT("[Defense] Flawless Parry at an interrupt point: %s against %s"), *GetNameSafe(Parry.Key),
				   *GetNameSafe(Parry.Value));
			DefenseSys->OnFlawlessParry.Broadcast(Parry.Key, Parry.Value);
		}
		for (AActor *D : Defenders)
		{
			DefenseSys->CloseDefenseWindow(D);
		}
	}

	// 3. Mark the action interrupted (defended).
	CurrentExecutionContext->PartialResult.bSuccess = false;
	CurrentExecutionContext->PartialResult.ErrorMessage = TEXT("Action interrupted (defended)");

	// 4. Recover. With a ReturnMontage: PlayReturnStep stops the skill montage and warps the attacker back
	//    — it sets CurrentChainMontage=ReturnMontage BEFORE the stop, so the skill-stop's spurious
	//    OnActionMontageEnded is ignored by the montage-identity guard; the ReturnMontage's own end drives
	//    FinishMontageChain → finalize (single finalize). Without one: unbind, hard-stop, finalize directly.
	if (Skill && Skill->ReturnMontage && Attacker)
	{
		PlayReturnStep(Attacker, Skill);
	}
	else
	{
		UnbindActionAnimationEnd(Attacker);
		UnbindCombatNotify(Attacker);
		if (UCombatAnimInstance *Anim = GetCombatAnimInstance(Attacker))
		{
			Anim->StopActionMontage();
		}
		FinalizeAsyncAction();
	}
}

bool UActionExecutor::IsAsyncActionInProgress() const
{
	return CurrentExecutionContext.IsSet() && CurrentExecutionContext->bInProgress;
}

const FActionExecutionContext *UActionExecutor::GetCurrentExecutionContext() const
{
	return CurrentExecutionContext.IsSet() ? &CurrentExecutionContext.GetValue() : nullptr;
}

// ============================================================
// 8. DEFENSE SYSTEM BINDING
// ============================================================

UDefenseSystem *UActionExecutor::GetDefenseSystem() const
{
	if (DefenseSystemRef)
	{
		return DefenseSystemRef;
	}

	UDefenseSystem *DefenseSys = WoRFight::Get<UDefenseSystem>(this);
	const_cast<UActionExecutor *>(this)->DefenseSystemRef = DefenseSys;
	return DefenseSys;
}

void UActionExecutor::BindDefenseSystemEvents()
{
	if (bDefenseEventsBound)
	{
		return;
	}

	UDefenseSystem *DefenseSys = GetDefenseSystem();
	UE_LOG(LogWoRCombat, Verbose, TEXT("[ActionExecutor] BindDefenseSystemEvents called - DefenseSys: %s"),
		   DefenseSys ? TEXT("VALID") : TEXT("NULL"));

	if (DefenseSys)
	{
		DefenseSys->OnDefenseWindowClosed.AddDynamic(this, &UActionExecutor::OnDefenseWindowClosed);
		bDefenseEventsBound = true;

		UE_LOG(LogWoRCombat, Log, TEXT("[ActionExecutor] Bound to DefenseSystem events - IsBound: %s"),
			   DefenseSys->OnDefenseWindowClosed.IsBound() ? TEXT("TRUE") : TEXT("FALSE"));
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("[ActionExecutor] DefenseSystem not yet available - will retry on first action"));
	}
}

void UActionExecutor::UnbindDefenseSystemEvents()
{
	UDefenseSystem *DefenseSys = GetDefenseSystem();
	if (DefenseSys)
	{
		DefenseSys->OnDefenseWindowClosed.RemoveDynamic(this, &UActionExecutor::OnDefenseWindowClosed);

		UE_LOG(LogTemp, Log, TEXT("[ActionExecutor] Unbound from DefenseSystem events"));
	}
	bDefenseEventsBound = false;
}

// ========================================
// EXECUTION - ITEM
// ========================================

FActionResult UActionExecutor::ExecuteItem(
	AActor *User,
	FCrystalId Id,
	const TArray<AActor *> &Targets)
{
	FActionResult Result;
	Result.Executor = User;
	Result.ActionType = EActionType::Item;

	if (!User)
	{
		Result.bSuccess = false;
		Result.ErrorMessage = TEXT("Invalid user");
		return Result;
	}

	// D-253: items are for the living, but for a Sapphire on a dead ally (the revive). Any other dead target is
	// refused here, before anything is spent (a use that reaches the item executor spends its charge even when
	// it fails, Q-060).
	for (AActor *ItemTarget : Targets)
	{
		// A character that is dead. A target that is not a character at all is a use that fails and spends (ET-54).
		const UCharacterDataComponent *ItemTargetComp = ItemTarget ? GetCharacterDataComponent(ItemTarget) : nullptr;
		if (ItemTargetComp && !ItemTargetComp->bIsAlive && !IsReviveOfDeadAlly(User, EActionType::Item, Id, ItemTarget))
		{
			Result.bSuccess = false;
			Result.ErrorMessage = TEXT("Target is dead");
			return Result;
		}
	}

	// === Find and use item slot in LoadoutComponent ===
	ULoadoutComponent *Loadout = GetLoadoutComponent(User);
	int32 ItemSlotIndex = -1;
	// B-313 (D-111, D-117): a party member's item comes from its own pouch, ready for battle or not:
	// the pouch is the only ledger, so an unready member must not use an item for free.
	const bool bFromPouch = Loadout && Loadout->UsesPouchItems();

	if (bFromPouch)
	{
		if (!Loadout->CanUseCarriedItem(Id))
		{
			Result.bSuccess = false;
			Result.ErrorMessage = TEXT("Item not in the pouch, or its tier band is used up this fight");
			return Result;
		}
	}
	else if (Loadout && Loadout->IsReadyForBattle())
	{
		// OBSOLETE (B-313): the loadout's item slots, for an actor with no pouch (enemies).
		// The raw slot index (ULoadoutComponent::UseItem takes it), not an index into the
		// usable-items list, which skips empty slots.
		const TArray<FItemLoadoutSlot> &ItemSlots = Loadout->GetActiveLoadout().ItemSlots;
		for (int32 i = 0; i < ItemSlots.Num(); ++i)
		{
			if (!ItemSlots[i].IsEmpty() && ItemSlots[i].CrystalId == Id)
			{
				ItemSlotIndex = i;
				break;
			}
		}

		if (ItemSlotIndex < 0)
		{
			Result.bSuccess = false;
			Result.ErrorMessage = TEXT("Item not in loadout or no uses remaining");
			return Result;
		}
	}

	// Delegate to ItemExecutor for full item handling
	UItemExecutor *ItemExec = GetItemExecutor();
	if (!ItemExec)
	{
		Result.bSuccess = false;
		Result.ErrorMessage = TEXT("ItemExecutor not available");
		return Result;
	}

	// Items don't cost energy
	Result.EnergySpent = 0;

	// Determine target (self if not specified)
	AActor *Target = Targets.Num() > 0 ? Targets[0] : User;

	// Execute through ItemExecutor
	if (Targets.Num() > 1)
	{
		FItemUseResult ItemResult = ItemExec->UseItemMultiTarget(User, Id, Targets);

		Result.bSuccess = ItemResult.bSuccess;
		Result.ErrorMessage = ItemResult.ErrorMessage;
		Result.TotalDamageDealt = ItemResult.DamageDealt;
		Result.TotalHealingDone = ItemResult.HealingDone;
		Result.StatusEffectsApplied = ItemResult.BuffsApplied + ItemResult.DebuffsRemoved;

		for (AActor *T : Targets)
		{
			Result.AffectedTargets.Add(T);
		}
	}
	else
	{
		FItemUseResult ItemResult = ItemExec->UseItem(User, Id, Target);

		Result.bSuccess = ItemResult.bSuccess;
		Result.ErrorMessage = ItemResult.ErrorMessage;
		Result.TotalDamageDealt = ItemResult.DamageDealt;
		Result.TotalHealingDone = ItemResult.HealingDone;
		Result.StatusEffectsApplied = ItemResult.BuffsApplied + ItemResult.DebuffsRemoved;
		Result.AffectedTargets.Add(Target);
	}

	// === Consume item use from loadout ===
	// Q-060 (B-201): a use that failed to land still spends its charge, like a missed
	// throw; the result keeps reporting the failure (B-060). B-611: a practice fight spends no item.
	if (UTrialRunSubsystem::IsPracticeFight(User))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Practice fight: %s keeps its use"), *ItemIdentity::GetDisplayName(Id));
	}
	else if (bFromPouch)
	{
		Loadout->UseCarriedItem(Id);
	}
	else if (Loadout && ItemSlotIndex >= 0)
	{
		Loadout->UseItem(ItemSlotIndex);
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Consumed 1 use from item slot %d"), ItemSlotIndex);
	}

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] %s used item %s - delegated to ItemExecutor"),
		   *User->GetName(), *ItemIdentity::GetDisplayName(Id));

	return Result;
}

// ========================================
// EXECUTION - DEFEND
// ========================================

FActionResult UActionExecutor::ExecuteDefend(AActor *Defender)
{
	FActionResult Result;
	Result.Executor = Defender;
	Result.ActionType = EActionType::Defend;
	Result.EnergySpent = 0;

	if (!Defender)
	{
		Result.bSuccess = false;
		Result.ErrorMessage = TEXT("Invalid defender");
		return Result;
	}

	// ET-20 (Q-S9): half damage taken until your next turn, not +50% of a Defense that is ~1% early on
	USkillEffectManager *StatusManager = GetSkillEffectManager();
	if (StatusManager)
	{
		FActiveSkillEffect DefendBuff = FActiveSkillEffect::CreateBuff(
			TEXT("Defending"),
			CombatConstants::DEFEND_EFFECT_ID,
			ESkillEffectType::ReduceDamageTaken,
			CombatConstants::DEFEND_DAMAGE_TAKEN_DOWN_PERCENT,
			CombatConstants::DEFEND_TURNS);

		StatusManager->ApplyEffect(Defender, DefendBuff, Defender, TEXT("Defend"), -1);
		Result.StatusEffectsApplied = 1;
	}

	Result.AffectedTargets.Add(Defender);
	Result.bSuccess = true;

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] %s is defending"), *Defender->GetName());

	return Result;
}
// ========================================
// POST-CAST PROCESSING
// ========================================

void UActionExecutor::ProcessPostCastBySource(AActor *Caster, USpellData *Spell, ESpellSource Source, int32 InfusionLevel)
{
	if (!Caster || !Spell)
		return;

	// Phase 4c: cost-bearing source paths (Ring crystal wear) MOVED to
	// ApplyCommitCosts. This function now handles only post-success consumption
	// (Item) and forward-looking placeholders (Evolution).
	switch (Source)
	{
	case ESpellSource::Innate:
		// No post-cast action; HP cost (if any) was paid at commit.
		break;

	case ESpellSource::RingCrystal:
		// Wear was applied at commit (ApplyCommitCosts). Nothing to do here.
		break;

	case ESpellSource::Evolution:
		// TODO Phase 6: Evolution-specific post-cast effects (if any beyond commit-time backlash)
		break;

	case ESpellSource::Item:
		// TODO: Consume spell item from inventory
		UE_LOG(LogTemp, Log, TEXT("[ActionExecutor] Spell item used - consumption not yet implemented"));
		break;

	case ESpellSource::WeaponCrystal:
		// Wear was applied at commit (ApplyCommitCosts). Nothing to do here.
		break;
	}
}

// ========================================
// DAMAGE APPLICATION
// ========================================

namespace
{
	/** The Target's ReflectType share of a hit, in percent, summed over its effects.
	 *  B-042j3 (D-092): a reflect with an element reflects hits of that element only; one without reflects every hit
	 *  of its kind (the three kinds are one GE, UWoRGE_Reflect, told apart by type tag and element like a Ward).
	 *  Read BEFORE the hit's damage is dealt: a hit that kills, or that Sapphire saves from, takes the target's
	 *  buffs (D-253), and that hit is still reflected (Q-032). */
	float GetReflectPercent(const USkillEffectManager *SEM, AActor *Target, ESkillEffectType ReflectType, ESpellElement HitElement)
	{
		float ReflectPercentSum = 0.0f;
		for (const FActiveSkillEffect &Reflect : SEM->GetEffectsByType(Target, ReflectType))
		{
			const bool bScoped = Reflect.Element != ESpellElement::None && Reflect.Element != ESpellElement::Generic;
			if (!bScoped || Reflect.Element == HitElement)
			{
				ReflectPercentSum += Reflect.GetStackedValue();
			}
		}
		return ReflectPercentSum;
	}

	/** Deals ReflectPercent of a hit's Damage back to the Attacker (GetReflectPercent, read before the hit). */
	void ReflectShareOfHit(AActor *Attacker, AActor *Target, float ReflectPercent, int32 Damage, const TCHAR *KindLabel)
	{
		if (!Attacker || ReflectPercent <= 0.0f)
		{
			return;
		}
		const float ReflectPct = ReflectPercent / CombatConstants::STAT_PERCENT_DIVISOR;
		const int32 Reflected = FMath::RoundToInt(Damage * ReflectPct);
		UCharacterDataComponent *AttackerComp = Attacker->FindComponentByClass<UCharacterDataComponent>();
		if (Reflected > 0 && AttackerComp)
		{
			AttackerComp->ServerTakeDamage(Reflected);
			UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] %s reflected %d%s damage back to %s"),
				   *Target->GetName(), Reflected, KindLabel, *Attacker->GetName());
		}
	}
}

FCombatHitResult UActionExecutor::ApplyHit(const FActionHitInput &Input)
{
	FCombatHitResult Result;
	Result.Target = Input.Target;

	if (!Input.Target)
	{
		return Result;
	}

	UE_LOG(LogTemp, Verbose,
		   TEXT("[ApplyHit] %s -> %s | ActionType=%s Hit=%s Base=%d Buildup=%d Inf=L%d"),  // S-90: Base, before defense and caps (was read as dealt)
		   Input.Attacker ? *Input.Attacker->GetName() : TEXT("null"),
		   *Input.Target->GetName(),
		   *UEnum::GetValueAsString(Input.ActionType),
		   *Input.GetHitKind().ToString(),
		   Input.BaseDamage,
		   Input.BaseStatusBuildup,
		   Input.InfusionLevel);

	UCharacterDataComponent *TargetComp = Input.Target->FindComponentByClass<UCharacterDataComponent>();

	// B-391b: what the damage number shows on every machine (neutral until the calculator says otherwise).
	float ShownElementMultiplier = 1.0f;
	EWoRDamageType ShownDamageType = Input.GetHitKind().DamageType;

	// Damage path — routes through UDamageCalculator so all Phase 1/2/2b math
	// (EActionType-driven stat selection, ActionMods, element interaction,
	// flat defense, grid modifiers, crit, BD multipliers) runs unchanged.
	if (Input.BaseDamage > 0 && TargetComp)
	{
		if (UDamageCalculator *DamageCalc = GetDamageCalculator())
		{
			FDamageCalculationInput DmgInput;
			DmgInput.BaseDamage = Input.BaseDamage;
			DmgInput.GuardFactor = Input.GuardFactor;
			DmgInput.ActionType = Input.ActionType;
			DmgInput.Element = Input.Element;
			DmgInput.DealtTypeOverride = Input.DealtTypeOverride; // B-273b: resistance by hit kind
			DmgInput.bCanCrit = Input.bCanCrit;
			DmgInput.bWasInfused = Input.InfusionLevel > 0;
			DmgInput.InfusionLevel = Input.InfusionLevel;
			DmgInput.ActionMods = Input.ActionMods;

			// Stage b2: authored per-skill scaling tiers from the live chain skill (the same
			// SpellData/SkillData whose BaseDamage seeded this impact). Empty array (every
			// un-authored skill) → no tier bonus → byte-identical to pre-b2.
			if (const USkillDataBase *ChainSkillData = GetCurrentSkillData())
			{
				// B-326 (D-119): an unmet requirement gives no scaling. Judged only for the actor using the skill: a
				// reaction or counter hit by someone else keeps the skill's scaling as before.
				const AActor *SkillUser = CurrentExecutionContext.IsSet() ? CurrentExecutionContext->Executor.Get() : nullptr;
				const bool bJudgeRequirement = !SkillUser || SkillUser == Input.Attacker;
				if (!bJudgeRequirement ||
					!WeaponRequirement::IsUnmetFactor(GetSkillRequirementFactor(Input.Attacker, ChainSkillData)))
				{
					DmgInput.StatScaling = ChainSkillData->StatScaling;
				}
				DmgInput.IgnoreDefensePercent = ChainSkillData->IgnoreDefensePercent;
			}

			const FDamageCalculationResult CalcResult = DamageCalc->CalculateDamage(Input.Attacker, Input.Target, DmgInput);

			Result.bWasCritical = CalcResult.bWasCritical;
			ShownElementMultiplier = CalcResult.ElementMultiplier;
			ShownDamageType = FWoRHitKind::FromPair(CalcResult.EffectiveElement, Input.PhysicalDamageType, Input.DealtTypeOverride).DamageType;

			// Absorb — runs after DamageCalculator (element/crit/defense resolved) and before
			// the HP drop, on a local FinalDamage copy (CalcResult stays const).
			int32 FinalDamage = CalcResult.FinalDamage;
			// B-042j (D-092): Ward, Shield and Barrier negate from what Guard and Defense left (Q-044e B), this
			// impact being one damage instance (Q-044f A). Before Absorb: negated damage isn't damage.
			int32 Negated = 0;
			if (UWoRTurnEffectTracker *Absorbers = Input.Target->FindComponentByClass<UWoRTurnEffectTracker>())
			{
				// B-064c: by hit kind, so a Water Ward doesn't catch an Ice hit (an Ice-keyed one does).
				Negated = Absorbers->AbsorbHit(FinalDamage, Input.Element, Input.PhysicalDamageType, Input.DealtTypeOverride);
				FinalDamage -= Negated;
			}
			if (USkillEffectManager *SEM = GetSkillEffectManager())
			{
				// AbsorbDamage — convert a percent of incoming damage to target EP.
				if (SEM->HasEffectOfType(Input.Target, ESkillEffectType::AbsorbDamage))
				{
					const float AbsorbPct = SEM->GetTotalStatModifier(Input.Target, ESkillEffectType::AbsorbDamage) / CombatConstants::STAT_PERCENT_DIVISOR;
					const int32 Absorbed = FMath::RoundToInt(FinalDamage * AbsorbPct);
					FinalDamage -= Absorbed;
					if (Absorbed > 0)
					{
						TargetComp->ServerGainEnergy(Absorbed);
						UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] %s absorbed %d damage as EP"),
							   *Input.Target->GetName(), Absorbed);
					}
				}

				FinalDamage = FMath::Max(0, FinalDamage);
			}

			// S-79 (Q-S79c)
			if (ACombatOrchestrator *Orchestrator = ACombatOrchestrator::FindCurrent(GetWorld()))  // S-90, S-91
			{
				FinalDamage = Orchestrator->CapBossTurnDamage(Input.Attacker, Input.Target, FinalDamage, TargetComp->MaxHP);
			}

			const int32 HPBefore = TargetComp->CurrentHP;
			// The target's reflects, read before the damage (GetReflectPercent): the generic one for any ActionType, the
			// physical one for abilities (attacks folded in, Cluster 3), the spell one for spells.
			const USkillEffectManager *ReflectSource = GetSkillEffectManager();
			const float GenericReflectPercent = ReflectSource ? GetReflectPercent(ReflectSource, Input.Target, ESkillEffectType::DamageReflect, Input.Element) : 0.0f;
			const ESkillEffectType KindReflectType = Input.ActionType == EActionType::Spell ? ESkillEffectType::ReflectSpellDamage : ESkillEffectType::ReflectPhysicalDamage;
			const bool bHasKindReflect = Input.ActionType == EActionType::Ability || Input.ActionType == EActionType::Spell;
			const float KindReflectPercent = (ReflectSource && bHasKindReflect) ? GetReflectPercent(ReflectSource, Input.Target, KindReflectType, Input.Element) : 0.0f;
			TargetComp->ServerTakeDamage(FinalDamage);
			// TODO: B-032c review — a Last Stand save inside ServerTakeDamage (CheckDeath raises HP)
			// makes this negative; OnDamageDealt / PartialResult then see it. Clamp once decided.
			Result.DamageDealt = HPBefore - TargetComp->CurrentHP;
			UE_LOG(LogTemp, Verbose, TEXT("[ApplyHit] %s -> %s dealt %d (HP %d -> %d)"), *GetNameSafe(Input.Attacker), *Input.Target->GetName(),
				   Result.DamageDealt, HPBefore, TargetComp->CurrentHP);  // S-90

			if (Negated > 0)
			{
				// B-042j2 (D-092 rule 7): what the absorbers stop is reported as On Guard. When the defender guarded the
				// impact itself, its outcome already fired (ResolveImpactDefense); otherwise the absorbers' stop is the guard.
				const bool bGuardedItself = Input.GuardFactor < 1.0f;
				UDefenseSystem *DefenseSys = WoRFight::Get<UDefenseSystem>(this);
				if (!bGuardedItself && DefenseSys && TargetComp->bIsAlive) // no On Guard on a corpse
				{
					DefenseSys->OnDefenseResolved.Broadcast(Input.Target, Input.Attacker, EDefenseType::Block, false, 0, 0.0f);
				}
				// Rule 8: a hit the absorbers stopped entirely is still a hit (the Hit event fires), not damage
				// (OnDamageDealt's damage reactions skip a 0).
				if (Result.DamageDealt <= 0)
				{
					WoRCombatEvents::Send(Input.Target, WoRTags::Event_Combat_Hit, Input.Attacker, 0.0f);
				}
			}

			// Reflect — bounce a percent of the HP the hit took back to the attacker, after the hit
			// lands (Q-032: an overkill reflects only the HP the target had; read before the hit so
			// a Last Stand save doesn't cancel it). The percents were read before the damage too.
			const int32 ReflectBase = FMath::Min(FinalDamage, HPBefore);
			ReflectShareOfHit(Input.Attacker, Input.Target, GenericReflectPercent, ReflectBase, TEXT(""));
			ReflectShareOfHit(Input.Attacker, Input.Target, KindReflectPercent, ReflectBase,
							  Input.ActionType == EActionType::Spell ? TEXT(" spell") : TEXT(" physical"));
		}
		else
		{
			// Q-031 = A: a missing DamageCalculator is a setup error; no "deal at least 1" fallback.
			UE_LOG(LogTemp, Error, TEXT("[ActionExecutor] DamageCalculator missing - hit damage not applied"));
		}

		if (!TargetComp->bIsAlive)
		{
			Result.bTargetDied = true;
		}

		// OnDamageDealt fires per-hit, so floating-number widgets,
		// hit-flash VFX, and any other listener see one event per hit landed.
		OnDamageDealt.Broadcast(Input.Attacker, Input.Target, Result.DamageDealt, Result.bWasCritical);
		if (UCombatPresentationComponent *Presentation = UCombatPresentationComponent::Find(Input.Target))
		{
			// S-27: the hit reaction, by the attacker's side; none on a Perfect Guard, 0 damage or a fall (the downed pose plays).
			const EHitReaction Side = Input.Attacker ? HitReaction::PickSide(Input.Target->GetActorForwardVector(), Input.Target->GetActorLocation(),
																			  Input.Attacker->GetActorLocation()) : EHitReaction::Front;
			const EHitReaction Reaction = HitReaction::Pick(Side, Result.DamageDealt, TargetComp->MaxHP, Result.bWasCritical, Input.GuardFactor < 1.0f,
															Input.bPerfectGuard, !TargetComp->bIsAlive);
			// B-231: every machine's damage numbers; B-391b: styled by the element multiplier and damage type.
			Presentation->SendHit(Result.DamageDealt, Result.bWasCritical, ShownElementMultiplier, ShownDamageType, Reaction);
		}
		OnElementDamageDealt.Broadcast(Input.Attacker, Input.Target, Result.DamageDealt, Result.bWasCritical, Input.Element);

		// DoubleHit — re-run ApplyHit once more at 50% damage when the attacker
		// has the effect and both sides survived the first hit (Q-032; a reflect can
		// kill the attacker). bIsDoubleHit guards against infinite recursion (second
		// invocation skips this block).
		const UCharacterDataComponent *AttackerComp =
			Input.Attacker ? Input.Attacker->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!Input.bIsDoubleHit && AttackerComp && AttackerComp->bIsAlive && TargetComp->bIsAlive)
		{
			if (USkillEffectManager *SEM = GetSkillEffectManager())
			{
				if (SEM->HasEffectOfType(Input.Attacker, ESkillEffectType::DoubleHit))
				{
					FActionHitInput SecondHit = Input;
					SecondHit.BaseDamage = FMath::Max(1, FMath::RoundToInt(Input.BaseDamage * CombatConstants::DOUBLE_HIT_DAMAGE_FRACTION));
					SecondHit.bIsDoubleHit = true;
					UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] DoubleHit on %s — second hit %d dmg"),
						   *Input.Attacker->GetName(), SecondHit.BaseDamage);
					// B-067: the second hit counts toward this hit's total and its kill (were dropped).
					const FCombatHitResult SecondResult = ApplyHit(SecondHit);
					Result.DamageDealt += SecondResult.DamageDealt;
					Result.bTargetDied |= SecondResult.bTargetDied;
				}
			}
		}
	}

	// Buildup path — manager resolves the trigger type internally from the hit
	// kind via BarCapTriggerResolver (B-273b: an Ice hit breaks on the Ice row). Manager
	// also runs the attacker StatusMultiplier amplification (Spirit-driven via
	// CalculateStatusMultiplier) and the per-type resistance reduction.
	if (Input.BaseStatusBuildup > 0)
	{
		UStatusBuildupManager *BuildupManager = WoRFight::Get<UStatusBuildupManager>(this);
		if (BuildupManager)
		{
			BuildupManager->AddStatusBuildupForHit(
				Input.Attacker,
				Input.Target,
				static_cast<float>(Input.BaseStatusBuildup),
				Input.GetHitKind());
		}
	}

	return Result;
}

FCombatHitResult UActionExecutor::ApplyDamage(
	AActor *Attacker,
	AActor *Target,
	int32 BaseDamage,
	ESpellElement Element,
	bool bCanCrit)
{
	// B-032: one hit path. A damage-only hit through ApplyHit (no buildup, no infusion), so it gets the
	// same absorb, reflect and DoubleHit as every combat hit. ActionMods + ActionType come from the
	// running action when there is one (Reality + Evolution + future buffs).
	FActionHitInput Hit;
	Hit.Attacker = Attacker;
	Hit.Target = Target;
	Hit.BaseDamage = BaseDamage;
	Hit.Element = Element;
	Hit.bCanCrit = bCanCrit;
	if (CurrentExecutionContext.IsSet())
	{
		Hit.ActionMods = CurrentExecutionContext->ActionMods;
		Hit.ActionType = CurrentExecutionContext->Action.ActionType;
	}
	return ApplyHit(Hit);
}

// ========================================
// UTILITY
// ========================================

USkillEffectManager *UActionExecutor::GetSkillEffectManager() const
{
	if (!SkillEffectManagerRef)
	{
		if (UGameInstance *GI = Cast<UGameInstance>(GetGameInstance()))
		{
			const_cast<UActionExecutor *>(this)->SkillEffectManagerRef =
				WoRFight::Get<USkillEffectManager>(GI);
		}
	}
	return SkillEffectManagerRef;
}

UDamageCalculator *UActionExecutor::GetDamageCalculator() const
{
	if (UGameInstance *GI = GetGameInstance())
	{
		return GI->GetSubsystem<UDamageCalculator>();
	}
	return nullptr;
}

bool UActionExecutor::IsTargetAlive(AActor *Target) const
{
	if (!Target)
		return false;

	UCharacterDataComponent *Comp = GetCharacterDataComponent(Target);
	return Comp && Comp->bIsAlive;
}

bool UActionExecutor::IsReviveOfDeadAlly(AActor *User, EActionType ActionType, const FCrystalId &Item, AActor *Target) const
{
	if (!User || !Target || ActionType != EActionType::Item || ItemIdentity::GetItemEffectType(Item) != EItemEffectType::DefyDeath)
	{
		return false;
	}
	const UCharacterDataComponent *TargetComp = GetCharacterDataComponent(Target);
	const UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(GetGameInstance());
	if (!TargetComp || TargetComp->bIsAlive || !TurnMgr)
	{
		return false;
	}
	const int32 UserTeam = TurnMgr->GetActorTeam(User);
	return UserTeam != INDEX_NONE && UserTeam == TurnMgr->GetActorTeam(Target);
}

TArray<AActor *> UActionExecutor::FilterValidTargets(const TArray<AActor *> &Targets) const
{
	TArray<AActor *> ValidTargets;
	for (AActor *Target : Targets)
	{
		if (IsTargetAlive(Target))
		{
			ValidTargets.Add(Target);
		}
	}
	return ValidTargets;
}

// ========================================
// INTERNAL HELPERS
// ========================================

UCharacterDataComponent *UActionExecutor::GetCharacterDataComponent(AActor *Actor) const
{
	if (!Actor)
		return nullptr;
	return Actor->FindComponentByClass<UCharacterDataComponent>();
}

UCharacterData *UActionExecutor::GetCharacterData(AActor *Actor) const
{
	UCharacterDataComponent *Comp = GetCharacterDataComponent(Actor);
	return Comp ? Comp->CharacterData : nullptr;
}

bool UActionExecutor::SpendEnergy(AActor *Actor, int32 Amount)
{
	if (Amount <= 0)
		return true;

	UCharacterDataComponent *Comp = GetCharacterDataComponent(Actor);
	if (!Comp)
		return false;

	// Pays from spendable EP: CurrentEP (Broken Darkness and regenerating EP alike) minus what
	// Silenced seals (D-038).
	if (GetSpendableEP(Actor) < Amount)
		return false;

	// B-043a: as an Instant cost GE when wor.Costs.UseGAS is on; the same ServerSpendEnergy either way.
	if (!WoRCosts::TryPayEnergy(Actor, Amount))
	{
		Comp->ServerSpendEnergy(Amount);
	}
	return true;
}

bool UActionExecutor::PayActionEnergy(AActor *Actor, const FAction &Action, int32 Amount)
{
	// Exactly once: the ability pays it, or (nothing paid) the old call does.
	return WoRSkillAbilities::CommitCostThroughAbility(Actor, Action, Amount) || SpendEnergy(Actor, Amount);
}

// ========================================
// ANIMATION/VFX STUBS
// ========================================

void UActionExecutor::PlaySpellAnimation(AActor *Caster, USpellData *Spell, float SpellSize, const FActionStatModifiers &ActionMods)
{
	if (!Caster || !Spell)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] PlaySpellAnimation - Invalid caster or spell"));
		return;
	}

	// D2 reader switch: SkillMontage is the unified field (PostLoad mirrored
	// CastAnimation into it, so playback is byte-identical).
	if (!Spell->SkillMontage)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] PlaySpellAnimation - No SkillMontage on %s"),
			   *Spell->Name);
		return;
	}

	// Play rate = BaseAnimSpeed × GetEffectiveSpellSpeed() (Pattern P, cluster 5g — stat ×1.5
	// clamped ALONE, gear/stone/transient multiply toward the ×2.0 ceiling) × per-action ActionMods.
	// BaseAnimSpeed (montage authoring) and ActionMods stay at the call site.
	// TODO(docs/Design/RealTimeDefenseRework.md): SpellSpeed's COMBAT effect (shrinking the
	// defender's reaction window) is still unwired — this speeds the cast animation only.
	float PlayRate = Spell->BaseAnimSpeed;
	if (UCharacterDataComponent *CasterComp = GetCharacterDataComponent(Caster))
	{
		PlayRate *= CasterComp->GetEffectiveSpellSpeed();
	}
	PlayRate = ActionMods.ApplyTo(PlayRate, ESubStat::SpellSpeed);
	PlayRate = FMath::Max(0.1f, PlayRate);

	BeginMontageChain(Caster, Spell, PlayRate);

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Playing spell animation %s at %.2fx"),
		   *Spell->SkillMontage->GetName(), PlayRate);
}

void UActionExecutor::SpawnSpellVFX(AActor *Caster, USpellData *Spell, float SpellSize, const TArray<AActor *> &ExplicitTargets, int32 Damage)
{
	if (!Caster || !Spell)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] SpawnSpellVFX - Invalid caster or spell"));
		return;
	}

	bool bIsBD = UBrokenDarknessManager::IsInBDForm(Caster);

	float FinalImpactRadius = Spell->BaseSize * Spell->HitboxRatio * SpellSize;
	float FinalVisualScale = Spell->BaseSize * SpellSize;

	// Use explicit targets if provided, otherwise get from context
	TArray<AActor *> Targets;
	if (ExplicitTargets.Num() > 0)
	{
		Targets = ExplicitTargets;
	}
	else if (CurrentExecutionContext.IsSet())
	{
		for (const auto &Pair : CurrentExecutionContext->PendingDefenses)
		{
			if (Pair.Value.Target.IsValid())
			{
				Targets.Add(Pair.Value.Target.Get());
			}
		}
	}

	int32 FinalDamage = (Damage > 0) ? Damage : (CurrentExecutionContext.IsSet() ? CurrentExecutionContext->PartialResult.BaseDamageBeforeDefense : 0);

	SpawnSpellDelivery(Caster, Targets, Spell, FinalImpactRadius, FinalVisualScale, FinalDamage, bIsBD);
}

void UActionExecutor::SpawnSpellDelivery(
	AActor *Caster,
	const TArray<AActor *> &Targets,
	USpellData *Spell,
	float FinalImpactRadius,
	float FinalVisualScale,
	int32 FinalDamage,
	bool bIsBrokenDarkness)
{
	if (!Spell)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] SpawnSpellDelivery - No spell data"));
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] SpawnSpellDelivery - Type=%d, Targets=%d, Radius=%.2f"),
		   (int32)Spell->DeliveryType, Targets.Num(), FinalImpactRadius);
	// Check if offensive or supportive spell
	bool bIsOffensive = (Spell->TargetType == ETargetType::Enemy);

	if (!bIsOffensive)
	{
		// Self/Ally spells - spawn VFX, apply healing/buff directly (no defense)
		SpawnSupportSpellEffect(Caster, Targets, Spell, PendingResolvedElement, FinalVisualScale, bIsBrokenDarkness);
		return;
	}

	switch (Spell->DeliveryType)
	{
	case ESpellDeliveryType::Projectile:
		// Spawn projectile actor for each target
		for (AActor *Target : Targets)
		{
			SpawnProjectileActor(Caster, Target, Spell, FinalImpactRadius, FinalVisualScale, FinalDamage, bIsBrokenDarkness, PendingResolvedElement);
		}
		break;

	case ESpellDeliveryType::AOE:
		// Spawn VFX at each target, open defense window immediately
		for (AActor *Target : Targets)
		{
			SpawnAOEEffect(Caster, Target, Spell, PendingResolvedElement, FinalImpactRadius, FinalVisualScale, FinalDamage, bIsBrokenDarkness);
		}
		break;

	case ESpellDeliveryType::Instant:
		// No travel time, immediate resolution
		for (AActor *Target : Targets)
		{
			ResolveInstantSpell(Caster, Target, Spell, PendingResolvedElement, FinalImpactRadius, FinalDamage, bIsBrokenDarkness);
		}
		break;
	}
}

void UActionExecutor::SpawnSupportSpellEffect(
	AActor *Caster,
	const TArray<AActor *> &Targets,
	USkillDataBase *Skill,
	ESpellElement InElement,
	float FinalVisualScale,
	bool bIsBrokenDarkness)
{
	FWoRSpellResolve Resolve;
	Resolve.Kind = EWoRSpellResolveKind::Support;
	Resolve.Caster = Caster;
	Resolve.Targets = Targets;
	Resolve.Skill = Skill;
	Resolve.Element = InElement;
	Resolve.VisualScale = FinalVisualScale;
	Resolve.bIsBrokenDarkness = bIsBrokenDarkness;
	RouteSpellResolve(Resolve); // B-043e: through the skill's ability when it runs the action
}

void UActionExecutor::ResolveSupportSpellEffect(
	AActor *Caster,
	const TArray<AActor *> &Targets,
	USkillDataBase *Skill,
	ESpellElement InElement,
	float FinalVisualScale,
	bool bIsBrokenDarkness)
{
	// Loose SpellVFX is USpellData-only; non-spell skills have no support VFX
	// fallback yet (the VFXArray path is future work — same pattern as the
	// other spawners' loose-field handling).
	const USpellData *AsSpell = Cast<USpellData>(Skill);
	UNiagaraSystem *SupportVFX = AsSpell ? AsSpell->SpellVFX : nullptr;
	for (AActor *Target : Targets)
	{
		// Spawn VFX at target
		if (SupportVFX)
		{
			FHybridSpellColorData Colors = UHybridSpellColors::GetInfusionColors(InElement, bIsBrokenDarkness);

			UNiagaraComponent *NiagaraComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				GetWorld(),
				SupportVFX,
				Target->GetActorLocation(),
				FRotator::ZeroRotator,
				FVector(FinalVisualScale),
				true, true);

			if (NiagaraComp)
			{
				NiagaraComp->SetColorParameter(FName("CoreColor"), Colors.PrimaryColor);
			}
		}

		// Apply healing/buff directly - no defense window
		// Healing/buffs handled by existing ExecuteSpell logic
	}

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Support spell VFX spawned for %d targets"), Targets.Num());
}

void UActionExecutor::SpawnProjectileActor(
	AActor *Caster,
	AActor *Target,
	USkillDataBase *Skill,
	float FinalImpactRadius,
	float FinalVisualScale,
	int32 FinalDamage,
	bool bIsBrokenDarkness,
	ESpellElement InResolvedElement,
	const FSkillCastEntry *Entry,
	int32 CastEntryIndex)
{
	if (!Caster || !Target || !Skill)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] SpawnProjectileActor - Invalid parameters"));
		return;
	}

	// Check for projectile class — the Cast entry's class wins when set (D6);
	// null entry class = executor default, as today.
	TSubclassOf<ASkillProjectile> ProjectileClass =
		(Entry && Entry->ProjectileClass) ? Entry->ProjectileClass : DefaultProjectileClass;
	if (!ProjectileClass)
	{
		// Fallback to base class if no BP assigned
		ProjectileClass = ASkillProjectile::StaticClass();
	}

	// Spawn projectile
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Caster;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ASkillProjectile *Projectile = GetWorld()->SpawnActor<ASkillProjectile>(
		ProjectileClass,
		Caster->GetActorLocation(),
		FRotator::ZeroRotator,
		SpawnParams);

	if (Projectile)
	{
		// 1. Assign VFX assets FIRST — D5/D6 reader switch: muzzle/impact from
		// the VFXArray's role entries (loose fields as fallback, SC5); trail
		// from the Cast entry (loose SpellVFX as fallback, SC3).
		// Loose VFX fields live on USpellData (deprecated). Spells fall back to
		// them; non-spell skills (AsSpell == null) have no loose fields and rely
		// on the VFXArray role entries / Cast-entry Trail instead.
		USpellData *AsSpell = Cast<USpellData>(Skill);
		const FSkillVFXEntry *MuzzleEntry = GetVFXEntryByRole(Skill, EVFXRole::Muzzle);
		const FSkillVFXEntry *ImpactEntry = GetVFXEntryByRole(Skill, EVFXRole::Impact);
		// B-394 (D-170): the cast flash's source (weapon / adapter-type default / Generic preference); the skill's own
		// muzzle when that source has nothing authored.
		const TSoftObjectPtr<UNiagaraSystem> SkillMuzzle =
			MuzzleEntry ? MuzzleEntry->VFX : TSoftObjectPtr<UNiagaraSystem>(AsSpell ? AsSpell->MuzzleVFX : nullptr);
		const FAction *CastAction = (CurrentExecutionContext.IsSet() && CurrentExecutionContext->Executor.Get() == Caster)
										? &CurrentExecutionContext->Action
										: nullptr;
		const FCastVisualChoice CastChoice = CastVisuals::ResolveForCaster(Caster, CastAction, AsSpell != nullptr, SkillMuzzle);
		UE_LOG(LogWoR, Verbose, TEXT("[CastVFX] %s projectile: %s"), *GetNameSafe(Caster), *CastVisuals::GetChoiceString(CastChoice));
		Projectile->SetVFXAssets(
			WoRHitchLog::LoadNoted(CastChoice.VFX, TEXT("cast flash")),
			Entry ? WoRHitchLog::LoadNoted(Entry->Trail, TEXT("projectile trail")) : (AsSpell ? AsSpell->SpellVFX : nullptr),
			ImpactEntry ? WoRHitchLog::LoadNoted(ImpactEntry->VFX, TEXT("impact")) : (AsSpell ? AsSpell->ImpactVFX : nullptr));

		// 2. Initialize with combat data (entry overload feeds the entry's
		// delivery/speed values; legacy feeds the loose fields)
		if (Entry)
		{
			Projectile->InitializeProjectile(
				*Entry, Skill, Caster, Target,
				FinalImpactRadius, FinalVisualScale, FinalDamage, CastEntryIndex, InResolvedElement);
		}
		else
		{
			// Loose (no-entry) path is spell-only — AsSpell is non-null here.
			Projectile->InitializeProjectile(
				AsSpell, Caster, Target,
				FinalImpactRadius, FinalVisualScale, FinalDamage, InResolvedElement);
		}

		// 3. Bind to events
		Projectile->OnSkillImpact.AddDynamic(this, &UActionExecutor::OnProjectileImpact);
		Projectile->OnSkillDodged.AddDynamic(this, &UActionExecutor::OnProjectileDodged);

		// 4. Launch (activates VFX and starts movement)
		Projectile->Launch();
		OnProjectileLaunched.Broadcast(Caster, Projectile); // B-371: the camera's Cast shot
		const float FlightSpeed = Entry ? Entry->ProjectileSpeed : Skill->ProjectileSpeed;
		if (FlightSpeed > 0.0f)
		{
			// S-17. shortcut: a straight flight at launch speed; a projectile that curves or changes speed lands off its cue.
			const float FlightSeconds = FVector::Dist(Projectile->GetActorLocation(), Target->GetActorLocation()) / FlightSpeed;  // S-112: from the hand
			ScheduleDefenseCue(Target, FlightSeconds);
			if (const UWorld *World = GetWorld())
			{
				PredictedProjectileHits.Add(Target, World->GetTimeSeconds() + FlightSeconds);  // S-17c
				UE_LOG(LogWoRCombat, Log, TEXT("[DefenseCue] %s projectile at %s: arrival due in %.2f s"), *Caster->GetName(), *Target->GetName(), FlightSeconds);
			}
		}
		// B-231b: the clients fly a cosmetic copy (the executor runs on the server only).
		if (UCombatPresentationComponent *Presentation = UCombatPresentationComponent::Find(Caster))
		{
			Presentation->SendProjectile(*Projectile);
		}

		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Spawned projectile toward %s (Type=%d, Speed=%.1f)"),
			   *Target->GetName(), (int32)(Entry ? Entry->DeliveryType : Skill->DeliveryType),
			   Entry ? Entry->ProjectileSpeed : Skill->ProjectileSpeed);
	}
}

void UActionExecutor::SpawnAOEEffect(
	AActor *Caster,
	AActor *Target,
	USkillDataBase *Skill,
	ESpellElement InElement,
	float FinalImpactRadius,
	float FinalVisualScale,
	int32 FinalDamage,
	bool bIsBrokenDarkness,
	const FSkillCastEntry *Entry,
	int32 CastEntryIndex)
{
	if (!Target || !Skill)
	{
		return;
	}
	FWoRSpellResolve Resolve;
	Resolve.Kind = EWoRSpellResolveKind::AOE;
	Resolve.Caster = Caster;
	Resolve.Target = Target;
	Resolve.Skill = Skill;
	Resolve.Element = InElement;
	Resolve.ImpactRadius = FinalImpactRadius;
	Resolve.VisualScale = FinalVisualScale;
	Resolve.Damage = FinalDamage;
	Resolve.bIsBrokenDarkness = bIsBrokenDarkness;
	Resolve.Entry = Entry;
	Resolve.CastEntryIndex = CastEntryIndex;
	RouteSpellResolve(Resolve); // B-043e: through the skill's ability when it runs the action
}

void UActionExecutor::ResolveAOEEffect(
	AActor *Caster,
	AActor *Target,
	USkillDataBase *Skill,
	ESpellElement InElement,
	float FinalImpactRadius,
	float FinalVisualScale,
	int32 FinalDamage,
	bool bIsBrokenDarkness,
	const FSkillCastEntry *Entry,
	int32 CastEntryIndex)
{
	if (!Target || !Skill)
	{
		return;
	}

	FVector SpawnLocation = Target->GetActorLocation();

	// Get colors for VFX
	FHybridSpellColorData Colors = UHybridSpellColors::GetInfusionColors(InElement, bIsBrokenDarkness);

	// Ground visual — entry path: the entry's Trail (doubles as the AOE
	// visual, as the loose SpellVFX does today); legacy: loose SpellVFX
	// (USpellData-only — non-spell skills have no loose fallback).
	const USpellData *AsSpell = Cast<USpellData>(Skill);
	UNiagaraSystem *GroundVFX = Entry ? WoRHitchLog::LoadNoted(Entry->Trail, TEXT("ground effect")) : (AsSpell ? AsSpell->SpellVFX : nullptr);

	// Spawn VFX at target location
	if (GroundVFX)
	{
		UNiagaraComponent *NiagaraComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			GroundVFX,
			SpawnLocation,
			FRotator::ZeroRotator,
			FVector(FinalVisualScale),
			true, // bAutoDestroy
			true, // bAutoActivate
			ENCPoolMethod::None,
			true // bPreCullCheck
		);

		// Apply element colors
		if (NiagaraComp)
		{
			NiagaraComp->SetColorParameter(FName("CoreColor"), Colors.PrimaryColor);
			NiagaraComp->SetColorParameter(FName("EdgeColor"), Colors.BlendedColor);
			NiagaraComp->SetColorParameter(FName("TrailColor"), Colors.SecondaryColor);
		}
	}

	// AOE resolution = NOW (the Cast notify). No travel, so this dispatch IS the impact moment.
	// Resolve THIS defender per-impact against the count-based window the gate opened at action start
	// (ExpectedImpacts=1): read the cast-entry defense difficulty, apply the single full-damage impact,
	// and close. Shared with Instant and projectiles via ResolveSpellArrival — the AOE "arrival" is here, now.
	UDefenseSystem *DefenseSys = GetDefenseSystem();
	if (ResolveSpellArrival(Target, CastEntryIndex, Caster, Skill, TEXT("AOE")))
	{
		return;
	}

	// No count-based window: a support spell's hits land at its window's close. A missing
	// DefenseSystem is a setup error (Q-031 = A): no undefended damage.
	if (!DefenseSys)
	{
		UE_LOG(LogTemp, Error, TEXT("[ActionExecutor] DefenseSystem missing - AOE damage not applied"));
	}
}

void UActionExecutor::ResolveInstantSpell(
	AActor *Caster,
	AActor *Target,
	USkillDataBase *Skill,
	ESpellElement InElement,
	float FinalImpactRadius,
	int32 FinalDamage,
	bool bIsBrokenDarkness,
	const FSkillCastEntry *Entry,
	int32 CastEntryIndex)
{
	if (!Target || !Skill)
	{
		return;
	}
	FWoRSpellResolve Resolve;
	Resolve.Kind = EWoRSpellResolveKind::Instant;
	Resolve.Caster = Caster;
	Resolve.Target = Target;
	Resolve.Skill = Skill;
	Resolve.Element = InElement;
	Resolve.ImpactRadius = FinalImpactRadius;
	Resolve.Damage = FinalDamage;
	Resolve.bIsBrokenDarkness = bIsBrokenDarkness;
	Resolve.Entry = Entry;
	Resolve.CastEntryIndex = CastEntryIndex;
	RouteSpellResolve(Resolve); // B-043e: through the skill's ability when it runs the action
}

void UActionExecutor::ResolveInstantSpellEffect(
	AActor *Caster,
	AActor *Target,
	USkillDataBase *Skill,
	ESpellElement InElement,
	float FinalImpactRadius,
	int32 FinalDamage,
	bool bIsBrokenDarkness,
	const FSkillCastEntry *Entry,
	int32 CastEntryIndex)
{
	if (!Target || !Skill)
	{
		return;
	}

	// Get colors for VFX
	FHybridSpellColorData Colors = UHybridSpellColors::GetInfusionColors(InElement, bIsBrokenDarkness);

	// Visual — entry path: the entry's Trail; legacy: loose SpellVFX
	// (USpellData-only — non-spell skills have no loose fallback).
	const USpellData *AsSpell = Cast<USpellData>(Skill);
	UNiagaraSystem *InstantVFX = Entry ? WoRHitchLog::LoadNoted(Entry->Trail, TEXT("instant effect")) : (AsSpell ? AsSpell->SpellVFX : nullptr);

	// Spawn VFX at target immediately
	if (InstantVFX)
	{
		UNiagaraComponent *NiagaraComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			InstantVFX,
			Target->GetActorLocation(),
			FRotator::ZeroRotator,
			FVector(1.f),
			true,
			true);

		if (NiagaraComp)
		{
			NiagaraComp->SetColorParameter(FName("CoreColor"), Colors.PrimaryColor);
			NiagaraComp->SetColorParameter(FName("EdgeColor"), Colors.BlendedColor);
		}
	}

	// Instant resolution = NOW (the Cast notify). No travel, so this dispatch IS the impact moment.
	// Instant is now DEFENDABLE per-impact (all three defenses, Hard difficulty): resolve THIS defender
	// against the count-based window the gate opened at action start (ExpectedImpacts=1), read the
	// cast-entry defense difficulty, apply the single full-damage impact through the defense, and close.
	// Shared with AOE and projectiles via ResolveSpellArrival — the Instant "arrival" is here, now.
	UDefenseSystem *DefenseSys = GetDefenseSystem();
	if (ResolveSpellArrival(Target, CastEntryIndex, Caster, Skill, TEXT("Instant")))
	{
		return;
	}

	// No count-based window: a support spell's hits land at its window's close. A missing
	// DefenseSystem is a setup error (Q-031 = A): no undefended damage.
	if (!DefenseSys)
	{
		UE_LOG(LogTemp, Error, TEXT("[ActionExecutor] DefenseSystem missing - Instant damage not applied"));
	}
}

void UActionExecutor::RouteSpellResolve(const FWoRSpellResolve &Resolve)
{
	// The action's actor: its running skill ability (if any) is the one listening. These resolutions happen inside
	// the dispatch (no flight), so a listener is always on this action; with none, it resolves here, as before.
	AActor *Actor = GetExecutingActor();
	// Held while the event is out; a nested resolution (the last hit finishing the action and a deferred fire
	// starting the next) holds and restores its own.
	const TOptional<FWoRSpellResolve> Outer = RoutingSpellResolve;
	RoutingSpellResolve = Resolve;
	WoRSkillAbilities::SendSpellResolveEvent(Actor, Resolve);
	// Still held = not taken (no listener, or the event did not reach it): never drop a resolution, resolve it here.
	const bool bUntaken = RoutingSpellResolve.IsSet();
	RoutingSpellResolve = Outer;
	if (bUntaken)
	{
		ResolveRoutedSpell(Resolve);
	}
}

bool UActionExecutor::TakeRoutedSpellResolve(EWoRSpellResolveKind Kind, const AActor *EventTarget, FWoRSpellResolve &OutResolve)
{
	if (!RoutingSpellResolve.IsSet() || RoutingSpellResolve->Kind != Kind || RoutingSpellResolve->GetEventTarget() != EventTarget)
	{
		return false;
	}
	OutResolve = RoutingSpellResolve.GetValue();
	RoutingSpellResolve.Reset();
	return true;
}

void UActionExecutor::ResolveRoutedSpell(const FWoRSpellResolve &Resolve)
{
	switch (Resolve.Kind)
	{
	case EWoRSpellResolveKind::AOE:
		ResolveAOEEffect(Resolve.Caster, Resolve.Target, Resolve.Skill, Resolve.Element, Resolve.ImpactRadius,
						 Resolve.VisualScale, Resolve.Damage, Resolve.bIsBrokenDarkness, Resolve.Entry, Resolve.CastEntryIndex);
		return;
	case EWoRSpellResolveKind::Instant:
		ResolveInstantSpellEffect(Resolve.Caster, Resolve.Target, Resolve.Skill, Resolve.Element, Resolve.ImpactRadius,
								  Resolve.Damage, Resolve.bIsBrokenDarkness, Resolve.Entry, Resolve.CastEntryIndex);
		return;
	case EWoRSpellResolveKind::Support:
		ResolveSupportSpellEffect(Resolve.Caster, Resolve.Targets, Resolve.Skill, Resolve.Element, Resolve.VisualScale,
								  Resolve.bIsBrokenDarkness);
		return;
	}
}

// ========================================
// CAST-ENTRY DISPATCH (D6 Stage 12)
// ========================================

void UActionExecutor::DispatchSpellCast(
	AActor *Caster,
	USkillDataBase *Skill,
	ESpellElement InElement,
	const FSkillCastEntry &Entry,
	float SpellSize,
	const TArray<AActor *> &ExplicitTargets,
	int32 Damage,
	int32 CastEntryIndex)
{
	if (!Caster || !Skill)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Runner] DispatchSpellCast - Invalid caster or skill"));
		return;
	}

	const bool bIsBD = UBrokenDarknessManager::IsInBDForm(Caster);

	// Entry-sourced sizing. Migrated entries carry Size = BaseSize×HitboxRatio
	// and VisualScale = BaseSize, so these reproduce the legacy
	// BaseSize×HitboxRatio×SpellSize / BaseSize×SpellSize numbers exactly.
	const float FinalImpactRadius = Entry.Size * SpellSize;
	const float FinalVisualScale = Entry.VisualScale * SpellSize;

	// Targets — same resolution as SpawnSpellVFX.
	TArray<AActor *> Targets;
	if (ExplicitTargets.Num() > 0)
	{
		Targets = ExplicitTargets;
	}
	else if (CurrentExecutionContext.IsSet())
	{
		for (const auto &Pair : CurrentExecutionContext->PendingDefenses)
		{
			if (Pair.Value.Target.IsValid())
			{
				Targets.Add(Pair.Value.Target.Get());
			}
		}
	}

	const int32 FinalDamage = (Damage > 0) ? Damage : (CurrentExecutionContext.IsSet() ? CurrentExecutionContext->PartialResult.BaseDamageBeforeDefense : 0);

	// Support spells keep the legacy effect path (no delivery, no defense).
	const bool bIsOffensive = (Skill->TargetType == ETargetType::Enemy);
	if (!bIsOffensive)
	{
		SpawnSupportSpellEffect(Caster, Targets, Skill, InElement, FinalVisualScale, bIsBD);
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("[Runner] DispatchCastEntry '%s' - Type=%d, Targets=%d, Radius=%.2f, Count=%d"),
		   *Entry.Label, (int32)Entry.DeliveryType, Targets.Num(), FinalImpactRadius, Entry.Count);

	// Hybrid B2 cross-target interrupt tally: a fresh all-targets round per interruptable cast entry (choke
	// point, first-pass-wins). The per-defender resolve records each outcome (surviving the close-removal)
	// and aborts when ALL targets Perfect Guard. Burst (Count>1) is NOT a choke point — the by-target tally
	// can't express per-arrival; only single-impact deliveries record (gated at the resolve site).
	if (CurrentExecutionContext.IsSet() &&
		CurrentExecutionContext->ResolvedCastFlags.IsValidIndex(CastEntryIndex) &&
		CurrentExecutionContext->ResolvedCastFlags[CastEntryIndex].bInterruptable)
	{
		CurrentExecutionContext->ChokeOutcomes.Empty();
		CurrentExecutionContext->ChokeFlawless.Empty(); // B-367: per choke point, as the outcomes
		CurrentExecutionContext->ChokeExpectedCount = Targets.Num();
		CurrentExecutionContext->ChokeCastEntryIndex = CastEntryIndex;
	}

	switch (Entry.DeliveryType)
	{
	case ESpellDeliveryType::Projectile:
	{
		// S-128: the arrivals, not the animation end, land the hits, when the skill's projectiles carry every one of them;
		// a skill with more hits than projectiles closes at the animation end as before (no wait for the action timeout).
		int32 ProjectileArrivals = 0;
		for (const FSkillCastEntry &CastEntry : Skill->CastArray)
		{
			ProjectileArrivals += CastEntry.DeliveryType == ESpellDeliveryType::Projectile ? SpellImpactPlan::ArrivalsOf(CastEntry) : 0;
		}
		for (AActor *Target : Targets)
		{
			FPendingDefenseContext *PDC = CurrentExecutionContext.IsSet() ? CurrentExecutionContext->PendingDefenses.Find(Target) : nullptr;
			if (PDC && ProjectileArrivals >= PDC->ExpectedImpacts)
			{
				PDC->bLandsOnArrival = true;
			}
			// First spawn immediate; Count>1 queues the remainder on the
			// burst chain (BurstInterval stagger, spike-validated).
			SpawnProjectileActor(Caster, Target, Skill, FinalImpactRadius, FinalVisualScale, FinalDamage, bIsBD, InElement, &Entry, CastEntryIndex);
			for (int32 i = 1; i < Entry.Count; ++i)
			{
				BurstSpawnQueue.Add(Target);
			}
		}
		if (BurstSpawnQueue.Num() > 0)
		{
			ActiveBurstEntry = Entry;
			ActiveBurstCastEntryIndex = CastEntryIndex;
			ActiveBurstSpell = Skill;
			ActiveBurstCaster = Caster;
			ActiveBurstImpactRadius = FinalImpactRadius;
			ActiveBurstVisualScale = FinalVisualScale;
			ActiveBurstDamage = FinalDamage;
			bActiveBurstIsBD = bIsBD;
			ActiveBurstElement = InElement;
			const float BurstInterval = FMath::Max(Entry.BurstInterval, 0.01f);
			// B-043d: the caster's skill ability runs the stagger as its own task when it waits for these projectiles.
			if (WoRSkillAbilities::StartBurstThroughAbility(Caster, BurstInterval))
			{
				UE_LOG(LogTemp, Verbose, TEXT("[Runner] Burst of %d stagger runs through %s's skill ability"),
					   BurstSpawnQueue.Num(), *Caster->GetName());
			}
			else if (UWorld *World = GetWorld())
			{
				World->GetTimerManager().SetTimer(
					BurstTimerHandle, this, &UActionExecutor::SpawnNextBurstProjectile, BurstInterval, true);
			}
		}
		break;
	}

	case ESpellDeliveryType::AOE:
		for (AActor *Target : Targets)
		{
			SpawnAOEEffect(Caster, Target, Skill, InElement, FinalImpactRadius, FinalVisualScale, FinalDamage, bIsBD, &Entry, CastEntryIndex);
		}
		break;

	case ESpellDeliveryType::Instant:
		for (AActor *Target : Targets)
		{
			ResolveInstantSpell(Caster, Target, Skill, InElement, FinalImpactRadius, FinalDamage, bIsBD, &Entry, CastEntryIndex);
		}
		break;
	}
}

void UActionExecutor::SpawnNextBurstProjectile()
{
	if (BurstSpawnQueue.IsEmpty() || !ActiveBurstCaster.IsValid() || !ActiveBurstSpell)
	{
		if (UWorld *World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(BurstTimerHandle);
		}
		BurstSpawnQueue.Empty();
		ActiveBurstSpell = nullptr;
		return;
	}

	const TWeakObjectPtr<AActor> NextTarget = BurstSpawnQueue[0];
	BurstSpawnQueue.RemoveAt(0);

	if (NextTarget.IsValid())
	{
		SpawnProjectileActor(ActiveBurstCaster.Get(), NextTarget.Get(), ActiveBurstSpell,
							 ActiveBurstImpactRadius, ActiveBurstVisualScale,
							 ActiveBurstDamage, bActiveBurstIsBD, ActiveBurstElement, &ActiveBurstEntry, ActiveBurstCastEntryIndex);
	}

	if (BurstSpawnQueue.IsEmpty())
	{
		if (UWorld *World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(BurstTimerHandle);
		}
		ActiveBurstSpell = nullptr;
	}
}

// ========================================
// PROJECTILE EVENT HANDLERS
// ========================================

bool UActionExecutor::ResolveSpellArrival(AActor *Target, int32 CastEntryIndex, AActor *InterruptCaster,
										  USkillDataBase *InterruptSkill, const TCHAR *ArrivalLabel, bool bProjectileArrival)
{
	UDefenseSystem *DefenseSys = GetDefenseSystem();
	if (!DefenseSys || !CurrentExecutionContext.IsSet())
	{
		return false;
	}
	FPendingDefenseContext *Ctx = CurrentExecutionContext->PendingDefenses.Find(Target);
	if (!Ctx || Ctx->ExpectedImpacts <= 0)
	{
		return false;
	}

	const double ImpactTime = UDefenseSystem::GetDefenseClockSeconds(this);

	// Difficulty from the spell cast-entry table (guarded): INDEX_NONE / out-of-range -> Easy x1.0.
	const FDefenseDifficultyTriple Diff =
		CurrentExecutionContext->ResolvedCastDifficulty.IsValidIndex(CastEntryIndex)
			? CurrentExecutionContext->ResolvedCastDifficulty[CastEntryIndex]
			: FDefenseDifficultyTriple();

	AActor *Attacker = Ctx->Attacker.Get();

	// This arrival's ordinal = the running ImpactsLanded (read BEFORE the increment): 0,1,...,Count-1
	// in arrival order. Distinct ordinals are required: ApplyOneImpact uses ImpactIndex for the bounds
	// guard (< HitCount=Count), buildup-rides-ordinal-0 (status applies ONCE, on the first arrival),
	// and the even-split remainder. A single arrival (AOE, Instant, one projectile) is ordinal 0.
	const int32 ImpactOrdinal = Ctx->ImpactsLanded;

	// Drain BEFORE apply (melee order): when ImpactsLanded reaches HitCount the close-time tail
	// [ImpactsLanded, HitCount) in ApplyDamageAfterDefense is EMPTY, so no double-apply on close.
	++Ctx->ImpactsLanded;
	// Capture the close decision NOW, while Ctx is valid (ApplyOneImpact can broadcast OnTargetKilled
	// and remove the entry). Close ONLY after the LAST of N staggered arrivals; intermediate burst
	// arrivals leave the count-based window open for the next projectile.
	const bool bLastArrival = (Ctx->ImpactsLanded >= Ctx->ExpectedImpacts);

	// Even-split: ResolveImpactDefense slices State.BaseDamage/HitCount for this ordinal (+remainder
	// for the first R). Each arrival reduces by its own matched defense.
	ResolveImpactDefense(Target, ImpactOrdinal, ImpactTime, Diff);
	Ctx = CurrentExecutionContext->PendingDefenses.Find(Target); // re-find: ResolveImpactDefense mutated the entry
	if (Ctx)
	{
		StashHitFlags(*Ctx, CurrentExecutionContext->ResolvedCastFlags, CastEntryIndex);
		// Capture the choke outcome BEFORE ApplyOneImpact (may remove the context on death). Only
		// single-impact arrivals (ExpectedImpacts==1) are choke points; burst (Count>1) deferred.
		const bool bChokeEntry = Ctx->ExpectedImpacts == 1 &&
								 CurrentExecutionContext->ResolvedCastFlags.IsValidIndex(CastEntryIndex) &&
								 CurrentExecutionContext->ResolvedCastFlags[CastEntryIndex].bInterruptable;
		const bool bDefended = GuardRules::StopsInterruptableHit(Ctx->ResolvedDefenseType, Ctx->bResolvedSuccess,
																 Ctx->bResolvedPerfect && !Ctx->bResolvedLuckDodge);
		// B-367: this target's Flawless Parry if the choke ends the spell; kept past its window's close.
		if (bChokeEntry && bDefended && Ctx->FlawlessTally.IsFlawlessSoFar())
		{
			CurrentExecutionContext->ChokeFlawless.Add(Target);
		}
		ApplyOneImpact(Attacker, Target, *Ctx, ImpactOrdinal, bProjectileArrival);
		// Cross-target interrupt tally: record this target's outcome; abort once ALL targets have
		// resolved AND all perfectly defended this choke point (D-161).
		if (bChokeEntry && RecordChokeAndShouldAbort(Target, bDefended))
		{
			InterruptAsyncAction(InterruptCaster ? InterruptCaster : Attacker,
								 InterruptSkill ? InterruptSkill : GetCurrentSkillData());
			return true; // abort handles teardown; skip the close
		}
	}
	if (bLastArrival)
	{
		DefenseSys->CloseDefenseWindow(Target); // -> OnDefenseWindowClosed: empty tail, removes the entry
	}

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] %s resolved per-impact for %s (CastEntryIndex=%d, ordinal %d)"),
		   ArrivalLabel, *Target->GetName(), CastEntryIndex, ImpactOrdinal);
	return true;
}

void UActionExecutor::OnProjectileImpact(AActor *Target, FVector ImpactLocation, float ImpactRadius, int32 Damage, int32 CastEntryIndex)
{
	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Projectile impact on %s - Damage=%d, Radius=%.2f, CastEntryIndex=%d"),
		   Target ? *Target->GetName() : TEXT("None"), Damage, ImpactRadius, CastEntryIndex);

	if (!Target)
	{
		return;
	}
	LogPredictedProjectileHit(Target);  // S-17c

	UDefenseSystem *DefenseSys = GetDefenseSystem();

	// Stage 6 cluster 4 — CONVERTED single-projectile path: the dispatch re-opened this defender's
	// window count-based with ExpectedImpacts=1, so the projectile's LANDING is the impact moment.
	// Resolve THIS arrival per-impact (reading the spell cast-entry difficulty) and apply exactly
	// once — mirroring the melee Impact-notify loop (drain counter, resolve, apply slice, close).
	// B-043d: through the caster's skill ability when it runs the action.
	if (RouteProjectileArrival(Target, CastEntryIndex))
	{
		return;
	}

	// No count-based window (B-032b retired the lumped orphan window): a support spell's hits land at its window's
	// close, and an arrival on someone the action didn't target lands nothing.
	if (!DefenseSys)
	{
		// Q-031 = A: a setup error, not a game state; no undefended damage fallback.
		UE_LOG(LogTemp, Error, TEXT("[ActionExecutor] DefenseSystem missing - projectile damage not applied"));
	}
}

void UActionExecutor::LogPredictedProjectileHit(const AActor *Target)
{
	double PredictedAt = 0.0;
	if (Target && PredictedProjectileHits.RemoveAndCopyValue(Target, PredictedAt) && GetWorld())
	{
		UE_LOG(LogWoRCombat, Log, TEXT("[DefenseCue] projectile at %s landed %+.2f s from the cue's prediction"), *Target->GetName(),
			   GetWorld()->GetTimeSeconds() - PredictedAt);
	}
}

void UActionExecutor::OnProjectileDodged(AActor *Target, FVector ImpactLocation)
{
	// S-89: was Verbose, so a moved target's misses left no trace
	UE_LOG(LogTemp, Log, TEXT("[ActionExecutor] %s's projectile missed %s: it moved %.0f units from where it was aimed (0 damage)"),
		   *GetNameSafe(GetExecutingActor()), *GetNameSafe(Target), Target ? FVector::Dist(Target->GetActorLocation(), ImpactLocation) : 0.0f);
	LogPredictedProjectileHit(Target);  // S-17c

	// B-043d: through the caster's skill ability when it runs the action.
	if (WoRSkillAbilities::SendProjectileEvent(GetExecutingActor(), WoRTags::Event_Combat_Projectile_Dodged, Target, INDEX_NONE))
	{
		return;
	}
	ResolveProjectileDodge(Target);
}

AActor *UActionExecutor::GetExecutingActor() const
{
	return CurrentExecutionContext.IsSet() ? CurrentExecutionContext->Executor.Get() : nullptr;
}

void UActionExecutor::ResumeBurstTimer(float Interval)
{
	UWorld *World = GetWorld();
	if (!World || !HasBurstQueued())
	{
		return;
	}
	UE_LOG(LogTemp, Verbose, TEXT("[Runner] Burst of %d resumes on the executor's timer"), BurstSpawnQueue.Num());
	World->GetTimerManager().SetTimer(BurstTimerHandle, this, &UActionExecutor::SpawnNextBurstProjectile, Interval, true);
}

bool UActionExecutor::CanResolveSpellArrival(AActor *Target) const
{
	// Must mirror ResolveSpellArrival's early-outs exactly: the ability counts an arrival as taken before resolving
	// it, so a check only ResolveSpellArrival made would drop that arrival instead of leaving it to the caller.
	if (!Target || !GetDefenseSystem() || !CurrentExecutionContext.IsSet())
	{
		return false;
	}
	const FPendingDefenseContext *Ctx = CurrentExecutionContext->PendingDefenses.Find(Target);
	return Ctx && Ctx->ExpectedImpacts > 0;
}

bool UActionExecutor::RouteProjectileArrival(AActor *Target, int32 CastEntryIndex)
{
	// Only an arrival the per-impact path takes goes to the ability; any other stays with the caller.
	if (CanResolveSpellArrival(Target) &&
		WoRSkillAbilities::SendProjectileEvent(GetExecutingActor(), WoRTags::Event_Combat_Projectile_Arrived, Target, CastEntryIndex))
	{
		return true; // the ability's arrival task resolved it (ResolveProjectileArrival)
	}
	return ResolveProjectileArrival(Target, CastEntryIndex);
}

bool UActionExecutor::ResolveProjectileArrival(AActor *Target, int32 CastEntryIndex)
{
	return ResolveSpellArrival(Target, CastEntryIndex, nullptr, nullptr, TEXT("Projectile"), /*bProjectileArrival=*/true);
}

void UActionExecutor::ResolveProjectileDodge(AActor *Target)
{
	// No damage applied - target successfully moved out of impact zone
	if (UCombatPresentationComponent *Presentation = UCombatPresentationComponent::Find(Target))
	{
		Presentation->SendDodge();  // S-89: a "Dodged" word on every screen, not a silent 0
	}

	// Update execution context if tracking
	if (CurrentExecutionContext.IsSet() && Target)
	{
		CurrentExecutionContext->PartialResult.AffectedTargets.Add(Target);
		CurrentExecutionContext->PartialResult.DamagePerTarget.Add(Target, 0); // 0 damage = dodged
	}

	// Stage 6 cluster 6 — CONVERTED path count integrity: a move-dodged projectile is an ARRIVAL that
	// bypasses OnProjectileImpact (and its ++ImpactsLanded), so without this a burst window would hang
	// waiting for a count that never comes. Count the dodged arrival as landed-but-zero (no damage —
	// already recorded above) so the close still reaches ExpectedImpacts. Inert today (move-dodge never
	// fires in fixed-position combat) but correct for robustness / future positional mechanics.
	if (UDefenseSystem *DefenseSys = GetDefenseSystem(); DefenseSys && CurrentExecutionContext.IsSet())
	{
		if (FPendingDefenseContext *Ctx = CurrentExecutionContext->PendingDefenses.Find(Target); Ctx && Ctx->ExpectedImpacts > 0)
		{
			const bool bLastArrival = (++Ctx->ImpactsLanded >= Ctx->ExpectedImpacts);
			if (bLastArrival)
			{
				DefenseSys->CloseDefenseWindow(Target);
			}
		}
	}
}

// Merged skill-animation play (Cluster 2): takes the unified base pointer. Reads SkillMontage /
// BaseAnimSpeed / Name (all on USkillDataBase) and BeginMontageChain (takes USkillDataBase*), so it
// serves attacks and abilities alike. (Log text still says "ability" — cosmetic, harmless.)
void UActionExecutor::PlaySkillAnimation(AActor *User, USkillDataBase *Ability, const FActionStatModifiers &ActionMods)
{
	if (!User || !Ability)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] PlayAbilityAnimation - Invalid user or ability"));
		return;
	}

	// D2 reader switch: SkillMontage is the unified field (PostLoad mirrored
	// ExecutionMontage into it, so playback is byte-identical).
	if (!Ability->SkillMontage)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] PlayAbilityAnimation - No SkillMontage on %s"),
			   *Ability->Name);
		return;
	}

	// Play rate = BaseAnimSpeed × GetEffectiveActionSpeed() (Pattern P, cluster 5g — stat ×1.5
	// clamped ALONE, gear/stone/transient multiply toward the ×2.0 ceiling) × per-action ActionMods.
	// BaseAnimSpeed (montage authoring) and ActionMods stay at the call site.
	// TODO(docs/Design/RealTimeDefenseRework.md): ActionSpeed's COMBAT effect (shrinking the
	// defender's reaction window) is still unwired — this speeds the ability animation only.
	float PlayRate = Ability->BaseAnimSpeed;
	if (UCharacterDataComponent *UserComp = GetCharacterDataComponent(User))
	{
		PlayRate *= UserComp->GetEffectiveActionSpeed();
	}
	PlayRate = ActionMods.ApplyTo(PlayRate, ESubStat::ActionSpeed);
	PlayRate = FMath::Max(0.1f, PlayRate);

	BeginMontageChain(User, Ability, PlayRate);

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Playing ability animation %s for %s at %.2fx"),
		   *Ability->SkillMontage->GetName(), *Ability->Name, PlayRate);
}

// ========================================
// DEBUG
// ========================================

void UActionExecutor::DebugPrintActionResult(const FActionResult &Result) const
{
	UE_LOG(LogTemp, Display, TEXT("=== ACTION RESULT ==="));
	UE_LOG(LogTemp, Display, TEXT("Success: %s"), Result.bSuccess ? TEXT("YES") : TEXT("NO"));
	UE_LOG(LogTemp, Display, TEXT("Executor: %s"), Result.Executor ? *Result.Executor->GetName() : TEXT("None"));
	UE_LOG(LogTemp, Display, TEXT("Energy Spent: %d"), Result.EnergySpent);
	UE_LOG(LogTemp, Display, TEXT("Total Damage: %d"), Result.TotalDamageDealt);
	UE_LOG(LogTemp, Display, TEXT("Total Healing: %d"), Result.TotalHealingDone);
	UE_LOG(LogTemp, Display, TEXT("Critical: %s"), Result.bWasCritical ? TEXT("YES") : TEXT("NO"));
	UE_LOG(LogTemp, Display, TEXT("Caused Death: %s"), Result.bCausedDeath ? TEXT("YES") : TEXT("NO"));
	UE_LOG(LogTemp, Display, TEXT("Status Effects: %d"), Result.StatusEffectsApplied);
	UE_LOG(LogTemp, Display, TEXT("Targets: %d"), Result.AffectedTargets.Num());

	if (!Result.ErrorMessage.IsEmpty())
	{
		UE_LOG(LogTemp, Display, TEXT("Error: %s"), *Result.ErrorMessage);
	}

	UE_LOG(LogTemp, Display, TEXT("====================="));
}

// ========================================
// SUBSYSTEM GETTERS
// ========================================

UItemExecutor *UActionExecutor::GetItemExecutor() const
{
	if (!ItemExecutorRef)
	{
		if (UGameInstance *GI = Cast<UGameInstance>(GetGameInstance()))
		{
			const_cast<UActionExecutor *>(this)->ItemExecutorRef =
				GI->GetSubsystem<UItemExecutor>();
		}
	}
	return ItemExecutorRef;
}

TArray<EInfusionSourceOption> UActionExecutor::GetAvailableInfusionSources(AActor *Actor) const
{
	TArray<EInfusionSourceOption> Sources;
	Sources.Add(EInfusionSourceOption::None); // Always available
	Sources.Add(EInfusionSourceOption::Raw);  // Always available — HP-cost elementless infusion

	UCharacterData *Data = GetCharacterData(Actor);
	if (!Data)
	{
		return Sources;
	}

	// Innate (Caster only)
	if (Data->IsCaster())
	{
		Sources.Add(EInfusionSourceOption::Innate);
	}

	ULoadoutComponent *LC = GetLoadoutComponent(Actor);

	// B-307: availability reads the one resolver (the broken rule, Q-163 = B, lives there). The adapter in use is
	// offered as ActiveRing for a Resonator and PrimaryRing for anyone else, the menu's two names for it.
	if (LC && ResolveInfusionSource(Actor, EInfusionSourceOption::ActiveRing).bUsable)
	{
		Sources.Add(Data->IsResonator() ? EInfusionSourceOption::ActiveRing : EInfusionSourceOption::PrimaryRing);
	}
	if (LC && ResolveInfusionSource(Actor, EInfusionSourceOption::WeaponCrystal).bUsable)
	{
		Sources.Add(EInfusionSourceOption::WeaponCrystal);
	}

	// Evolution (any class, if evolved)
	ULoadoutComponent *Loadout = GetLoadoutComponent(Actor);
	if (Loadout && Loadout->IsEvolved())
	{
		Sources.Add(EInfusionSourceOption::Evolution);
	}

	return Sources;
}

TArray<EInfusionSourceOption> UActionExecutor::GetAllowedInfusionSourcesForSpell(AActor *Actor, const USpellData *Spell) const
{
	TArray<EInfusionSourceOption> Allowed;
	if (!Spell)
	{
		return Allowed;
	}

	ULoadoutComponent *LC = GetLoadoutComponent(Actor);
	if (!LC)
	{
		return Allowed;
	}

	// Q-163b = B: a broken ring's spells cast plain (no infusion through any source, no element).
	if (LC->IsSpellFromBrokenRing(Spell))
	{
		return Allowed;
	}

	// Spells are 1:1 origin-bound — a spell's allowed infusion source IS its origin.
	// ResolveSpellSource is a const, read-only resolver; the non-const param is legacy.
	const ESpellSource Origin = LC->ResolveSpellSource(const_cast<USpellData *>(Spell));

	switch (Origin)
	{
	case ESpellSource::Innate:
		Allowed.Add(EInfusionSourceOption::Innate);
		break;

	case ESpellSource::WeaponCrystal:
		Allowed.Add(EInfusionSourceOption::WeaponCrystal);
		break;

	case ESpellSource::RingCrystal:
	{
		// Resonators hold rings in the dedicated ring loadout (ActiveRing) and can't slot rings in
		// the primary slot; Generic/Caster hold their ring in the primary slot (PrimaryRing).
		// ResolveSpellSource collapses both ring paths to RingCrystal; the class splits them here,
		// mirroring GetAvailableInfusionSources.
		const UCharacterData *Data = GetCharacterData(Actor);
		Allowed.Add((Data && Data->IsResonator())
						? EInfusionSourceOption::ActiveRing
						: EInfusionSourceOption::PrimaryRing);
		break;
	}

	case ESpellSource::Evolution:
		Allowed.Add(EInfusionSourceOption::Evolution);
		break;

	case ESpellSource::Item:
	default:
		// Item spells (and any unresolved origin) are consumables, not infusable -> no source.
		break;
	}

	// Exception: a BD / Reality caster may ALSO infuse a spell with their own element through Innate, whatever its
	// origin (B-435b, Q-435 B, Crown 2026-11-14; it was the evolution origin only). The origin stays first.
	if (Allowed.Num() > 0 && !Allowed.Contains(EInfusionSourceOption::Innate))
	{
		const UCharacterDataComponent *Comp = GetCharacterDataComponent(Actor);
		const UCharacterData *Data = GetCharacterData(Actor);
		if ((Data && Data->IsRealityRefractor()) || (Comp && Comp->IsBrokenDarkness()))
		{
			Allowed.Add(EInfusionSourceOption::Innate);
		}
	}

	return Allowed;
}

bool UActionExecutor::IsIceInfusion(const FAction &Action, ESpellElement Element)
{
	return Action.bIceInfusion && Action.GetChargeLevel() > 0 && Element == ESpellElement::Water;
}

EWoRDamageType UActionExecutor::GetActionDealtTypeOverride(const FAction &Action, ESpellElement Element)
{
	const bool bIceSpell = Action.ActionType == EActionType::Spell && Action.SpellData &&
						   Action.SpellData->GetDealtTypeOverride(Element) == EWoRDamageType::Ice;
	return bIceSpell || IsIceInfusion(Action, Element) ? EWoRDamageType::Ice : EWoRDamageType::None;
}

float UActionExecutor::GetIceInfusionCostMultiplier(const FAction &Action, ESpellElement Element)
{
	const bool bSpell = Action.ActionType == EActionType::Spell && Action.SpellData;
	const bool bDealsIceSpell = bSpell && Action.SpellData->bDealsIce;
	// B-593b: Ice changes nothing on a spell with no damage and no status buildup (a heal, a buff).
	const bool bNoIceEffect = bSpell && Action.SpellData->BaseDamage <= 0 && SupportSkillRules::GetAuthoredStatusBuildup(Action.SpellData) <= 0;
	return IsIceInfusion(Action, Element) && !bDealsIceSpell && !bNoIceEffect ? InfusionConstants::ICE_INFUSION_COST_MULTIPLIER : 1.0f;
}

ESpellElement UActionExecutor::GetActionHitElement(AActor *User, const FAction &Action) const
{
	if (Action.ActionType != EActionType::Spell || !Action.SpellData)
	{
		return GetElementForSourceOption(User, Action.SelectedSource);
	}
	// B-435b (Q-435 B): a BD / Reality caster who infused through Innate on another origin casts their own element.
	if (Action.SelectedSource == EInfusionSourceOption::Innate)
	{
		const TArray<EInfusionSourceOption> Allowed = GetAllowedInfusionSourcesForSpell(User, Action.SpellData);
		if (Allowed.Num() > 1 && Allowed[0] != EInfusionSourceOption::Innate)
		{
			return GetElementForSourceOption(User, EInfusionSourceOption::Innate);
		}
	}
	// Cluster 3c: a Generic spell resolves to its source/pool element; fixed elements pass through.
	return ResolveSpellCastElement(User, Action.SpellData, Action.BDCastPool);
}

ESpellElement UActionExecutor::GetElementForSourceOption(AActor *Actor, EInfusionSourceOption Option) const
{
	return ResolveInfusionSource(Actor, Option).Element; // B-307
}

FInfusionSourceView UActionExecutor::ResolveInfusionSource(AActor *Actor, EInfusionSourceOption Option) const
{
	FInfusionSourceView View;
	const UCharacterData *Data = GetCharacterData(Actor);
	ULoadoutComponent *LC = GetLoadoutComponent(Actor);
	// CL-24 for every attached source: a missing or broken attachment pushes no element.
	const auto ElementOf = [](const FRuntimeAttachedItem &Attached)
	{ return !Attached.IsEmpty() && !Attached.IsBroken() ? Attached.GetElement() : ESpellElement::None; };
	// B-503r: what sits in the socket decides the mode: an evolution carries its own, a crystal none (the holder's).
	const auto ModeOf = [](const FRuntimeAttachedItem &Attached, EInfusionMode HolderMode)
	{ return Attached.IsEvolution() && Attached.Evolution.Item ? Attached.Evolution.Item->InfusionMode : HolderMode; };

	switch (Option)
	{
	case EInfusionSourceOption::Innate:
		if (!Data)
		{
			break;
		}
		if (const UCharacterDataComponent *CharComp = GetCharacterDataComponent(Actor))
		{
			View.Element = CharComp->GetFightInnateElement();  // S-79: a boss phase's element change
		}
		else
		{
			View.Element = Data->InnateElement;
		}
		View.Mode = Data->InfusionMode;
		View.bUsable = Data->IsCaster();
		break;

	case EInfusionSourceOption::ActiveRing:
	case EInfusionSourceOption::PrimaryRing:
	{
		// D-110: both options mean the adapter in use (a Resonator's active one, anyone else's only one).
		const FRingLoadoutEntry *Adapter = LC ? (LC->GetActiveRingLoadout() ? LC->GetActiveRingLoadout() : LC->GetPrimaryRingLoadout()) : nullptr;
		if (Adapter && Adapter->IsValid())
		{
			View.Attached = Adapter->RingEntry.AttachedItem;
			View.Element = ElementOf(View.Attached);
			View.Mode = ModeOf(View.Attached, Adapter->RingEntry.Ring->InfusionMode);
			// A broken adapter crystal has no element to push, so it's no source (Q-163 = B); its F-tier spells still cast.
			View.bUsable = !View.Attached.IsBroken();
		}
		break;
	}

	case EInfusionSourceOption::WeaponCrystal:
	case EInfusionSourceOption::Raw:
	case EInfusionSourceOption::None:
	default:
	{
		// Raw pays HP and pushes no element, but its charge bonus splits by the weapon in hand's mode (as does an
		// action with no source, as ResolveInfusionMode always did).
		const FWeaponLoadoutEntry *Weapon = LC ? LC->GetActiveWeaponLoadout() : nullptr;
		if (Weapon && Weapon->WeaponEntry.Weapon)
		{
			View.Mode = Weapon->WeaponEntry.Weapon->InfusionMode;
		}
		if (Option != EInfusionSourceOption::WeaponCrystal)
		{
			View.bUsable = Option == EInfusionSourceOption::Raw;
			break;
		}
		if (Weapon)
		{
			View.Attached = Weapon->WeaponEntry.AttachedItem;
			View.Element = ElementOf(View.Attached);
			View.Mode = ModeOf(View.Attached, View.Mode);
			View.bUsable = View.Attached.CanProvideSpells();
		}
		break;
	}

	case EInfusionSourceOption::Evolution:
		if (LC && LC->IsEvolved())
		{
			const FEvolutionAttachment Seat = LC->GetCharacterSlotEvolution(); // B-357e: the one resolve path
			if (Seat.Item)
			{
				// The seat is wrapped whole, so its per-instance roll travels with it.
				View.Attached.Kind = EAttachedItemKind::Evolution;
				View.Attached.Evolution = Seat;
				View.Element = View.Attached.IsBroken() ? ESpellElement::None : Seat.Item->GetAssociatedElement();
				View.Mode = Seat.Item->InfusionMode;
			}
			View.bUsable = true;
		}
		break;

	}
	return View;
}

TArray<EInfusionSourceOption> UActionExecutor::GetSameElementInfusionSources(AActor *Actor, const FAction &Action) const
{
	// The stack resolved at commit, before its wear, while this action executes (a gem worn to 0 still counts). Only
	// for this same action: another skill or level of the same actor resolves fresh. // TODO: a deferred fire re-resolves
	// (its commit ran at arm), so a gem worn to 0 at arm gives no bonus at fire.
	if (CurrentExecutionContext.IsSet() && CurrentExecutionContext->bInfusionStackResolved &&
		CurrentExecutionContext->Executor.Get() == Actor &&
		CurrentExecutionContext->Action.ActionType == Action.ActionType &&
		CurrentExecutionContext->Action.SelectedSource == Action.SelectedSource &&
		CurrentExecutionContext->Action.SkillData == Action.SkillData &&
		CurrentExecutionContext->Action.SpellData == Action.SpellData && // B-435b: spells stack too
		CurrentExecutionContext->Action.GetChargeLevel() == Action.GetChargeLevel())
	{
		return CurrentExecutionContext->InfusionStack;
	}
	return ResolveSameElementInfusionSources(Actor, Action);
}

TArray<EInfusionSourceOption> UActionExecutor::ResolveSameElementInfusionSources(AActor *Actor, const FAction &Action) const
{
	TArray<EInfusionSourceOption> Sources;
	if (!Actor)
	{
		return Sources;
	}
	EInfusionSourceOption Picked = Action.SelectedSource;
	const bool bSpell = Action.ActionType == EActionType::Spell;
	// Q-435b: like an ability, a spell stacks only when infused (D-174 / ED-51: "an infused action").
	if ((!bSpell && Action.ActionType != EActionType::Ability) || Action.GetChargeLevel() <= 0 ||
		Picked == EInfusionSourceOption::None || Picked == EInfusionSourceOption::Raw)
	{
		return Sources;
	}
	TOptional<ESpellElement> SpellElement; // set for a spell cast on its origin's element
	if (bSpell)
	{
		// B-435b (Q-435 B, Crown 2026-11-14): a spell keeps its origin's element and every other source of that
		// element joins the cast. The picked source is the origin, unless a BD / Reality caster picked Innate (their
		// own element; GetAllowedInfusionSourcesForSpell allows it), and then the stack keys on that.
		const TArray<EInfusionSourceOption> Allowed = GetAllowedInfusionSourcesForSpell(Actor, Action.SpellData);
		if (!Allowed.Contains(Picked))
		{
			return Sources; // an item spell, a broken ring's spell, a source its origin doesn't allow: nothing stacks
		}
		if (Picked == Allowed[0])
		{
			SpellElement = ResolveSpellCastElement(Actor, Action.SpellData, Action.BDCastPool);
		}
	}

	// D-174: a Generic (inherit) source counts as the character's innate element; a Generic character gives it none.
	const UCharacterDataComponent *CharComp = GetCharacterDataComponent(Actor);
	const ESpellElement Innate = CharComp ? CharComp->GetFightInnateElement() : ESpellElement::Generic;  // S-79
	const ESpellElement CharacterElement = Innate != ESpellElement::Generic ? Innate : ESpellElement::None;
	const auto ElementOf = [this, Actor, CharacterElement](EInfusionSourceOption Option)
	{
		const ESpellElement Element = ResolveInfusionSource(Actor, Option).Element;
		return Element == ESpellElement::Generic ? CharacterElement : Element;
	};
	// Both adapter options name the one adapter in use (D-110), so they are one source.
	const auto IsAdapter = [](EInfusionSourceOption Option)
	{ return Option == EInfusionSourceOption::ActiveRing || Option == EInfusionSourceOption::PrimaryRing; };

	// A spell on its origin stacks on its cast element (a non-elemental spell: None, so nothing stacks).
	const ESpellElement StackElement = !SpellElement.IsSet()						   ? ElementOf(Picked)
									   : SpellElement.GetValue() == ESpellElement::Generic ? CharacterElement
																						   : SpellElement.GetValue();
	if (StackElement == ESpellElement::None)
	{
		return Sources; // CL-24: a broken or empty source pushes no element, so nothing stacks with it
	}

	Sources.Add(Picked);
	for (const EInfusionSourceOption Option : GetAvailableInfusionSources(Actor))
	{
		const bool bSameSeat = Option == Picked || (IsAdapter(Option) && IsAdapter(Picked));
		if (bSameSeat || Option == EInfusionSourceOption::None || Option == EInfusionSourceOption::Raw)
		{
			continue;
		}
		if (ElementOf(Option) == StackElement)
		{
			Sources.Add(Option);
		}
	}

	if (Sources.Num() > 1)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] %s: %d same-element (%s) infusion sources stack (D-174)"),
			   *Actor->GetName(), Sources.Num(), *UEnum::GetValueAsString(StackElement));
	}
	return Sources;
}

int32 UActionExecutor::GetSameElementSourceCount(AActor *Actor, const FAction &Action) const
{
	return GetSameElementInfusionSources(Actor, Action).Num();
}

int32 UActionExecutor::CountHPPayingInfusionSources(AActor *Actor, const FAction &Action) const
{
	// Mirrors ApplySourceCommitCost's HP routing: Raw always, Innate on a spell only, Evolution.
	const bool bIsSpell = Action.ActionType == EActionType::Spell;
	const auto PaysHP = [bIsSpell](EInfusionSourceOption Source)
	{
		return Source == EInfusionSourceOption::Raw || Source == EInfusionSourceOption::Evolution ||
			   (Source == EInfusionSourceOption::Innate && bIsSpell);
	};
	TArray<EInfusionSourceOption> Sources = GetSameElementInfusionSources(Actor, Action);
	if (Sources.Num() == 0)
	{
		Sources.Add(Action.SelectedSource); // no stack: the picked source alone
	}
	int32 Count = 0;
	for (const EInfusionSourceOption Source : Sources)
	{
		Count += PaysHP(Source) ? 1 : 0;
	}
	return Count;
}

FString UActionExecutor::GetSameElementStackString(AActor *Actor, const FAction &Action) const
{
	const TArray<EInfusionSourceOption> Sources = GetSameElementInfusionSources(Actor, Action);
	if (Sources.Num() == 0)
	{
		return TEXT("no same-element stack");
	}
	TArray<FString> Names;
	for (const EInfusionSourceOption Source : Sources)
	{
		Names.Add(UEnum::GetValueAsString(Source));
	}
	return FString::Printf(TEXT("%s x%d: %s (buildup x%.2f)"),
						   *UEnum::GetValueAsString(GetElementForSourceOption(Actor, Sources[0])), Sources.Num(),
						   *FString::Join(Names, TEXT(", ")), InfusionConstants::SameElementBuildupMultiplier(Sources.Num()));
}

ESpellElement UActionExecutor::ResolveSpellCastElement(AActor *Caster, const USpellData *Spell, ESpellElement PickedBDPool) const
{
	if (!Spell)
	{
		return ESpellElement::None;
	}

	// 1. Fixed-element spells pass through unchanged. Only Generic is polymorphic;
	//    None and every concrete element keep their authored value.
	if (Spell->Element != ESpellElement::Generic)
	{
		return Spell->Element;
	}

	USpellData *const MutableSpell = const_cast<USpellData *>(Spell);

	// 2. Broken Darkness: a Generic spell's element is the POOL it occupies, NOT the
	//    caster's innate (Darkness). ResolveSpellSource collapses every BD pool to
	//    Innate, losing the pool, so walk the loadout directly here — mirrors
	//    ULoadoutComponent::GetAvailableSpells (:1524) / FCombatCapabilities::BuildFrom (:92).
	//    InnateSpells is the always-available Darkness pool; BDSpellPools are the
	//    absorbed-element pools. GetActiveLoadout reads the same SavedLoadout that
	//    ResolveSpellSource walks, so the BD and non-BD paths stay consistent.
	if (UCharacterDataComponent *CharComp = GetCharacterDataComponent(Caster))
	{
		if (CharComp->IsBrokenDarkness())
		{
			if (ULoadoutComponent *LC = GetLoadoutComponent(Caster))
			{
				const FCombatLoadout &Loadout = LC->GetActiveLoadout();
				// D-301: the pool tab it was picked from wins (a Generic spell is listed in both); with no pick, the
				// absorbed element's list comes first, so a Generic starting spell's copy casts as the absorbed element
				if (PickedBDPool == ESpellElement::Darkness && Loadout.InnateSpells.Contains(MutableSpell))
				{
					return ESpellElement::Darkness;
				}
				if (const UBrokenDarknessManager *BDManager = Caster->FindComponentByClass<UBrokenDarknessManager>())
				{
					ESpellElement CastPool = ESpellElement::Darkness;
					if (Loadout.GetBDCastPool(BDManager->GetActivePool(), CastPool).Contains(MutableSpell))
					{
						return CastPool;
					}
				}
				if (Loadout.InnateSpells.Contains(MutableSpell))
				{
					return ESpellElement::Darkness;
				}
				for (const FBDElementSpellPool &Pool : Loadout.BDSpellPools)
				{
					if (Pool.Spells.Contains(MutableSpell))
					{
						return Pool.Element;
					}
				}
			}
			// Not found in any BD pool — fall through to the origin chain / unresolvable.
		}
	}

	// 3. A broken ring's Generic spell is non-elemental (Q-163b = B).
	if (const ULoadoutComponent *SpellLoadout = GetLoadoutComponent(Caster))
	{
		if (SpellLoadout->IsSpellFromBrokenRing(Spell))
		{
			return ESpellElement::None;
		}
	}

	// 4. Resolve via the spell's ORIGIN — where it is slotted (innate / ring / weapon /
	//    evolution), derived from ResolveSpellSource, NOT a player infusion pick.
	//    GetAllowedInfusionSourcesForSpell yields the origin source(s); the first maps
	//    to its element via GetElementForSourceOption. A Reality origin yields Reality
	//    (valid). A None result means the origin carries no element -> unresolvable below.
	const TArray<EInfusionSourceOption> Sources = GetAllowedInfusionSourcesForSpell(Caster, Spell);
	if (Sources.Num() > 0)
	{
		const ESpellElement Resolved = GetElementForSourceOption(Caster, Sources[0]);
		if (Resolved != ESpellElement::None)
		{
			return Resolved;
		}
	}

	// 5. Unresolvable — no slottable origin found, or the origin carries no element.
	UE_LOG(LogTemp, Warning,
		   TEXT("[ActionExecutor] Generic spell %s could not resolve a source element — defaulting to None"),
		   *Spell->Name);
	return ESpellElement::None;
}

float UActionExecutor::GetEffectiveEnergyCostEfficiencyMultiplier(AActor *Actor) const
{
	if (!Actor)
	{
		return 1.0f;
	}

	UCharacterData *CharData = GetCharacterData(Actor);
	if (!CharData)
	{
		return 1.0f;
	}

	// Efficiency multiplier — the unified getter (innate crystal-aware Mind + equipment
	// BonusEfficiency + attached EfficiencyStone, one clamp); the SAME source BD drain
	// and durability use, so all three Efficiency consumers share one shape. The raw
	// asset-formula fallback below is defensive and UNREACHABLE in practice
	// (GetCharacterData above already required the component); innate-only, NOT a
	// live alternate read path — kept purely as a guard.
	UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
	const float CharMult = CharComp
							   ? CharComp->GetEffectiveEfficiencyMultiplier()
							   : CharData->CalculateEfficiencyMultiplier();

	// Skill-effect-driven cost modifiers: SpellCostBuff reduces cost,
	// SpellCostDebuff increases it, ModifyEnergyCost contributes per the
	// authored sign convention (positive = cheaper, mirroring SpellCostBuff).
	// Clamped to [0.1x, 2.0x] so an actor can never get free spells or be
	// taxed beyond 2x base cost from skill-effect stacking.
	float SkillEffectMult = 1.0f;
	if (USkillEffectManager *SEM = GetSkillEffectManager())
	{
		const float CostBuff = SEM->GetTotalStatModifier(Actor, ESkillEffectType::SpellCostBuff);
		const float CostDebuff = SEM->GetTotalStatModifier(Actor, ESkillEffectType::SpellCostDebuff);
		const float ModifyEnergy = SEM->GetTotalStatModifier(Actor, ESkillEffectType::ModifyEnergyCost);
		SkillEffectMult = FMath::Clamp(
			1.0f - (CostBuff - CostDebuff + ModifyEnergy) / CombatConstants::STAT_PERCENT_DIVISOR,
			CombatConstants::SKILL_EFFECT_COST_MULT_MIN, CombatConstants::SKILL_EFFECT_COST_MULT_MAX);
	}

	return CharMult * SkillEffectMult;
}

FRuntimeAttachedItem UActionExecutor::ResolveInfusionAttachment(AActor *Actor, const FAction &Action) const
{
	// B-307: the resolver's attachment (empty for Raw / Innate / none).
	return Actor ? ResolveInfusionSource(Actor, Action.SelectedSource).Attached : FRuntimeAttachedItem();
}

// ============================================================
//  - Get BrokenDarknessManager
// ============================================================

UBrokenDarknessManager *UActionExecutor::GetBrokenDarknessManager(AActor *Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}
	return Actor->FindComponentByClass<UBrokenDarknessManager>();
}

// ============================================================
// Check and Roll for Break
// ============================================================
void UActionExecutor::CheckBrokenDarknessBreak(AActor *Actor, const FAction &Action, UCharacterData *CharData)
{
	UBrokenDarknessManager *BDManager = GetBrokenDarknessManager(Actor);
	if (!BDManager)
	{
		return; // Not a potential BD character
	}

	// Already transformed - no more break checks needed
	if (BDManager->IsTransformed())
	{
		return;
	}

	// Darkness gate: only innate-Darkness characters can break into Broken
	// Darkness. Non-Darkness Casters (and missing CharData) never roll.
	if (!CharData || CharData->InnateElement != ESpellElement::Darkness)
	{
		return;
	}

	// Compute this cast's requirement deficit and accrue strain. Spells strain off the SPELL's
	// requirements (+ an additive infusion deficit bonus); abilities strain off the active
	// WEAPON's requirements (no infusion bonus). Other action types don't strain.
	FString TriggerReason;
	const FWorldPillarLevels LiveLevels = GetLiveWorldLevels(Actor, *CharData);

	if (Action.ActionType == EActionType::Spell && Action.SpellData)
	{
		const int32 InfusionLevel = Action.SpellInfusionLevel;
		const bool bInfused = (InfusionLevel >= 1);
		const bool bOverReq = Action.SpellData->Requirements.GetTotalDeficit(LiveLevels) > 0;

		// Spell strains when over-requirement OR infused at L1/L2.
		if (!bOverReq && !bInfused)
		{
			return; // Spell within stats and not infused — no strain
		}

		if (bOverReq && bInfused)
		{
			TriggerReason = FString::Printf(TEXT("Requirement deficit + L%d Infusion"), InfusionLevel);
		}
		else if (bOverReq)
		{
			TriggerReason = TEXT("Requirement deficit");
		}
		else
		{
			TriggerReason = FString::Printf(TEXT("L%d Infusion"), InfusionLevel);
		}

		// Spell deficit = the spell's own requirement shortfall + an additive infusion bonus.
		int32 Deficit = Action.SpellData->Requirements.GetTotalDeficit(LiveLevels);
		if (InfusionLevel == 1)
		{
			Deficit += WoRTuning::Get().StrainInfusionDeficitL1;
		}
		else if (InfusionLevel >= 2)
		{
			Deficit += WoRTuning::Get().StrainInfusionDeficitL2;
		}

		BDManager->AddStrain(Deficit, TriggerReason);
	}
	// Attacks fold into Ability (attack/ability merge) but must NOT strain — gate them out with
	// !IsAttack() so a basic attack falls through (no strain), as when it was EActionType::Attack.
	else if (Action.ActionType == EActionType::Ability && Action.SkillData && !Action.SkillData->IsAttack())
	{
		const int32 InfusionLevel = Action.AbilityInfusionLevel;

		// Eligibility UNCHANGED: a source must be selected and resolve to the character's
		// innate (Darkness) element. Only the deficit SOURCE changes (ability-asset -> weapon).
		if (Action.SelectedSource == EInfusionSourceOption::None)
		{
			return;
		}

		const ESpellElement SourceElement =
			GetElementForSourceOption(Actor, Action.SelectedSource);
		if (SourceElement != CharData->InnateElement)
		{
			return;
		}

		// Abilities strain off the ACTIVE WEAPON's requirement deficit (design). Unarmed ->
		// no weapon requirements -> clean no-op. No infusion deficit bonus for abilities.
		ULoadoutComponent *LC = GetLoadoutComponent(Actor);
		UWeaponData *Weapon = LC ? LC->GetActiveWeapon() : nullptr;
		if (!Weapon)
		{
			return;
		}

		const int32 Deficit = Weapon->Requirements.GetTotalDeficit(LiveLevels);
		if (Deficit <= 0)
		{
			return; // Caster qualifies for the weapon — no strain.
		}

		TriggerReason = FString::Printf(
			TEXT("Innate Darkness infused ability over weapon requirements (L%d)"), InfusionLevel);

		BDManager->AddStrain(Deficit, TriggerReason);
	}
	// Other action types don't strain — fall through (no-op).
}

// ============================================================
// Process Forbidden Element Cast
// ============================================================
void UActionExecutor::ProcessForbiddenElementCast(AActor *Actor, ESpellElement Element, float BaseDamage)
{
	if (!Actor)
		return;

	// Use IsBrokenDarkness() helper to cover both runtime-transformed
	// and character-created BD characters. Forbidden-element self-damage
	// applies whenever the character is behaviourally BD, regardless of
	// how they got there.
	UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (!CharComp || !CharComp->IsBrokenDarkness())
	{
		return;
	}

	UBrokenDarknessManager *BDManager = GetBrokenDarknessManager(Actor);
	if (!BDManager)
	{
		return; // Defensive — character-created BDs should have a manager but verify
	}

	// ProcessForbiddenCast checks if element is forbidden internally
	BDManager->ProcessForbiddenCast(Element, BaseDamage);
}

// ========================================
// DEBUG
// ========================================

ULoadoutComponent *UActionExecutor::GetLoadoutComponent(AActor *Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}
	return Actor->FindComponentByClass<ULoadoutComponent>();
}

const FWeaponInventoryEntry *UActionExecutor::ResolveActiveWeaponEntry(AActor *Actor) const
{
	// Mirrors LoadoutComponent::GetActiveWeapon() resolution, which selects the SAME loadout entry as
	// GetActiveWeaponLoadout() (identical Generic dual-weapon bShowPrimary toggle and
	// ring/evolution-primary fallbacks). Returning the entry instead of the asset gives
	// callers the instance .Tier. Null entry → caller keeps its asset-tier fallback.
	if (ULoadoutComponent *LC = GetLoadoutComponent(Actor))
	{
		if (const FWeaponLoadoutEntry *WeaponLoadout = LC->GetActiveWeaponLoadout())
		{
			return &WeaponLoadout->WeaponEntry;
		}
	}
	return nullptr;
}

bool UActionExecutor::CanUseAbility(AActor *Actor, UAbilityData *Ability) const
{
	if (!Actor || !Ability)
	{
		return false;
	}

	// Check LoadoutComponent first (new system)
	ULoadoutComponent *Loadout = GetLoadoutComponent(Actor);
	if (Loadout && Loadout->IsReadyForBattle())
	{
		TArray<UAbilityData *> Available = Loadout->GetAvailableAbilities();
		return Available.Contains(Ability);
	}
	return false;
}

bool UActionExecutor::CanUseSpell(AActor *Actor, USpellData *Spell) const
{
	if (!Actor || !Spell)
	{
		return false;
	}

	// Check LoadoutComponent first (new system)
	ULoadoutComponent *Loadout = GetLoadoutComponent(Actor);
	if (Loadout && Loadout->IsReadyForBattle())
	{
		TArray<USpellData *> Available = Loadout->GetAvailableSpells();
		return Available.Contains(Spell);
	}

	return false;
}

// ==================== MOVEMENT INTEGRATION ====================

float UActionExecutor::GetExecutionRange(const FAction &Action) const
{
	switch (Action.ActionType)
	{
	case EActionType::Ability:
		// Merged (Cluster 2): melee skills warp to ExecutionRange; ranged don't approach. Reads the
		// unified pointer; the gate is on ExecutionType (on USkillDataBase — IsMelee() is ability-only).
		// The old Attack path's unconditional read + 100.0f null-fallback is dropped: attacks default
		// ExecutionType=Melee (so melee attacks are unchanged) and always resolve a skill by dispatch.
		if (USkillDataBase *Skill = ResolveActionSkill(Action))
		{
			if (Skill->ExecutionType == EAbilityExecutionType::Melee)
			{
				return Skill->ExecutionRange;
			}
		}
		return 0.0f;

	case EActionType::Spell:
		// Melee spells warp like melee abilities; ranged spells don't approach.
		// (USpellData has no IsMelee() helper — gate on ExecutionType directly; the
		//  field lives on USkillDataBase, which spells inherit.)
		if (Action.SpellData && Action.SpellData->ExecutionType == EAbilityExecutionType::Melee)
		{
			return Action.SpellData->ExecutionRange;
		}
		return 0.0f; // ranged spells don't approach

	default:
		return 0.0f;
	}
}

void UActionExecutor::BeginSkillExecution(AActor *Actor)
{
	if (!CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] BeginSkillExecution called but no active context"));
		return;
	}

	UCharacterData *CharData = PendingExecutionCharData;
	const FAction &Action = CurrentExecutionContext->Action;
	const int32 ActionSerial = AsyncActionSerial;

	if (!Actor || !CharData)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] BeginSkillExecution - missing actor or char data"));
		CancelAsyncAction();
		return;
	}

	// Execution-start facing — ONE rule: nearest living enemy (same-column
	// first, else closest alive; arena center when none). Movement-independent.
	if (UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(GetWorld()))
	{
		Grid->UpdateActorFacing(Actor, CachedArenaCenter);
	}

	// Warp approach target (W1, additive — the spike's warp productionized).
	// One named target ("Warp") covers the whole montage chain; only montages
	// authored with a Motion Warping window consume it — in-place content
	// ignores it entirely. Striking position reuses the legacy approach
	// formula: ExecutionRange short of the target, on the caster's Z plane.
	{
		AActor *PrimaryTarget = nullptr;
		for (AActor *Candidate : Action.Targets)
		{
			if (IsValid(Candidate))
			{
				PrimaryTarget = Candidate;
				break;
			}
		}

		if (PrimaryTarget)
		{
			if (UMotionWarpingComponent *Warp = GetOrCreateWarpComponent(Actor))
			{
				const FVector CasterLoc = Actor->GetActorLocation();
				const FVector TargetLoc = PrimaryTarget->GetActorLocation();
				FVector DirToTarget = TargetLoc - CasterLoc;
				DirToTarget.Z = 0;
				DirToTarget.Normalize();

				const float StrikeRange = GetExecutionRange(Action) + ApproachWarp::GetSizeReach(PrimaryTarget);  // S-74
				const FVector WarpLoc = ApproachWarp::GetStrikePosition(CasterLoc, TargetLoc, StrikeRange); // B-424: shared with the camera
				const FRotator WarpRot = DirToTarget.IsNearlyZero()
											 ? Actor->GetActorRotation()
											 : DirToTarget.Rotation();

				Warp->AddOrUpdateWarpTargetFromLocationAndRotation(
					CombatConstants::WARP_TARGET_NAME, WarpLoc, WarpRot);
				UE_LOG(LogTemp, Verbose, TEXT("[Warp] approach target %s (range %.0f)"),
					   *WarpLoc.ToCompactString(), StrikeRange);
			}
		}
	}

	// Bind to action animation end BEFORE executing (so we catch the animation).
	// Guarded on montage presence: a clipless skill plays nothing, so
	// OnActionMontageEnded would never fire and the action would hang on
	// bWaitingForAnimationEnd until the TimeoutDuration failsafe. Skipping the
	// bind lets the no-animation branch at the end of this function finalize now.
	if (ActionPlaysMontage(Action))
	{
		BindActionAnimationEnd(Actor);
	}

	// Runner notify spine (Stage 12): UCombatNotify Family/Index for all three
	// paths. Additive — montages without UCombatNotify instances fire nothing.
	BindCombatNotify(Actor);

	// Execute the action (plays animation)
	switch (Action.ActionType)
	{
	case EActionType::Spell:
		ExecuteSpellAsync(Actor, Action, CharData);
		break;
	case EActionType::Ability:
		// Merged dispatch: attacks fold into Ability (Cluster 3) and route to ExecuteSkillAsync, which
		// reads the unified skill pointer (ResolveActionSkill).
		ExecuteSkillAsync(Actor, Action, CharData);
		break;
	default:
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] Unexpected action type in BeginSkillExecution"));
		UnbindActionAnimationEnd(Actor);
		UnbindCombatNotify(Actor);
		FinalizeAsyncAction();
		return;
	}

	// B-166: a skill can fail and finalize inside the execute call above (no valid targets, no
	// energy, infusion refused), which clears the context; its completion may even have started
	// the next action. Either way there is nothing of this action left to time out or wait for.
	if (!CurrentExecutionContext.IsSet() || AsyncActionSerial != ActionSerial)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Action finished during execution - no timeout needed"));
		if (!CurrentExecutionContext.IsSet())
		{
			// FinalizeAsyncAction doesn't unbind; a newer action would own these bindings.
			UnbindActionAnimationEnd(Actor);
			UnbindCombatNotify(Actor);
		}
		return;
	}

	// Set timeout timer as failsafe
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			AsyncTimeoutHandle,
			this,
			&UActionExecutor::OnAsyncActionTimeout,
			CurrentExecutionContext->TimeoutDuration,
			false);
	}

	// Check if animation was actually played.
	// If not waiting for animation (no montage), gate on defenses via TryFinalize.
	if (!bWaitingForAnimationEnd)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] No animation to wait for"));
		if (CVarCombatInstantImpacts.GetValueOnGameThread())
		{
			FinishMontagelessAction(Actor, ActionSerial);
		}
		else
		{
			ScheduleMontagelessResolve(Actor, ActionSerial);
		}
	}
	// Otherwise, OnActionAnimationEnded will call TryFinalizeAsyncAction
}

void UActionExecutor::ScheduleMontagelessResolve(AActor *Actor, int32 ActionSerial)
{
	UWorld *World = GetWorld();
	if (!World)
	{
		FinishMontagelessAction(Actor, ActionSerial);
		return;
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[ActionExecutor] %s has no montage: a stand-in swing releases it in %.1fs (a spell then flies to its target, the hit on arrival), defended (S-80)"),
		   *GetNameSafe(GetCurrentSkillData()), MONTAGELESS_RESOLVE_SECONDS);
	ScheduleDefenseCue(nullptr, MONTAGELESS_RESOLVE_SECONDS);
	const TWeakObjectPtr<AActor> WeakActor = Actor;
	FTimerHandle ResolveHandle;
	World->GetTimerManager().SetTimer(ResolveHandle, FTimerDelegate::CreateWeakLambda(this, [this, WeakActor, ActionSerial]()
	{
		FinishMontagelessAction(WeakActor.Get(), ActionSerial);
	}), MONTAGELESS_RESOLVE_SECONDS, false);
}

void UActionExecutor::FinishMontagelessAction(AActor *Actor, int32 ActionSerial)
{
	if (!CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress || AsyncActionSerial != ActionSerial)
	{
		return;  // the action ended another way (its failsafe, an interrupt) before the stand-in swing
	}
	const FAction Action = CurrentExecutionContext->Action;
	ResolveMontagelessAction(Action);
	if (!CurrentExecutionContext.IsSet() || AsyncActionSerial != ActionSerial)
	{
		// It finished this action (and may have started the next): nothing left to finalize here.
		if (!CurrentExecutionContext.IsSet() && Actor)
		{
			UnbindActionAnimationEnd(Actor);
			UnbindCombatNotify(Actor);
		}
		return;
	}
	if (CurrentExecutionContext->AreAllDefensesResolved())
	{
		bAllDefensesResolved = true;
	}
	TryFinalizeAsyncAction();
}

void UActionExecutor::ResolveMontagelessAction(const FAction &Action)
{
	if (!CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress)
	{
		return;
	}
	// The last impact (or an Instant spell) can finish this action and start the next one synchronously (a
	// deferred fire); everything below must stop the moment the action it began with is gone.
	const int32 ActionSerial = AsyncActionSerial;
	const auto ThisActionGone = [this, ActionSerial]()
	{
		return !CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress || AsyncActionSerial != ActionSerial;
	};
	if (Action.ActionType == EActionType::Spell)
	{
		// The SpellRelease notify's work (primary cast entry, or the loose VFX path), with no notify to wait for.
		if (PendingSpellCaster && PendingSpellData)
		{
			OnSpellAnimNotify(FName("SpellRelease"));
		}
		// B-032d: with no montage there are no Cast notifies, so the later cast entries go out now too, in order;
		// each of their arrivals is one of the target's per-impact impacts.
		for (int32 EntryIndex = 1; !ThisActionGone() && PendingSpellCaster && PendingSpellData &&
								   PendingSpellData->CastArray.IsValidIndex(EntryIndex);
			 ++EntryIndex)
		{
			DispatchSpellCast(PendingSpellCaster, PendingSpellData, PendingResolvedElement, PendingSpellData->CastArray[EntryIndex],
							  PendingSpellSize, PendingSpellTargets, PendingSpellDamage, EntryIndex);
		}
		return;
	}
	const USkillDataBase *Skill = GetCurrentSkillData();
	const int32 HitCount = Skill ? Skill->HitCount : 0;
	// No animation is playing, so each defender's window closes as its last impact lands.
	CurrentExecutionContext->bAnimationFinished = true;
	for (int32 Index = 0; Index < HitCount; ++Index)
	{
		if (ThisActionGone())
		{
			return; // the impact killed, interrupted or finished the action
		}
		RouteImpactFrame(Index); // B-043c: through the skill's ability when it runs the action
	}
	if (!ThisActionGone())
	{
		// Any window still expecting impacts (fewer authored than expected) closes now, as at a montage's end.
		ReconcileCountBasedDefenseWindows(*CurrentExecutionContext, GetDefenseSystem());
	}
}

void UActionExecutor::ReconcileDefenseWindowsAtAnimationEnd()
{
	if (!CurrentExecutionContext.IsSet())
	{
		return;
	}
	const int32 ActionSerial = AsyncActionSerial;
	LandFallbackImpacts();
	if (!CurrentExecutionContext.IsSet() || AsyncActionSerial != ActionSerial)
	{
		return; // a fallback impact killed, interrupted or finished the action
	}
	ReconcileCountBasedDefenseWindows(*CurrentExecutionContext, GetDefenseSystem());
}

void UActionExecutor::LandFallbackImpacts()
{
	if (!CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress ||
		CurrentExecutionContext->Action.ActionType != EActionType::Ability)
	{
		return; // spells land their impacts at their arrivals; a window they never reach closes per impact (ApplyRemainingImpacts)
	}
	// An ability that fires projectiles (a projectile cast entry) may still have one flying: its impacts are not the
	// swing's to land. Skipped whole; its window waits for the arrival (S-128), else the failsafe lands the rest.
	const USkillDataBase *FallbackSkill = GetCurrentSkillData();
	if (FallbackSkill && FallbackSkill->CastArray.ContainsByPredicate([](const FSkillCastEntry &Entry)
		{
			return Entry.DeliveryType == ESpellDeliveryType::Projectile;
		}))
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[ImpactFrame] %s fires projectiles: no fallback impacts at the swing's end (B-032d)"),
			   *GetNameSafe(FallbackSkill));
		return;
	}

	// The impacts no Impact notify landed, the same for every defender (one swing hits them all).
	int32 FirstMissing = TNumericLimits<int32>::Max();
	int32 ExpectedImpacts = 0;
	for (const auto &Pair : CurrentExecutionContext->PendingDefenses)
	{
		const FPendingDefenseContext &Ctx = Pair.Value;
		if (Ctx.ExpectedImpacts > Ctx.ImpactsLanded)
		{
			FirstMissing = FMath::Min(FirstMissing, Ctx.ImpactsLanded);
			ExpectedImpacts = FMath::Max(ExpectedImpacts, Ctx.ExpectedImpacts);
		}
	}
	if (ExpectedImpacts == 0)
	{
		return;
	}

	UE_LOG(LogWoRCombat, Log, TEXT("[ImpactFrame] %s: no Impact notify for impacts %d-%d; they land now, at the animation's end (B-032d fallback)"),
		   *GetNameSafe(GetExecutingActor()), FirstMissing, ExpectedImpacts - 1);

	// Same code as a real Impact notify (defense per impact, AI press, interrupt check), routed through the running
	// ability when it listens (B-043c). The animation is over, so each window closes as its last impact lands.
	const int32 ActionSerial = AsyncActionSerial;
	CurrentExecutionContext->bAnimationFinished = true;
	for (int32 Index = FirstMissing; Index < ExpectedImpacts; ++Index)
	{
		if (!CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress || AsyncActionSerial != ActionSerial)
		{
			return; // the impact killed, interrupted or finished the action
		}
		RouteImpactFrame(Index);
	}
}

UCombatAnimInstance *UActionExecutor::GetCombatAnimInstance(AActor *Actor) const
{
	ACharacter *Character = Cast<ACharacter>(Actor);
	if (Character && Character->GetMesh())
	{
		return Cast<UCombatAnimInstance>(Character->GetMesh()->GetAnimInstance());
	}
	return nullptr;
}

void UActionExecutor::PlayActionMontageOnActor(AActor *Actor, UAnimMontage *Montage, float PlayRate, const FApproachBurst *Burst)
{
	if (!Actor || !Montage)
	{
		return;
	}

	UCombatAnimInstance *CombatAnim = GetCombatAnimInstance(Actor);
	if (CombatAnim)
	{
		CombatAnim->PlayActionMontage(Montage, PlayRate);
	}
	else if (ACharacter *Character = Cast<ACharacter>(Actor))
	{
		// Fallback: Direct character montage
		Character->PlayAnimMontage(Montage, PlayRate);
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Playing montage %s via fallback"), *Montage->GetName());
	}
	// B-231: the clients' copies play it too (the executor runs on the server only).
	if (UCombatPresentationComponent *Presentation = UCombatPresentationComponent::Find(Actor))
	{
		Presentation->SendMontage(Montage, PlayRate);
	}

	// Telegraph scan (purely cosmetic — opens no window, gates no input, touches no difficulty).
	// For each authored telegraph on this montage's notifies, schedule its VFX tell to play
	// TelegraphLeadSeconds (wall-clock) BEFORE the notify fires. The notify's montage-local trigger
	// time is divided by the play rate so the lead is rate-INDEPENDENT (a speed buff doesn't shorten
	// the warning). A lead longer than the time-to-notify fires the tell at montage start (clamp).
	// Per-montage: each leg of the Ritual/Skill/Return chain scans its own notifies at its own start.
	const float Rate = FMath::Max(0.1f, PlayRate);
	PredictedImpacts.Reset();
	for (const FAnimNotifyEvent &Event : Montage->Notifies)
	{
		const UCombatNotify *CN = Cast<UCombatNotify>(Event.Notify);
		const float PlainSeconds = Event.GetTriggerTime() / Rate;
		const float NotifySeconds = Burst ? ApproachWarp::GetStretchedSeconds(*Burst, PlainSeconds) : PlainSeconds;  // S-17b
		if (CN && IsDefendableNotify(*CN) && MontagePhase != EMontagePhase::Approach)  // S-115: a dash's own notifies are no hits
		{
			if (MontagePhase != EMontagePhase::Skill || NotifySeconds >= SkillCuesGivenUntil)  // S-136: else cued during the dash
			{
				ScheduleDefenseCue(nullptr, NotifySeconds);  // S-17
			}
			// S-17c: every impact, not only the first (a multi-hit logs each)
			if (CN->Family == ECombatNotifyFamily::Impact && !PredictedImpacts.Contains(CN->Index) && GetWorld())
			{
				PredictedImpacts.Add(CN->Index, GetWorld()->GetTimeSeconds() + NotifySeconds);
				UE_LOG(LogWoRCombat, Log, TEXT("[DefenseCue] %s %s: impact %d due in %.2f s (%.2f s before the hop is slowed)"),
					   *Actor->GetName(), *Montage->GetName(), CN->Index, NotifySeconds, PlainSeconds);
			}
		}
		if (!CN || CN->TelegraphLeadSeconds <= 0.0f || CN->Telegraph.VFX.IsNull())
		{
			continue; // no telegraph authored on this notify
		}

		const float FireDelay = NotifySeconds - CN->TelegraphLeadSeconds;
		if (FireDelay <= 0.0f)
		{
			// Lead exceeds the time before the notify — fire the tell now (montage start).
			SpawnVFXArrayEntry(CN->Telegraph, 0);
			continue;
		}

		if (UWorld *World = GetWorld())
		{
			FTimerHandle Handle;
			World->GetTimerManager().SetTimer(
				Handle,
				FTimerDelegate::CreateLambda([this, Tell = CN->Telegraph]()
				{
					// Guard a stale fire — a cancelled action clears these timers, but belt-and-suspenders.
					if (CurrentExecutionContext.IsSet() && CurrentExecutionContext->bInProgress)
					{
						SpawnVFXArrayEntry(Tell, 0);
					}
				}),
				FireDelay, false);
			TelegraphTimerHandles.Add(Handle);
		}
	}
}

bool UActionExecutor::IsDefendableNotify(const UCombatNotify &Notify) const
{
	if (Notify.Family == ECombatNotifyFamily::Impact)
	{
		return true;
	}
	// A cast lands where it is cast, but a projectile lands on arrival: its cue is set at launch (SpawnProjectileActor).
	const USkillDataBase *Skill = Notify.Family == ECombatNotifyFamily::Cast ? GetCurrentSkillData() : nullptr;
	return Skill && Skill->CastArray.IsValidIndex(Notify.Index) && Skill->CastArray[Notify.Index].DeliveryType != ESpellDeliveryType::Projectile;
}

void UActionExecutor::ScheduleDefenseCue(AActor *OnlyDefender, float SecondsToImpact)
{
	UWorld *World = GetWorld();
	if (!World)
	{
		return;
	}
	const float CueSeconds = DefenseCueRules::GetCueSeconds(SecondsToImpact);
	const TWeakObjectPtr<AActor> Only = OnlyDefender;
	const bool bOnlyOne = OnlyDefender != nullptr;
	auto Fire = [this, Only, bOnlyOne, CueSeconds]()
	{
		UDefenseSystem *DefenseSys = GetDefenseSystem();
		if (!DefenseSys || !CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress)
		{
			return;
		}
		// Read at fire time: the windows may open after the montage starts, and a defender already hit for every impact needs no cue.
		for (const TPair<TWeakObjectPtr<AActor>, FPendingDefenseContext> &Pair : CurrentExecutionContext->PendingDefenses)
		{
			AActor *Defender = Pair.Key.Get();
			const bool bStillToBeHit = Pair.Value.ExpectedImpacts == 0 || Pair.Value.ImpactsLanded < Pair.Value.ExpectedImpacts;  // 0: a timer-closed window
			if (Defender && bStillToBeHit && (!bOnlyOne || Defender == Only.Get()))
			{
				DefenseSys->OnDefenseCueTriggered.Broadcast(Defender, CueSeconds);
			}
		}
	};
	const float Delay = DefenseCueRules::GetCueDelay(SecondsToImpact);
	if (Delay <= 0.0f)
	{
		Fire();
		return;
	}
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda(Fire), Delay, false);
	TelegraphTimerHandles.Add(Handle);  // cleared with the telegraphs when the action ends or is cancelled
}

void UActionExecutor::BindActionAnimationEnd(AActor *Actor)
{
	UCombatAnimInstance *CombatAnim = GetCombatAnimInstance(Actor);
	if (CombatAnim)
	{
		// Remove first to prevent duplicate binding error
		CombatAnim->OnActionMontageEnded.RemoveDynamic(this, &UActionExecutor::OnActionAnimationEnded);
		CombatAnim->OnActionMontageEnded.AddDynamic(this, &UActionExecutor::OnActionAnimationEnded);
		bWaitingForAnimationEnd = true;
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Bound to OnActionMontageEnded for %s"), *Actor->GetName());
	}
}

void UActionExecutor::UnbindActionAnimationEnd(AActor *Actor)
{
	UCombatAnimInstance *CombatAnim = GetCombatAnimInstance(Actor);
	if (CombatAnim)
	{
		CombatAnim->OnActionMontageEnded.RemoveDynamic(this, &UActionExecutor::OnActionAnimationEnded);
	}
	bWaitingForAnimationEnd = false;
}

void UActionExecutor::OnActionAnimationEnded(UAnimMontage *Montage, bool bInterrupted)
{
	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] OnActionAnimationEnded - bWaitingForAnimationEnd: %s, PendingActor: %s, Phase: %d"),
		   bWaitingForAnimationEnd ? TEXT("TRUE") : TEXT("FALSE"),
		   PendingExecutionActor ? *PendingExecutionActor->GetName() : TEXT("NULL"),
		   (int32)MontagePhase);

	if (!bWaitingForAnimationEnd)
	{
		return;
	}

	// 2b: a deferred ARM turn's ritual cast ended (or was interrupted) — complete
	// the arm and end the turn. Routed BEFORE the chain dispatch AND the interrupt
	// branch: an interrupted ritual cast still completes the arm (costs are paid
	// and the ritual already queued — interrupting the channel doesn't un-arm it).
	if (bArmingRitual)
	{
		FinishArmTurn(PendingExecutionActor);
		return;
	}

	// Montage-identity guard (return-skip fix): ignore an end for ANY montage that
	// is NOT the chain leg currently playing. On an Execution fire the skill montage
	// plays over a residual action montage; that residual's blended-out Montage_Stop
	// fires OnActionMontageEnded(residual, bInterrupted=true). Without this guard the
	// bInterrupted branch below runs FinishMontageChain -> clears bWaitingForAnimationEnd
	// mid-chain -> finalize through the open gate -> the real Return leg is skipped.
	// A genuine interrupt of the actual chain montage (ended == CurrentChainMontage)
	// still falls through and ends the chain, as it should.
	if (Montage != CurrentChainMontage)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Ignoring spurious montage end %s (chain leg is %s)"),
			   Montage ? *Montage->GetName() : TEXT("<null>"),
			   CurrentChainMontage ? *CurrentChainMontage->GetName() : TEXT("<null>"));
		return;
	}

	// Chain-owned handles (return-skip fix A): advance off ChainActor/ChainSkill,
	// NOT PendingExecutionActor/GetCurrentSkillData() — on a deferred fire finalize
	// nulls PendingExecutionActor mid-Skill; reading it here would strand Return.
	AActor *Actor = ChainActor.Get();
	USkillDataBase *Skill = ChainSkill;

	// Lost actor/skill or interrupted → close the chain immediately (finalize with
	// the facing reassert). Matches today's interrupted/dropped-actor paths, which
	// skipped the remaining legs and fell straight through to finalize.
	if (bInterrupted || !Actor || !Skill)
	{
		FinishMontageChain(Actor);
		return;
	}

	// Advance the explicit chain. Chained montages play NEXT-TICK (not same-frame):
	// the anim instance resumes stance on montage end and would stomp a same-frame
	// action montage (spike finding). The first montage played immediately from
	// BeginMontageChain; only these transitions are deferred.
	switch (MontagePhase)
	{
	case EMontagePhase::Ritual:
	case EMontagePhase::Approach:
	{
		const bool bFromRitual = MontagePhase == EMontagePhase::Ritual;
		UE_LOG(LogTemp, Verbose, TEXT("[Montage] %s ended - advancing to %s"), bFromRitual ? TEXT("Ritual") : TEXT("Approach"),
			   bFromRitual ? TEXT("Approach") : TEXT("Skill"));
		TWeakObjectPtr<AActor> WeakActor = Actor;
		GetWorld()->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateWeakLambda(this, [this, WeakActor, bFromRitual]()
											 {
				if (bWaitingForAnimationEnd && WeakActor.IsValid())
				{
					if (bFromRitual)
					{
						PlayApproachStep(WeakActor.Get(), ChainSkill);
					}
					else
					{
						PlaySkillStep(WeakActor.Get(), ChainSkill);
					}
				}
				else if (bWaitingForAnimationEnd)
				{
					FinishMontageChain(nullptr); // B-067: actor destroyed between legs
				} }));
		return;
	}

	case EMontagePhase::Skill:
	{
		UE_LOG(LogTemp, Verbose, TEXT("[Montage] Skill ended - advancing to Return"));
		GetWorld()->GetTimerManager().ClearTimer(SpellRecoveryCutTimer);  // S-123 review: the cast ended by itself; a cut now would start the return twice

		// Stage 1 "later of" close: the hitting animation has ended. Reconcile/close the
		// count-based melee windows here (the animation is normally the LATER signal, so
		// this is what actually closes them) BEFORE the warp-back Return leg. An attack
		// with fewer Impact notifies than ExpectedImpacts still closes here, not at 8s.
		// B-032d: its missing impacts land first, one by one (LandFallbackImpacts).
		const int32 SkillActionSerial = AsyncActionSerial;
		ReconcileDefenseWindowsAtAnimationEnd();
		if (MontagePhase != EMontagePhase::Skill || AsyncActionSerial != SkillActionSerial)
		{
			// A fallback impact interrupted or finished the action (it already started its own Return leg or finalized);
			// desktop review: with action pips the next action may already be in its own Skill phase.
			return;
		}

		TWeakObjectPtr<AActor> WeakActor = Actor;
		GetWorld()->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateWeakLambda(this, [this, WeakActor]()
											 {
				if (bWaitingForAnimationEnd && WeakActor.IsValid())
				{
					PlayReturnStep(WeakActor.Get(), ChainSkill);
				}
				else if (bWaitingForAnimationEnd)
				{
					FinishMontageChain(nullptr); // B-067: actor destroyed between legs
				} }));
		return;
	}

	case EMontagePhase::Return:
	default:
		FinishMontageChain(Actor);
		return;
	}
}

void UActionExecutor::BindSpellNotify(AActor *Actor)
{
	UCombatAnimInstance *AnimInst = GetCombatAnimInstance(Actor);
	if (AnimInst)
	{
		AnimInst->OnActionNotify.AddDynamic(this, &UActionExecutor::OnSpellAnimNotify);
	}
}

void UActionExecutor::UnbindSpellNotify(AActor *Actor)
{
	UCombatAnimInstance *AnimInst = GetCombatAnimInstance(Actor);
	if (AnimInst)
	{
		AnimInst->OnActionNotify.RemoveDynamic(this, &UActionExecutor::OnSpellAnimNotify);
	}
}

void UActionExecutor::ClearPendingSpellData()
{
	if (PendingSpellCaster)
	{
		UnbindSpellNotify(PendingSpellCaster);
	}
	PendingSpellCaster = nullptr;
	PendingSpellData = nullptr;
	PendingSpellTargets.Empty();
	PendingSpellSize = 1.0f;
	PendingSpellDamage = 0;
	bPendingSpellIsBrokenDarkness = false;
	PendingResolvedElement = ESpellElement::None;
}

void UActionExecutor::OnSpellAnimNotify(FName NotifyName)
{
	if (!PendingSpellCaster || !PendingSpellData)
	{
		return;
	}

	if (NotifyName == FName("SpellCastStart"))
	{
		// D5 reader switch (SC5): the Muzzle-role VFXArray entry is
		// authoritative when present; loose MuzzleVFX is the fallback. Entry
		// Scale multiplies the action size (migrated entries carry Scale=1.0
		// → byte-identical) and bElementTinted gates the tint. The spawn
		// stays caster-anchored — "the muzzle" — exotic attach modes are the
		// index-driven notify path's job (SC2).
		const FSkillVFXEntry *MuzzleEntry = GetVFXEntryByRole(PendingSpellData, EVFXRole::Muzzle);
		UNiagaraSystem *MuzzleSystem = MuzzleEntry ? WoRHitchLog::LoadNoted(MuzzleEntry->VFX, TEXT("muzzle"))
												   : PendingSpellData->MuzzleVFX;
		if (MuzzleSystem)
		{
			FVector SpawnLocation = PendingSpellCaster->GetActorLocation();
			// TODO: Get hand socket location if available

			const float EntryScale = MuzzleEntry ? MuzzleEntry->Scale : 1.0f;
			const bool bTint = !MuzzleEntry || MuzzleEntry->bElementTinted;

			FHybridSpellColorData Colors = UHybridSpellColors::GetInfusionColors(
				PendingResolvedElement, bPendingSpellIsBrokenDarkness);

			UNiagaraComponent *MuzzleComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				GetWorld(),
				MuzzleSystem,
				SpawnLocation,
				PendingSpellCaster->GetActorRotation(),
				FVector(PendingSpellSize * EntryScale),
				true, true);

			if (MuzzleComp && bTint)
			{
				MuzzleComp->SetColorParameter(FName("CoreColor"), Colors.PrimaryColor);
			}

			UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] SpellCastStart - Muzzle VFX spawned%s"),
				   MuzzleEntry ? TEXT(" (VFXArray)") : TEXT(" (loose)"));
		}
	}
	else if (NotifyName == FName("SpellRelease"))
	{
		// D6 bridge: a spell WITH Cast entries fires its PRIMARY entry through
		// the same dispatch a UCombatNotify Family=Cast would — one spawn site
		// for both trigger paths, so current content (SpellRelease-authored
		// montages) delivers via the entry path. Empty CastArray → loose path.
		if (PendingSpellData->CastArray.Num() > 0)
		{
			DispatchSpellCast(PendingSpellCaster, PendingSpellData, PendingResolvedElement,
							  PendingSpellData->CastArray[0], PendingSpellSize,
							  PendingSpellTargets, PendingSpellDamage, 0);
			UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] SpellRelease - dispatched CastArray[0]"));
		}
		else
		{
			SpawnSpellVFX(PendingSpellCaster, PendingSpellData, PendingSpellSize,
						  PendingSpellTargets, PendingSpellDamage);
			UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] SpellRelease - Main spell VFX spawned (loose path)"));
		}
	}
}

// ==================== ABILITY EFFECT SYSTEM ====================

int32 UActionExecutor::GetUniqueEffectID()
{
	return ++EffectIDCounter;
}

TArray<AActor *> UActionExecutor::GetAllEnemies(AActor *User, int32 UserTeam)
{
	TArray<AActor *> Enemies;

	UGameInstance *GI = GetGameInstance();
	if (!GI)
		return Enemies;

	UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(GI);
	if (!TurnMgr)
		return Enemies;

	// Get combatants from both teams and filter
	for (int32 TeamIdx = 0; TeamIdx <= 1; TeamIdx++)
	{
		if (TeamIdx != UserTeam)
		{
			TArray<AActor *> TeamMembers = TurnMgr->GetTeamMembers(TeamIdx);
			Enemies.Append(TeamMembers);
		}
	}

	return Enemies;
}

TArray<AActor *> UActionExecutor::GetAllAllies(AActor *User, int32 UserTeam)
{
	TArray<AActor *> Allies;

	UGameInstance *GI = GetGameInstance();
	if (!GI)
		return Allies;

	UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(GI);
	if (!TurnMgr)
		return Allies;

	Allies = TurnMgr->GetTeamMembers(UserTeam);

	return Allies;
}

TArray<AActor *> UActionExecutor::GetAllCombatants()
{
	TArray<AActor *> All;

	UGameInstance *GI = GetGameInstance();
	if (!GI)
		return All;

	UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(GI);
	if (!TurnMgr)
		return All;

	// Get both teams
	All.Append(TurnMgr->GetTeamMembers(0));
	All.Append(TurnMgr->GetTeamMembers(1));

	return All;
}

void UActionExecutor::GetEffectTargets(
	AActor *User,
	const TArray<AActor *> &ActionTargets,
	ETargetType TargetType,
	ETargetCount TargetCount,
	int32 UserTeam,
	TArray<AActor *> &OutTargets)
{
	OutTargets.Empty();

	// Passive/triggered Double auto-resolve: pull N random distinct actors from a pool.
	auto AddRandomDistinct = [this](TArray<AActor *> Pool, int32 N, TArray<AActor *> &Out)
	{
		for (int32 i = 0; i < N && Pool.Num() > 0; ++i)
		{
			const int32 Idx = UBattleRandomSubsystem::RandRange(this, 0, Pool.Num() - 1);
			Out.Add(Pool[Idx]);
			Pool.RemoveAt(Idx);
		}
	};

	switch (TargetType)
	{
	case ETargetType::Self:
		OutTargets.Add(User);
		break;

	case ETargetType::Enemy:
		if (TargetCount == ETargetCount::All)
		{
			OutTargets = GetAllEnemies(User, UserTeam);
		}
		else if (TargetCount == ETargetCount::Double)
		{
			// Auto-resolve: 2 random distinct enemies.
			AddRandomDistinct(GetAllEnemies(User, UserTeam), 2, OutTargets);
		}
		else // Single — the enemy we attacked
		{
			if (ActionTargets.Num() > 0)
			{
				OutTargets.Add(ActionTargets[0]);
			}
		}
		break;

	case ETargetType::Ally:
		if (TargetCount == ETargetCount::All)
		{
			OutTargets = GetAllAllies(User, UserTeam);
		}
		else if (TargetCount == ETargetCount::Double)
		{
			// Auto-resolve: self + 1 random teammate.
			OutTargets.Add(User);
			TArray<AActor *> Others = GetAllAllies(User, UserTeam);
			Others.Remove(User);
			AddRandomDistinct(Others, 1, OutTargets);
		}
		else // Single — the chosen ally (B-621); the user when the action's target is not on its side (an enemy, none)
		{
			AActor *Chosen = ActionTargets.Num() > 0 ? ActionTargets[0] : nullptr;
			OutTargets.Add(Chosen && GetAllAllies(User, UserTeam).Contains(Chosen) ? Chosen : User);
		}
		break;

	case ETargetType::Anyone:
		if (TargetCount == ETargetCount::All)
		{
			OutTargets = GetAllCombatants();
		}
		else if (TargetCount == ETargetCount::Double)
		{
			// Auto-resolve: 2 random distinct combatants (either team).
			AddRandomDistinct(GetAllCombatants(), 2, OutTargets);
		}
		else // Single — the action target
		{
			if (ActionTargets.Num() > 0)
			{
				OutTargets.Add(ActionTargets[0]);
			}
		}
		break;
	}
}

void UActionExecutor::ApplySkillEffects(
	AActor *User,
	const TArray<AActor *> &Targets,
	const TArray<FGatheredEffect> &Effects,
	const FString &SourceName,
	FActionResult &Result,
	bool bCausedDeath,
	ESpellElement ResolvedCastElement,
	EActionType ActionKind,
	EPhysicalDamageType PhysicalType)
{
	if (Effects.Num() == 0)
	{
		return;
	}

	USkillEffectManager *StatusMgr = GetSkillEffectManager();
	if (!StatusMgr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] ApplySkillEffects - No SkillEffectManager"));
		return;
	}

	// Get user's team for targeting
	UGameInstance *GI = GetGameInstance();
	UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(GI);
	int32 UserTeam = TurnMgr ? TurnMgr->GetActorTeam(User) : 0;

	// Effect magnitude tier-gap (Cluster 4): scale authored effect magnitude/value on the
	// same ladder/direction as damage — reuse the shared damage accessor. Same Action for
	// every payload, so resolve once here. Duration and DrainPercent are NOT scaled.
	// Falls back to matched (x1.0) if no execution context is set (defensive).
	const float EffMagMult = CurrentExecutionContext.IsSet()
								 ? GetTierGapDamageMultiplier(User, CurrentExecutionContext->Action)
								 : TierGapDamage::MATCHED_TIER;

	// Offensive-only event gate, shared by an effect's whole payload bundle. Only
	// action-RESULT triggers gate apply-now here. Defensive (OnParry/OnDodge/OnBlock/
	// OnDefend), threshold (OnHP*/OnEnergy*), and turn (OnTurnStart/End/OnBattleStart)
	// triggers are NOT resolvable against this action's Result — they never hold here
	// and gate via the defense system / per-turn SkillEffectManager, not this site.
	// B-337d: the action's own events through SkillConditions (ESkillCheck::ActionResult).
	TArray<ESkillTrigger> ActionEvents;
	if (Result.TotalDamageDealt > 0)
	{
		ActionEvents.Add(ESkillTrigger::OnHit);
	}
	if (Result.bWasCritical)
	{
		ActionEvents.Add(ESkillTrigger::OnCrit);
	}
	if (bCausedDeath)
	{
		ActionEvents.Add(ESkillTrigger::OnKill);
	}
	FWoRConditionContext ActionContext;
	SkillConditions::PrepareContext(ActionContext, ESkillCheck::ActionResult, ActionEvents);

	for (int32 EffectIndex = 0; EffectIndex < Effects.Num(); ++EffectIndex)
	{
		const FSkillEffect &Effect = Effects[EffectIndex].Effect;
		if (!Effect.IsValid())
		{
			continue;
		}

		// Event gate — once per effect (the condition group gates the whole bundle): the
		// source-side AND/OR group against the action's events. Empty Conditions[] == Always
		// (unconditional). Target-side conditions are skipped — they ride the runtime effect.
		const bool bConditionMet = SkillConditions::IsGroupMet(SkillConditions::GroupOf(Effect), ESkillCheck::ActionResult, ActionContext, // B-337e
																 /*bHasTarget=*/false); // target-side never takes part here

		if (!bConditionMet)
		{
			UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Effect %d condition not met"), EffectIndex);
			continue;
		}

		// Does the effect carry an OnHit source condition? Drain payloads need it.
		// Reads the N-condition group directly (migrated effects carry OnHit in Conditions[]).
		bool bOnHitSource = false;
		for (const FSkillCondition &C : Effect.Conditions)
		{
			if (IsOwnerSide(C.Subject) && C.Trigger == ESkillTrigger::OnHit)
			{
				bOnHitSource = true;
				break;
			}
		}

		// One effect yields N payload applications. Migration guarantees every loaded
		// effect has Payloads[] populated; nothing constructs a runtime FSkillEffect that
		// reaches here, so no synthetic fallback is needed.
		const TArray<FSkillEffectPayload> &Payloads = Effect.Payloads;

		for (int32 PayloadIndex = 0; PayloadIndex < Payloads.Num(); ++PayloadIndex)
		{
			const FSkillEffectPayload &P = Payloads[PayloadIndex];
			if (P.EffectType == ESkillEffectType::None)
			{
				continue;
			}

			// Def-identity cast EffectID: same DEFINITION + effect + payload -> same ID.
			// ApplyEffect adds the source (caster + skill, D-053), so a re-cast by the same
			// caster refreshes its copy, while another caster or skill adds its own.
			// Mirrors the equipment packing (id-overflow note lives on the shared
			// EffectIdentity::PackEffectID helper).
			const int32 PayloadEffectID = EffectIdentity::PackEffectID(
				Effects[EffectIndex].DefID, Effects[EffectIndex].BundleIndex, PayloadIndex);

			// Determine effect targets — per payload (Target/TargetCount live on the payload).
			TArray<AActor *> EffectTargets;
			GetEffectTargets(User, Targets, P.Target, P.TargetCount, UserTeam, EffectTargets);

			if (EffectTargets.Num() == 0)
			{
				UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] No targets found for payload %s"),
					   *UEnum::GetValueAsString(P.EffectType));
				continue;
			}
			UE_LOG(LogWoRCombat, Verbose, TEXT("[ActionExecutor] %s's %s reaches %d target(s): %s"), *SourceName,
				   *UEnum::GetDisplayValueAsText(P.EffectType).ToString(), EffectTargets.Num(),
				   *FString::JoinBy(EffectTargets, TEXT(", "), [](const AActor *Target) { return GetNameSafe(Target); }));

			// [F] drain — restore that scales with damage dealt. Heals the USER; requires a
			// valid target (gate above) and an OnHit source condition. Driven by Result.
			const bool bPayloadRestore = SkillEffectClassification::IsHealthRestore(P.EffectType) ||
										 SkillEffectClassification::IsEnergyRestore(P.EffectType);
			if (bPayloadRestore && P.DrainPercent > 0.0f && bOnHitSource)
			{
				const int32 DrainAmount = FMath::RoundToInt(Result.TotalDamageDealt * P.DrainPercent);
				if (UCharacterDataComponent *CharComp = User->FindComponentByClass<UCharacterDataComponent>())
				{
					if (SkillEffectClassification::IsHealthRestore(P.EffectType))
					{
						// The recipient's HealBlock, its healing-received boost and OnHealingDone (HealActor, B-247).
						// StatusMgr null: no HealBlock or boost can exist, so heal as before.
						const int32 Healed = StatusMgr ? StatusMgr->HealActor(User, DrainAmount, User) : CharComp->ServerHeal(DrainAmount);  // S-135
						if (!StatusMgr && Healed > 0)  // S-137: a drain at full HP gains nothing, as BroadcastHealing skips 0
						{
							OnHealingDone.Broadcast(User, User, Healed);
						}
						UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Drain healed %s for %d HP (%.0f%% of %d damage)"),
							   *User->GetName(), Healed, P.DrainPercent * 100.0f, Result.TotalDamageDealt);
					}
					else // an EP restore
					{
						CharComp->ServerGainEnergy(DrainAmount);
						UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Drain restored %s for %d EP (%.0f%% of %d damage)"),
							   *User->GetName(), DrainAmount, P.DrainPercent * 100.0f, Result.TotalDamageDealt);
					}
				}
				continue;
			}

			// Per-payload element: StatusIncrease/Decrease + spell DOT use the resolved cast
			// element (a Fire spell's authored burn is Fire); every other type stays non-elemental (None).
			// B-042j2: a Negate keeps its authored element (a Ward's); authored Generic or None takes the cast element,
			// so a Fire spell's "Negate Element" wards Fire.
			const bool bNegateUsesCastElement = P.Element == ESpellElement::Generic || P.Element == ESpellElement::None;
			const ESpellElement EffectElement =
				SkillEffectClassification::IsNegate(P.EffectType)
					? (bNegateUsesCastElement ? ResolvedCastElement : P.Element)
				: (P.EffectType == ESkillEffectType::StatusIncrease ||
				   P.EffectType == ESkillEffectType::StatusDecrease ||
				   (ActionKind == EActionType::Spell && P.EffectType == ESkillEffectType::DOT))
					? ResolvedCastElement
					: ESpellElement::None;

			// Per-payload runtime value: gauge manipulators + DOT pass authored Value through;
			// stat-modifier effects keep the Magnitude*100 percentage shape. Cluster 4: both
			// halves scaled by the tier-gap effect-magnitude multiplier (EffMagMult).
			// B-170d: the action effects count whole actions: authored Value, unscaled.
			// S-8: Magnitude 0 reads Value, as the card text and item / reaction paths do (a heal over time of Value 8 heals 8).
			const int32 RuntimeValue =
				SkillEffectClassification::CountsWholeActions(P.EffectType) ? P.Value :
				(P.EffectType == ESkillEffectType::StatusIncrease ||
				 P.EffectType == ESkillEffectType::StatusDecrease ||
				 P.EffectType == ESkillEffectType::DOT ||
				 SkillEffectClassification::IsNegate(P.EffectType) || // B-042j2: Value = the damage negated
				 P.Magnitude <= 0.0f)
					? FMath::RoundToInt(P.Value * EffMagMult)
					: FMath::RoundToInt(P.Magnitude * 100.0f * EffMagMult);

			// [I] ABILITY/ATTACK authored DoT -> physical-type status (Slash->Bleed,
			// Pierce->ArmorBreak, Impact->Stun) via the weapon mapping. Event-gated only —
			// does NOT carry the N-condition group (no per-turn re-gating).
			if (ActionKind != EActionType::Spell &&
				P.EffectType == ESkillEffectType::DOT &&
				PhysicalType != EPhysicalDamageType::None)
			{
				const int32 PhysValue = (P.Value != 0)
											? FMath::RoundToInt(P.Value * EffMagMult)
											: FMath::RoundToInt(P.Magnitude * 100.0f * EffMagMult);
				for (AActor *EffectTarget : EffectTargets)
				{
					// Authored path: ALWAYS pass a >0 override so the factory's canonical
					// per-status defaults can't apply; authored Duration=0 -> 1 turn (a
					// visibly-wrong nub that surfaces the authoring mistake).
					FActiveSkillEffect PhysEffect = FActiveSkillEffect::CreateFromPhysicalDamageType(
						SourceName,
						PayloadEffectID,
						static_cast<uint8>(PhysicalType),
						PhysValue,
						/*InfusionMultiplier*/ 1.0f,
						/*HitCount*/ 1,
						/*DurationOverride*/ FMath::Max(1, P.Duration));

					// Def-identity: use the clean Space-A id, discarding the factory's WeaponID*10+7
						// re-pack (which would put this cast DoT in a *1000 space and risk a
						// Space-B collision). Same def's physical-DoT merges.
						PhysEffect.EffectID = PayloadEffectID;
						PhysEffect.bDoesNotStack = Effect.bDoesNotStack;

						StatusMgr->ApplyCastEffect(EffectTarget, PhysEffect, User, SourceName, UserTeam);
					Result.StatusEffectsApplied++;

					UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Applied %s (physical-type DoT) to %s"),
						   *PhysEffect.EffectName, *EffectTarget->GetName());
				}
				continue;
			}

			// [J] default status effect — carries the shared N-condition group. Built via the
			// shared core (structural fields + Conditions + stacking + OnTrigger promotion;
			// bAutoDetectTimingByType=true preserves the cast path's DOT/restore/drain timing).
			for (AActor *EffectTarget : EffectTargets)
			{
				// S-131: the effect bundle's own name ("Pinned"), else "<skill> Effect"
				const FText &BundleName = Effects[EffectIndex].DisplayName;
				FActiveSkillEffect StatusEffect = FActiveSkillEffect::BuildRuntimeFromPayload(
					BundleName.IsEmpty() ? SourceName + TEXT(" Effect") : BundleName.ToString(),
					PayloadEffectID,
					P,
					Effect.Conditions, // D1: shared condition group (drives OnTrigger promotion in-core)
					Effect.bStackable,
					Effect.MaxStacks,
					Effect.bFiresOncePerMatch,
					EffectElement,     // cast-resolved element
					/*bAutoDetectTimingByType*/ true);

				// EffMagMult (tier-gap effect-magnitude scaling, :6197-6202) is cast context the core
				// can't see — overwrite the core's payload-derived value. Reproduces the deleted
				// CreateFromSpellEffect's EXACT expression ((Value!=0)?Value:Magnitude*100, Value=RuntimeValue)
				// so the zero-RuntimeValue fallback stays byte-identical, not just the common case.
				// B-170d: an action effect never falls back to Magnitude*100 (Value 0 = no actions, as the validator warns).
				StatusEffect.EffectValue = (RuntimeValue != 0 || SkillEffectClassification::CountsWholeActions(P.EffectType))
											   ? static_cast<float>(RuntimeValue)
											   : (P.Magnitude * 100.0f);
				StatusEffect.bDoesNotStack = Effect.bDoesNotStack; // D-053; source = caster + skill (ApplyEffect)

				StatusMgr->ApplyCastEffect(EffectTarget, StatusEffect, User, SourceName, UserTeam);
				Result.StatusEffectsApplied++;

				UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Applied %s to %s"),
					   *Effect.GetDescription(), *EffectTarget->GetName());
			}
		}
	}
}

FActionStatModifiers UActionExecutor::ComputeActionStatModifiers(const FAction &Action, AActor *Actor) const
{
	FActionStatModifiers Result;

	if (!Actor)
		return Result;

	UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (!CharComp || !CharComp->CharacterData)
		return Result;

	// 1. Reality innate — Refractor (Caster + InnateElement = Reality)
	if (CharComp->CharacterData->IsRealityRefractor())
	{
		Result.AddFlatPercent(RealityBoost::INNATE_PERCENT);
	}

	// 2. Evolution crystal slotted as primary
	UEvolutionItemData *PrimaryEvolutionCrystal = nullptr;
	if (ULoadoutComponent *LC = Actor->FindComponentByClass<ULoadoutComponent>())
	{
		PrimaryEvolutionCrystal = LC->GetCharacterSlotEvolution().Item; // B-357e: the one resolve path
	}

	if (PrimaryEvolutionCrystal)
	{
		// TODO: Apply Crystal->StatBonus persistent bonuses via the equipment-bonus
		// channel (ApplyEvolutionPillarModifier for the pillar percent fields;
		// per-action substat flow for primary-slotted crystals is GONE in the
		// StatBonus migration — substat values now apply via infusion only,
		// see GetInfusionStatModifiers below). This block previously called
		// GetActionModifiers(1.0f) which mixed both channels.

		// If the slotted Evolution crystal is Reality-element, add the slotted bonus.
		if (PrimaryEvolutionCrystal->GetAssociatedElement() == ESpellElement::Reality)
		{
			Result.AddFlatPercent(RealityBoost::SLOTTED_PERCENT);
		}
	}

	// 3. Infusion contributions — only when an infusion is active on this action.
	const int32 InfusionLevel = (Action.ActionType == EActionType::Spell)
									? Action.SpellInfusionLevel
									: Action.AbilityInfusionLevel;

	if (InfusionLevel > 0 && Action.SelectedSource != EInfusionSourceOption::None)
	{
		const ESpellElement SourceElement = GetElementForSourceOption(Actor, Action.SelectedSource);

		// Reality crystal infused — flat percent, scaled by infusion level.
		if (SourceElement == ESpellElement::Reality)
		{
			const float Pct = (InfusionLevel == 1)
								  ? RealityBoost::L1_PERCENT
								  : RealityBoost::L2_PERCENT;
			Result.AddFlatPercent(Pct);
		}

		// Evolution-infused authored stats. Source attachment resolves via
		// ResolveInfusionAttachment (WeaponCrystal/ActiveRing/PrimaryRing/Evolution
		// → the appropriate slotted/equipped attachment). InfusionMultiplier
		// follows the locked design: L1 = 0.5, L2 = 1.0. Reality flat-bump
		// above still applies independently for Reality-element infusion.
		const FRuntimeAttachedItem InfusionAttachment = ResolveInfusionAttachment(Actor, Action);
		if (InfusionAttachment.IsEvolution() && InfusionAttachment.Evolution.Item)
		{
			const float InfusionMultiplier = (InfusionLevel == 1) ? 0.5f : 1.0f;
			// Asset Base ints (authored, stays) + the attachment's per-instance
			// GeneratedStatBonus ints — both through the SAME mapping/multiplier,
			// so rolled ints inherit the infusion-conditional split (U3c).
			// All-zero Generated adds nothing (no rolled instance slotted).
			Result.Accumulate(InfusionAttachment.Evolution.Item->GetInfusionStatModifiers(InfusionMultiplier));
			Result.Accumulate(UEvolutionItemData::MapToInfusionModifiers(InfusionAttachment.Evolution.GeneratedStatBonus, InfusionMultiplier));
		}
	}

	// 4. Requirement-gap pillar proficiency (RequirementGapScaling Cluster 2): a skill cast
	// above your world-pillar level lands weaker (under-statted → penalty); below it lands
	// stronger (over-statted → boost). Per-pillar percents stack additively alongside the
	// Reality/evolution adds above. This is the only requirement scaling: the old √deficit
	// penalty is no longer applied to damage or cost (B-117).
	const USkillDataBase *ReqSkill = (Action.ActionType == EActionType::Spell)
										 ? Action.SpellData
										 : ResolveActionSkill(Action);
	// B-326 (D-119): an unmet requirement gives no pillar scaling (the flat factor cuts the skill part instead);
	// a met one keeps today's over-requirement boost.
	if (ReqSkill && CharComp->CharacterData && ReqSkill->Requirements.IsMetBy(FWorldPillarLevels::FromComponent(*CharComp)))
	{
		float MindPct = 0.0f, BodyPct = 0.0f, SpiritPct = 0.0f;
		ReqSkill->Requirements.GetRequirementGapPillarPercents(FWorldPillarLevels::FromComponent(*CharComp), MindPct, BodyPct,
															   SpiritPct);
		Result.AddPillarPercent(MindPct, BodyPct, SpiritPct);
	}

	return Result;
}

void UActionExecutor::DebugAsyncState()
{
	if (CurrentExecutionContext.IsSet())
	{
		const FActionExecutionContext &Ctx = CurrentExecutionContext.GetValue();
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] ASYNC STATE:"));
		UE_LOG(LogTemp, Warning, TEXT("  InProgress: %s"), Ctx.bInProgress ? TEXT("YES") : TEXT("NO"));
		UE_LOG(LogTemp, Warning, TEXT("  Executor: %s"), Ctx.Executor.IsValid() ? *Ctx.Executor->GetName() : TEXT("NULL"));
		UE_LOG(LogTemp, Warning, TEXT("  Action: %s"), *Ctx.Action.GetActionName());
		UE_LOG(LogTemp, Warning, TEXT("  Duration: %.2fs"), FPlatformTime::Seconds() - Ctx.StartTime);
	}
	else
	{
		UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] No async action in progress"));
	}
}

void UActionExecutor::DebugForceResetAsync()
{
	if (CurrentExecutionContext.IsSet())
	{
		UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] FORCE RESETTING stuck async action"));
		TakeOffGearEvolutionPassives(CurrentExecutionContext->Executor.Get(), CurrentExecutionContext->GearEvolutionPassives); // B-357d review
		CurrentExecutionContext.Reset();
		PendingExecutionActor = nullptr;
		PendingExecutionCharData = nullptr;
		bWaitingForAnimationEnd = false;
	}
}

// FAutoConsoleCommandWithWorld — NOT UFUNCTION(Exec). A UGameInstanceSubsystem is not on the
// engine's FExec dispatch chain, so an Exec here silently no-ops. Console commands resolve from
// any class. "wor." prefix groups them. State is PIE-only, so the chain is null-checked.
#if !UE_BUILD_SHIPPING
namespace
{
	static FAutoConsoleCommandWithWorld GForceResetCmd(
		TEXT("wor.Combat.ForceReset"),
		TEXT("Force-reset a stuck async action execution context on the ActionExecutor (PIE debug)."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
				UActionExecutor *Mgr = WoRFight::Get<UActionExecutor>(GI);
				if (Mgr)
				{
					Mgr->DebugForceResetAsync();
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] wor.Combat.ForceReset: no subsystem (no PIE world?)."));
				}
			}));
}
#endif // !UE_BUILD_SHIPPING
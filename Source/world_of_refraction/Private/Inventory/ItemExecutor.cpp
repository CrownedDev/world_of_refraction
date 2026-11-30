// Copyright Epic Games, Inc. All Rights Reserved.

#include "Inventory/ItemExecutor.h"
#include "Equipment/Crystals/StatStone.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Character/CharacterData.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "Combat/TurnManager.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/SkillEffectDisplayNames.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Crystals/StoneRowTable.h"
#include "Combat/CombatConstants.h"
#include "Inventory/ItemConstants.h"
#include "WoRLog.h"

void UItemExecutor::Initialize(FSubsystemCollectionBase &Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogWoRLoadout, Log, TEXT("[ItemExecutor] Initialized"));
}

void UItemExecutor::Deinitialize()
{
	Super::Deinitialize();
}

FItemUseResult UItemExecutor::UseItem(AActor *User, FCrystalId Id, AActor *Target)
{
	FItemUseResult Result;

	if (!User)
	{
		Result.bSuccess = false;
		Result.ErrorMessage = TEXT("Invalid user");
		return Result;
	}

	if (!Target)
	{
		Target = User;
	}

	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] %s using %s on %s"),
		   *User->GetName(), *ItemIdentity::GetDisplayName(Id), *Target->GetName());

	EItemEffectType EffectType = ItemIdentity::GetItemEffectType(Id);

	const FStoneRow *StoneRow = StoneRowTable::Find(StatStone::RowType(Id)) /* B-353 */;
	if (StoneRow && StoneRow->bStandardConsumable)
	{
		ApplyStoneBuffEffect(User, Target, Id, StoneRow->Buff, StoneRow->Debuff, StoneRow->Label, Result);
	}
	else switch (EffectType)
	{
	case EItemEffectType::Damage:
		ExecuteDamageEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::DefyDeath:
		ExecuteDefyDeathEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::HealingBoost:
		ExecuteHealingStoneEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::RestoreHealth:
		ExecuteHealthPotionEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::SecondWind:
		ExecuteSecondWindEffect(User, Id, Result);
		break;

	case EItemEffectType::EnergyRestore:
		ExecuteEnergyRestoreEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::GrantBonusTurn:
		ExecuteBonusTurnEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::BuffDefense:
		ExecuteDefenseBuffEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::BuffCrit:
		ExecuteCritBuffEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::BuffResistance:
		ExecuteResistanceBuffEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::Silence:
		ExecuteSilenceEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::Gamble:
		ExecuteGambleEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::Cleanse:
		ExecuteCleanseEffect(User, Target, Id, Result);
		break;

	case EItemEffectType::StatusClear:
		ExecuteStatusClearEffect(User, Target, Id, Result);
		break;

	default:
		Result.bSuccess = false;
		Result.ErrorMessage = TEXT("Unknown item effect type");
		return Result;
	}

	// Q-060
	if (!Result.bSuccess)
	{
		UE_LOG(LogWoRLoadout, Warning, TEXT("[ItemExecutor] %s on %s failed: %s"),
			   *ItemIdentity::GetDisplayName(Id), *Target->GetName(), *Result.ErrorMessage);
		return Result;
	}

	if (IsBrokenDarknessCharacter(Target))
	{
		ApplyBrokenDarknessBonus(Target, Id, Result);
	}

	OnItemUsed.Broadcast(User, Id, Result);

	return Result;
}

FItemUseResult UItemExecutor::UseItemMultiTarget(AActor *User, FCrystalId Id, const TArray<AActor *> &Targets)
{
	FItemUseResult CombinedResult;
	CombinedResult.bSuccess = false;

	for (AActor *Target : Targets)
	{
		if (!Target)
			continue;

		FItemUseResult SingleResult = UseItem(User, Id, Target);

		CombinedResult.DamageDealt += SingleResult.DamageDealt;
		CombinedResult.HealingDone += SingleResult.HealingDone;
		CombinedResult.BuffsApplied += SingleResult.BuffsApplied;
		CombinedResult.DebuffsRemoved += SingleResult.DebuffsRemoved;

		if (SingleResult.bSuccess)
		{
			CombinedResult.bSuccess = true;
		}
		else
		{
			CombinedResult.ErrorMessage = SingleResult.ErrorMessage;
		}
	}

	if (CombinedResult.bSuccess)
	{
		CombinedResult.ErrorMessage.Empty();
	}
	return CombinedResult;
}

void UItemExecutor::ExecuteDamageEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	UCharacterDataComponent *TargetComp = GetCharacterDataComponent(Target);
	if (!TargetComp)
	{
		OutResult.ErrorMessage = TEXT("Target has no character data");
		return;
	}

	const float DamagePercent = CrystalEffectTable::GetDOTDamagePercent(Id);
	const int32 Duration = CrystalEffectTable::GetDOTDuration(Id);

	if (DamagePercent <= 0.0f || Duration <= 0)
	{
		OutResult.ErrorMessage = TEXT("Invalid Garnet DOT values");
		return;
	}

	const float DamagePerTurn = TargetComp->MaxHP * DamagePercent / CombatConstants::STAT_PERCENT_DIVISOR;
	const int32 DamagePerTurnInt = FMath::Max(1, FMath::RoundToInt(DamagePerTurn));

	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager unavailable");
		return;
	}

	float BuildupPerEvent = 0.0f;
	UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(this);
	if (SBM)
	{
		const float BarMax = SBM->GetStatusBarBuildup(Target) + SBM->GetBuildupToTrigger(Target);
		BuildupPerEvent = BarMax * CrystalEffectTable::GetElementalBuildupPercent(Id) / CombatConstants::STAT_PERCENT_DIVISOR;
	}

	const int32 HPBefore = TargetComp->CurrentHP;
	TargetComp->ServerTakeDamage(DamagePerTurnInt);
	OutResult.DamageDealt = HPBefore - TargetComp->CurrentHP;

	if (SBM && BuildupPerEvent > 0.0f)
	{
		SBM->AddStatusBuildup(User, Target, FMath::RoundToInt(BuildupPerEvent),
							   ESpellElement::Fire, EPhysicalDamageType::None);
	}

	const ESpellElement DOTElement = ItemIdentity::GetElement(Id);
	const int32 EffectID = static_cast<int32>(GetTypeHash(DOTElement)) ^ static_cast<int32>(ESkillEffectType::DOT);
	FActiveSkillEffect DOT = FActiveSkillEffect::CreateDOT(
		SkillEffectDisplayNames::GetDisplayName(ESkillEffectType::DOT, DOTElement), EffectID, DamagePerTurnInt, Duration, DOTElement);
	DOT.BuildupPerTick = BuildupPerEvent;

	SEM->ApplyEffect(Target, DOT, User, TEXT("Garnet"), -1);
	OutResult.bSuccess = true;

	UE_LOG(LogWoRLoadout, Verbose,
		   TEXT("[ItemExecutor] Garnet: %s took %d immediate Fire damage + %.1f buildup"),
		   *Target->GetName(), OutResult.DamageDealt, BuildupPerEvent);
	UE_LOG(LogWoRLoadout, Verbose,
		   TEXT("[ItemExecutor] Garnet: Applied Burn DOT tail to %s (%d dmg/turn x %d turns)"),
		   *Target->GetName(), DamagePerTurnInt, Duration);
}

void UItemExecutor::ExecuteDefyDeathEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	UCharacterDataComponent *TargetComp = GetCharacterDataComponent(Target);
	if (!TargetComp)
	{
		OutResult.ErrorMessage = TEXT("Target has no character data");
		return;
	}

	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}

	const FString DisplayName = ItemIdentity::GetDisplayName(Id);

	if (!TargetComp->bIsAlive)
	{
		// D-253
		const int32 ReviveHP = TargetComp->GetBoostedRevivalHP(ItemConstants::REVIVE_HP_PERCENT, TargetComp->GetHealingBoostAtDeath());
		TargetComp->ServerResurrect(ReviveHP);
		OutResult.HealingDone = ReviveHP;
		OutResult.bSuccess = true;
		UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Sapphire: Revived dead %s at %d HP"),
			   *Target->GetName(), ReviveHP);
		return;
	}

	const int32 WindowTurns = CrystalEffectTable::GetLastStandWindow(Id);
	FActiveSkillEffect LastStand = FActiveSkillEffect::CreateBuff(
		FString::Printf(TEXT("%s Last Stand"), *DisplayName),
		ItemIdentity::GetEffectSourceID(Id), ESkillEffectType::LastStand,
		/*EffectValue = revive HP%*/ ItemConstants::LAST_STAND_HP_PERCENT,
		/*Duration = protection window*/ WindowTurns);
	LastStand.Charges = 1;
	LastStand.bDeathSaveTakesEffects = true;  // D-253
	SEM->ApplyEffect(Target, LastStand, User, DisplayName, -1);

	OutResult.bSuccess = true;
	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Sapphire: Last Stand on %s (%.0f%% revive, %d-turn window)"),
		   *Target->GetName(), ItemConstants::LAST_STAND_HP_PERCENT, WindowTurns);
}

void UItemExecutor::ExecuteHealingStoneEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	// D-252, D-253
	const UCharacterDataComponent *TargetComp = GetCharacterDataComponent(Target);
	if (!TargetComp)
	{
		OutResult.ErrorMessage = TEXT("Target has no character data");
		return;
	}
	if (!TargetComp->bIsAlive)
	{
		OutResult.ErrorMessage = TEXT("Target is dead");
		return;
	}

	const float BoostPercent = CrystalEffectTable::GetHealingBoostPercent(Id);
	const int32 Duration = CrystalEffectTable::GetHealingBoostDuration(Id);
	if (BoostPercent <= 0.0f || Duration <= 0)
	{
		OutResult.ErrorMessage = TEXT("Invalid Healing Stone boost value");
		return;
	}

	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}

	const FString DisplayName = ItemIdentity::GetDisplayName(Id);
	const FActiveSkillEffect Boost = FActiveSkillEffect::CreateBuff(
		FString::Printf(TEXT("%s Boost"), *DisplayName),
		ItemIdentity::GetEffectSourceID(Id), ESkillEffectType::HealingReceivedBuff, BoostPercent, Duration);
	SEM->ApplyEffect(Target, Boost, User, DisplayName, -1);
	OutResult.BuffsApplied++;
	OutResult.bSuccess = true;

	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Healing Stone: %s receives %.0f%% more healing for %d turns"),
		   *Target->GetName(), BoostPercent, Duration);
}

void UItemExecutor::ExecuteSecondWindEffect(AActor *User, FCrystalId Id, FItemUseResult &OutResult)
{
	UCharacterDataComponent *UserComp = User ? User->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!UserComp)
	{
		OutResult.ErrorMessage = TEXT("User has no character data");
		return;
	}
	UserComp->StartSecondWind(CrystalEffectTable::GetSecondWindTurns(Id.Tier));
	OutResult.BuffsApplied++;
	OutResult.bSuccess = true;
	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Second Wind: %s gains %d action(s) at each of the next %d turn starts"),
		   *User->GetName(), CrystalEffectTable::SECOND_WIND_ACTIONS, CrystalEffectTable::GetSecondWindTurns(Id.Tier));
}

void UItemExecutor::ExecuteHealthPotionEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	// D-253, D-252
	const UCharacterDataComponent *TargetComp = GetCharacterDataComponent(Target);
	if (!TargetComp)
	{
		OutResult.ErrorMessage = TEXT("Target has no character data");
		return;
	}
	if (!TargetComp->bIsAlive)
	{
		OutResult.ErrorMessage = TEXT("Target is dead");
		return;
	}
	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}

	const int32 HealAmount = FMath::Max(1, FMath::RoundToInt(TargetComp->MaxHP * ItemConstants::HEALTH_POTION_HP_PERCENT / CombatConstants::STAT_PERCENT_DIVISOR));
	OutResult.HealingDone = SEM->HealActor(Target, HealAmount, User);
	OutResult.bSuccess = true;

	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] %s: healed %s for %d HP (%.0f%% of max HP before any Healing Boost)"),
		   *ItemIdentity::GetDisplayName(Id), *Target->GetName(), OutResult.HealingDone, ItemConstants::HEALTH_POTION_HP_PERCENT);
}

void UItemExecutor::ExecuteEnergyRestoreEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	// D-253
	UCharacterDataComponent *TargetComp = GetCharacterDataComponent(Target);
	if (!TargetComp)
	{
		OutResult.ErrorMessage = TEXT("Target has no character data");
		return;
	}

	const float EPPercent = CrystalEffectTable::GetEPRestorePercent(Id);
	if (EPPercent <= 0.0f)
	{
		OutResult.ErrorMessage = TEXT("Invalid energy restore value");
		return;
	}

	const int32 EnergyAmount = FMath::Max(1, FMath::RoundToInt(TargetComp->MaxEP * EPPercent / CombatConstants::STAT_PERCENT_DIVISOR));
	const int32 EPBefore = TargetComp->CurrentEP;

	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}
	const FString DisplayName = ItemIdentity::GetDisplayName(Id);
	FActiveSkillEffect Restore = FActiveSkillEffect::CreateBuff(
		FString::Printf(TEXT("%s Energy"), *DisplayName),
		ItemIdentity::GetEffectSourceID(Id), ESkillEffectType::EnergyRestore,
		static_cast<float>(EnergyAmount), /*Duration*/ 0);
	SEM->ApplyEffect(Target, Restore, User, DisplayName, -1);
	OutResult.EnergyRestored = TargetComp->CurrentEP - EPBefore;

	UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(this);
	if (SBM)
	{
		const float BuildupPercent = CrystalEffectTable::GetElementalBuildupPercent(Id);
		const float BarMax = SBM->GetStatusBarBuildup(Target) + SBM->GetBuildupToTrigger(Target);
		const float BuildupAmount = BarMax * BuildupPercent / CombatConstants::STAT_PERCENT_DIVISOR;
		if (BuildupAmount > 0.0f)
		{
			SBM->AddStatusBuildup(User, Target, FMath::RoundToInt(BuildupAmount),
								   ESpellElement::Lightning, EPhysicalDamageType::None);
		}
	}

	OutResult.bSuccess = true;
	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] %s: Restored %d EP to %s (%.0f%% Lightning buildup)"), *DisplayName,
		   OutResult.EnergyRestored, *Target->GetName(), CrystalEffectTable::GetElementalBuildupPercent(Id));
}

void UItemExecutor::ApplyStoneBuffEffect(AActor *User, AActor *Target, FCrystalId Id,
										 ESkillEffectType BuffType, ESkillEffectType DebuffType,
										 const FString &DisplaySuffix, FItemUseResult &OutResult)
{
	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}

	const bool bAlly = IsAlly(User, Target);
	const ESkillEffectType EffectType = bAlly ? BuffType : DebuffType;
	const float Magnitude = CrystalEffectTable::GetStoneBasePercent(StatStone::RowType(Id), Id.Tier);
	const int32 Duration = CombatConstants::AUGMENT_STONE_CONSUMABLE_DURATION;

	const FString DisplayName = ItemIdentity::GetDisplayName(Id);
	FActiveSkillEffect Effect = FActiveSkillEffect::CreateBuff(
		FString::Printf(TEXT("%s %s"), *DisplayName, *DisplaySuffix),
		ItemIdentity::GetEffectSourceID(Id), EffectType, Magnitude, Duration);
	Effect.Element = ItemIdentity::GetElement(Id);

	SEM->ApplyEffect(Target, Effect, User, DisplayName, -1);
	OutResult.BuffsApplied++;
	OutResult.bSuccess = true;

	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] %s stone: Applied %s %.0f%% for %d turns to %s"),
		   *DisplaySuffix, bAlly ? TEXT("buff") : TEXT("debuff"), Magnitude, Duration, *Target->GetName());
}

void UItemExecutor::ExecuteBonusTurnEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	// D-133, Q-341b
	if (!Target)
	{
		OutResult.ErrorMessage = TEXT("Emerald: no target");
		return;
	}

	UTurnManager *TurnMgr = nullptr;
	if (UGameInstance *GI = GetGameInstance())
	{
		TurnMgr = WoRFight::Get<UTurnManager>(GI);
	}
	if (!TurnMgr)
	{
		OutResult.ErrorMessage = TEXT("TurnManager not available");
		return;
	}

	// OBSOLETE (B-341): the delayed path (ScheduleBonusTurn after EMERALD_BONUS_TURN_DELAY turns) retired.
	const int32 Count = CrystalEffectTable::GetEmeraldBonusTurnCount(Id);

	// Q-170f, Q-341b
	if (TurnMgr->IsCombatActive())
	{
		const int32 UserTeam = TurnMgr->GetActorTeam(User);
		const bool bOnEnemy = UserTeam != INDEX_NONE && TurnMgr->GetActorTeam(Target) != INDEX_NONE && TurnMgr->GetActorTeam(Target) != UserTeam;
		if (bOnEnemy)
		{
			TurnMgr->SkipNextTurn(Target, Count);
			UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Emerald: %s loses its next %d turn(s)"), *Target->GetName(), Count);
			OutResult.bSuccess = true;
			return;
		}
		UCharacterDataComponent *TargetData = Target->FindComponentByClass<UCharacterDataComponent>();
		const int32 TierIndex = TierHelpers::GetTierValue(Id.Tier);
		if (!TargetData || TierIndex < 0 || TierIndex >= static_cast<int32>(UE_ARRAY_COUNT(AugmentStoneConstants::EMERALD_ALLY_ACTIONS_GAINED)))
		{
			OutResult.ErrorMessage = TEXT("Emerald: no actions to give");
			return;
		}
		const int32 Gained = AugmentStoneConstants::EMERALD_ALLY_ACTIONS_GAINED[TierIndex];
		const int32 Delay = AugmentStoneConstants::EMERALD_ALLY_GAIN_DELAY_TURNS[TierIndex];
		if (Delay <= 0)
		{
			TargetData->GainActions(Gained, /*bMayPassMax=*/true);
		}
		else
		{
			TargetData->AddWaitingActionChange(Gained, Delay, /*bMayPassMax=*/true);
		}
		UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Emerald: +%d action(s) for %s in %d turn(s)"), Gained, *Target->GetName(), Delay);
		OutResult.bSuccess = true;
		return;
	}

	// OBSOLETE (B-170h2): outside a fight the old bonus turn is asked for (GrantBonusTurn refuses it with a warning); this path goes with B-170h3.
	TurnMgr->GrantBonusTurn(Target, Count);
	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Emerald: %d bonus turn(s) for %s, landing next"), Count, *Target->GetName());

	OutResult.bSuccess = true;
}

void UItemExecutor::ExecuteResistanceBuffEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}

	const bool bAlly = IsAlly(User, Target);
	const float StonePct = CrystalEffectTable::GetStoneBasePercent(StatStone::RowType(Id), Id.Tier);
	const float Magnitude = bAlly ? StonePct : -StonePct;
	const int32 Duration = CombatConstants::AUGMENT_STONE_CONSUMABLE_DURATION;

	const FString DisplayName = ItemIdentity::GetDisplayName(Id);
	FActiveSkillEffect Effect = FActiveSkillEffect::CreateBuff(
		FString::Printf(TEXT("%s Status Resistance"), *DisplayName),
		ItemIdentity::GetEffectSourceID(Id), ESkillEffectType::ModifyStatusResist, Magnitude, Duration);
	Effect.Element = ItemIdentity::GetElement(Id);

	SEM->ApplyEffect(Target, Effect, User, DisplayName, -1);
	OutResult.BuffsApplied++;
	OutResult.bSuccess = true;

	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Resistance stone: Applied ModifyStatusResist %+.0f%% for %d turns to %s (%s)"),
		   Magnitude, Duration, *Target->GetName(), bAlly ? TEXT("ally buff") : TEXT("enemy vulnerability"));
}

void UItemExecutor::ExecuteDefenseBuffEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}

	const bool bAlly = IsAlly(User, Target);
	const ESkillEffectType EffectType = bAlly ? ESkillEffectType::DefenseBuff : ESkillEffectType::DefenseDebuff;

	const float Magnitude = CrystalEffectTable::GetAmberDefensePercent(Id);
	const int32 Duration = CrystalEffectTable::GetCrystalDuration(Id);

	const FString DisplayName = ItemIdentity::GetDisplayName(Id);
	FActiveSkillEffect Effect = FActiveSkillEffect::CreateBuff(
		FString::Printf(TEXT("%s Defense"), *DisplayName),
		ItemIdentity::GetEffectSourceID(Id), EffectType, Magnitude, Duration);
	Effect.Element = ItemIdentity::GetElement(Id);

	SEM->ApplyEffect(Target, Effect, User, DisplayName, -1);
	OutResult.BuffsApplied++;
	OutResult.bSuccess = true;

	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Amber: Applied %s %.0f%% for %d turns to %s"),
		   bAlly ? TEXT("DefenseBuff") : TEXT("DefenseDebuff"), Magnitude, Duration, *Target->GetName());
}

void UItemExecutor::ExecuteCritBuffEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}

	const bool bAlly = IsAlly(User, Target);
	const FString DisplayName = ItemIdentity::GetDisplayName(Id);
	// TODO: S-rank stat reveal — implement in UI pass
	const int32 Duration = CrystalEffectTable::GetOpalCritWindowDuration(Id);

	if (bAlly)
	{
		FActiveSkillEffect CritWindow = FActiveSkillEffect::CreateBuff(
			FString::Printf(TEXT("%s Guaranteed Crit"), *DisplayName),
			ItemIdentity::GetEffectSourceID(Id), ESkillEffectType::GuaranteedCrit, 1.0f, Duration);
		CritWindow.Element = ItemIdentity::GetElement(Id);
		SEM->ApplyEffect(Target, CritWindow, User, DisplayName, -1);
		OutResult.BuffsApplied++;

		const float RiderPct = CrystalEffectTable::GetOpalCritDamageRider(Id);
		FActiveSkillEffect Rider = FActiveSkillEffect::CreateBuff(
			FString::Printf(TEXT("%s Crit Damage"), *DisplayName),
			ItemIdentity::GetEffectSourceID(Id), ESkillEffectType::ModifyCritDamage, RiderPct, Duration);
		Rider.Element = ItemIdentity::GetElement(Id);
		SEM->ApplyEffect(Target, Rider, User, DisplayName, -1);
		OutResult.BuffsApplied++;

		OutResult.bSuccess = true;
		UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Opal: Guaranteed-crit window on %s for %d turns (+%.0f%% crit-dmg rider)"),
			   *Target->GetName(), Duration, RiderPct);
	}
	else
	{
		const int32 Removed = SEM->RemoveEffectsByType(Target, ESkillEffectType::GuaranteedCrit);
		OutResult.bSuccess = true;
		UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Opal: Stripped %d guaranteed-crit window(s) from %s"),
			   Removed, *Target->GetName());
	}
}

void UItemExecutor::ExecuteSilenceEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	// D-038
	const bool bSRank = (Id.Tier == EItemTier::S_Tier);

	if (bSRank)
	{
		USkillEffectManager *SEM = GetSkillEffectManager();
		if (!SEM)
		{
			OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
			return;
		}

		const FString DisplayName = ItemIdentity::GetDisplayName(Id);
		FActiveSkillEffect Silence = FActiveSkillEffect::CreateBuff(
			FString::Printf(TEXT("%s Silence"), *DisplayName),
			ItemIdentity::GetEffectSourceID(Id), ESkillEffectType::Silenced, 1.0f, 1);
		Silence.Element = ItemIdentity::GetElement(Id);
		SEM->ApplyEffect(Target, Silence, User, DisplayName, -1);
		OutResult.BuffsApplied++;

		UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Onyx S: Silenced %s (binary gate, 1 turn)"),
			   *Target->GetName());
	}
	else
	{
		UCharacterDataComponent *TargetComp = GetCharacterDataComponent(Target);
		if (!TargetComp)
		{
			OutResult.ErrorMessage = TEXT("Target has no character data");
			return;
		}

		const float SilencePercent = CrystalEffectTable::GetSilencePercentage(Id);
		const int32 DrainAmount = FMath::RoundToInt(TargetComp->MaxEP * SilencePercent / CombatConstants::STAT_PERCENT_DIVISOR);
		const int32 EPBefore = TargetComp->CurrentEP;

		USkillEffectManager *SEM = GetSkillEffectManager();
		if (!SEM)
		{
			OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
			return;
		}
		const FString DisplayName = ItemIdentity::GetDisplayName(Id);
		FActiveSkillEffect Drain = FActiveSkillEffect::CreateBuff(
			FString::Printf(TEXT("%s Energy Lock"), *DisplayName),
			ItemIdentity::GetEffectSourceID(Id), ESkillEffectType::EnergyDrain,
			static_cast<float>(DrainAmount), /*Duration*/ 0);
		SEM->ApplyEffect(Target, Drain, User, DisplayName, -1);

		UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Onyx: %s took %d EP drain (%.0f%% of MaxEP)"),
			   *Target->GetName(), EPBefore - TargetComp->CurrentEP, SilencePercent);
	}

	OutResult.bSuccess = true;

	UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(this);
	if (SBM)
	{
		const float BarMax = SBM->GetStatusBarBuildup(Target) + SBM->GetBuildupToTrigger(Target);
		const float BuildupAmount = BarMax * CrystalEffectTable::GetElementalBuildupPercent(Id) / CombatConstants::STAT_PERCENT_DIVISOR;
		if (BuildupAmount > 0.0f)
		{
			SBM->AddStatusBuildup(User, Target, FMath::RoundToInt(BuildupAmount),
								   ESpellElement::Darkness, EPhysicalDamageType::None);
		}
	}
}

void UItemExecutor::ExecuteGambleEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}

	OutResult.bWasGamble = true;

	const TArray<ESkillEffectType> BuffPool = {
		ESkillEffectType::SpellDamageBuff,
		ESkillEffectType::RawDamageBuff,
		ESkillEffectType::DefenseBuff,
		ESkillEffectType::CritChanceBuff,
		ESkillEffectType::TurnSpeedBuff,
		ESkillEffectType::ResistanceBuff,
		ESkillEffectType::LuckBuff};
	const TArray<ESkillEffectType> DebuffPool = {
		ESkillEffectType::SpellDamageDebuff,
		ESkillEffectType::RawDamageDebuff,
		ESkillEffectType::DefenseDebuff,
		ESkillEffectType::CritChanceDebuff,
		ESkillEffectType::TurnSpeedDebuff,
		ESkillEffectType::ResistanceDebuff,
		ESkillEffectType::LuckDebuff};

	const float TierBuffChance = CrystalEffectTable::GetBuffChancePercent(Id) / CombatConstants::STAT_PERCENT_DIVISOR;
	UCharacterDataComponent *UserComp = GetCharacterDataComponent(User);
	const bool bIsBuff = UserComp
		? UserComp->RollLuckChance(TierBuffChance, CombatConstants::GAMBLE_BUFF_LUCK_BONUS)
		: (UBattleRandomSubsystem::FRand(this) < TierBuffChance);

	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Amethyst gamble: tier base %.0f%%, luck-modified roll -> %s"),
		   TierBuffChance * 100.f, bIsBuff ? TEXT("BUFF") : TEXT("DEBUFF"));

	OutResult.bGambleWon = bIsBuff;

	const TArray<ESkillEffectType> &Pool = bIsBuff ? BuffPool : DebuffPool;
	const ESkillEffectType ChosenType = Pool[UBattleRandomSubsystem::RandRange(this, 0, Pool.Num() - 1)];

	const float Magnitude = CrystalEffectTable::GetGambleMagnitudePercent(Id);
	const int32 Duration = CrystalEffectTable::GetGambleDuration(Id);

	FActiveSkillEffect GambleEffect = FActiveSkillEffect::CreateBuff(
		TEXT("Gamble Result"), ItemIdentity::GetEffectSourceID(Id), ChosenType, Magnitude, Duration);

	if (ChosenType == ESkillEffectType::ResistanceBuff || ChosenType == ESkillEffectType::ResistanceDebuff)
	{
		static const ESpellElement kGambleElements[9] = {
			ESpellElement::Fire, ESpellElement::Water, ESpellElement::Earth,
			ESpellElement::Wind, ESpellElement::Light, ESpellElement::Darkness,
			ESpellElement::Lightning, ESpellElement::Void, ESpellElement::Reality};
		static const EPhysicalDamageType kGamblePhysicals[3] = {
			EPhysicalDamageType::Slash, EPhysicalDamageType::Pierce, EPhysicalDamageType::Impact};

		const int32 cat = UBattleRandomSubsystem::RandRange(this, 0, 11);
		if (cat < 9)
		{
			GambleEffect.Element = kGambleElements[cat];
		}
		else
		{
			GambleEffect.PhysicalType = kGamblePhysicals[cat - 9];
			GambleEffect.Element = ESpellElement::None;
		}
	}

	SEM->ApplyEffect(Target, GambleEffect, User, ItemIdentity::GetDisplayName(Id), -1);
	OutResult.BuffsApplied++;
	OutResult.bSuccess = true;

	UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(this);
	if (SBM)
	{
		const float BarMax = SBM->GetStatusBarBuildup(Target) + SBM->GetBuildupToTrigger(Target);
		const float BuildupAmount = BarMax * CrystalEffectTable::GetElementalBuildupPercent(Id) / CombatConstants::STAT_PERCENT_DIVISOR;
		if (BuildupAmount > 0.0f)
		{
			SBM->AddStatusBuildup(User, Target, FMath::RoundToInt(BuildupAmount),
								   ESpellElement::Void, EPhysicalDamageType::None);
		}
	}

	OutResult.GambleOutcome = FString::Printf(TEXT("%s %.0f%% for %d turns"),
											  bIsBuff ? TEXT("Buff") : TEXT("Debuff"), Magnitude, Duration);
	OnGambleResult.Broadcast(User, bIsBuff, OutResult.GambleOutcome);

	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Amethyst gamble on %s: %s"),
		   *Target->GetName(), *OutResult.GambleOutcome);
}

void UItemExecutor::ExecuteCleanseEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!SEM)
	{
		OutResult.ErrorMessage = TEXT("SkillEffectManager not available");
		return;
	}

	const bool bRemoveDebuffs = IsAlly(User, Target);
	const int32 Count = CrystalEffectTable::GetEffectsToRemoveCount(Id);

	const TArray<FActiveSkillEffect> Effects = SEM->GetActiveEffects(Target);
	int32 Removed = 0;
	for (const FActiveSkillEffect &Effect : Effects)
	{
		if (Count < ItemConstants::IOLITE_REMOVE_ALL && Removed >= Count)
		{
			break;
		}
		// D-015
		const bool bMatch = (bRemoveDebuffs ? Effect.IsDebuff() : Effect.IsBuff()) && Effect.IsCleansable();
		if (bMatch)
		{
			SEM->RemoveEffectByIdentity(Target, Effect.EffectID, Effect.SourceKey);
			Removed++;
		}
	}

	OutResult.DebuffsRemoved = Removed;
	OutResult.bSuccess = true;

	UE_LOG(LogWoRLoadout, Verbose, TEXT("[ItemExecutor] Iolite: Removed %d %s from %s"),
		   Removed, bRemoveDebuffs ? TEXT("debuff(s)") : TEXT("buff(s)"), *Target->GetName());
}

void UItemExecutor::ExecuteStatusClearEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(this);
	UCharacterDataComponent *TargetComp = GetCharacterDataComponent(Target);
	if (!SBM || !TargetComp)
	{
		OutResult.ErrorMessage = TEXT("StatusBuildupManager or target unavailable");
		return;
	}

	const float StatusClearPercent = CrystalEffectTable::GetStatusClearPercent(Id);
	const int32 ResistanceDurationTurns = CrystalEffectTable::GetResistanceDuration(Id);
	const float ClearFraction = StatusClearPercent / CombatConstants::STAT_PERCENT_DIVISOR;
	const ESpellElement ResistElement = SBM->GetPendingElement(Target);
	SBM->ReduceStatusBuildup(Target, ClearFraction);

	bool bAppliedImmunity = false;
	if (ResistElement != ESpellElement::None)
	{
		if (USkillEffectManager *SEM = GetSkillEffectManager())
		{
			const ESkillEffectType ImmunityType = SkillEffectClassification::GetElementImmunityType(ResistElement);
			const bool bUseImmunity = (Id.Tier == EItemTier::S_Tier) && (ImmunityType != ESkillEffectType::None);

			const ESkillEffectType EffectType = bUseImmunity ? ImmunityType : ESkillEffectType::ResistanceBuff;
			const float Magnitude = bUseImmunity ? 1.0f : ItemConstants::QUARTZ_RESIST_PERCENT;
			const int32 EffectID = static_cast<int32>(GetTypeHash(Target))
								 ^ static_cast<int32>(GetTypeHash(ResistElement))
								 ^ static_cast<int32>(EffectType);

			FActiveSkillEffect Effect = FActiveSkillEffect::CreateBuff(
				bUseImmunity ? TEXT("Elemental Immunity") : TEXT("Elemental Resistance"),
				EffectID, EffectType, Magnitude, ResistanceDurationTurns);
			Effect.Element = ResistElement;
			SEM->ApplyEffect(Target, Effect, User, TEXT("Quartz"), -1);
			OutResult.BuffsApplied++;
			bAppliedImmunity = bUseImmunity;
		}
	}

	OutResult.bSuccess = true;
	UE_LOG(LogWoRLoadout, Verbose,
		   TEXT("[ItemExecutor] Quartz: Cleared %.0f%% status bar on %s, applied %s %s for %d turns"),
		   StatusClearPercent, *Target->GetName(),
		   *UEnum::GetValueAsString(ResistElement),
		   bAppliedImmunity ? TEXT("immunity") : TEXT("resistance"),
		   ResistanceDurationTurns);
}

void UItemExecutor::ApplyBrokenDarknessBonus(AActor *Target, FCrystalId Id, FItemUseResult &OutResult)
{
	UCharacterDataComponent *TargetComp = GetCharacterDataComponent(Target);
	if (!TargetComp)
		return;

	const float Percent = CrystalEffectTable::GetBrokenDarknessEnergyPercent(Id);
	if (Percent <= 0.0f)
		return;

	const float BonusEnergy = TargetComp->MaxEP * Percent;
	if (BonusEnergy <= 0.0f)
		return;

	UBrokenDarknessManager *BDManager = Target->FindComponentByClass<UBrokenDarknessManager>();
	if (!BDManager)
		return;

	const ESpellElement Elem = ItemIdentity::GetElement(Id);
	const int32 EPBefore = TargetComp->CurrentEP;

	if (Elem == ESpellElement::Reality)
	{
		BDManager->DrainAndRevertToBase(BonusEnergy);
	}
	else if (Elem == ESpellElement::None)
	{
	}
	else
	{
		BDManager->GrantAbsorptionEnergy(BonusEnergy, Elem);
	}

	OutResult.BrokenDarknessEnergyGained = TargetComp->CurrentEP - EPBefore;

	UE_LOG(LogWoRLoadout, Verbose,
		   TEXT("[ItemExecutor] Broken Darkness crystal (%s): %s energy delta %d (%.0f%% of MaxEP %d)"),
		   *UEnum::GetValueAsString(Elem), *Target->GetName(), OutResult.BrokenDarknessEnergyGained,
		   Percent * 100.0f, TargetComp->MaxEP);
}

UCharacterDataComponent *UItemExecutor::GetCharacterDataComponent(AActor *Actor) const
{
	if (!Actor)
		return nullptr;
	return Actor->FindComponentByClass<UCharacterDataComponent>();
}

USkillEffectManager *UItemExecutor::GetSkillEffectManager() const
{
	return WoRFight::Get<USkillEffectManager>(this);
}

bool UItemExecutor::IsBrokenDarknessCharacter(AActor *Actor) const
{
	UCharacterDataComponent *Comp = GetCharacterDataComponent(Actor);
	if (!Comp)
		return false;
	return Comp->IsBrokenDarkness();
}

bool UItemExecutor::IsAlly(AActor *User, AActor *Target) const
{
	if (!User || !Target)
	{
		return false;
	}
	if (User == Target)
	{
		return true;
	}

	UTurnManager *TurnMgr = nullptr;
	if (UGameInstance *GI = GetGameInstance())
	{
		TurnMgr = WoRFight::Get<UTurnManager>(GI);
	}
	if (!TurnMgr)
	{
		return false;
	}

	const int32 UserTeam = TurnMgr->GetActorTeam(User);
	const int32 TargetTeam = TurnMgr->GetActorTeam(Target);
	return UserTeam >= 0 && UserTeam == TargetTeam;
}


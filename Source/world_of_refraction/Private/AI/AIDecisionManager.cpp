
#include "AI/AIDecisionManager.h"
#include "WoRLog.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Misc/ScopeExit.h"
#include "Combat/Defense/GuardRules.h"
#include "AI/AIDecisionConstants.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/CombatControl.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Loadout/LoadoutComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Rings/RingData.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Combat/Damage/TierPowerConstants.h"
#include "TimerManager.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/EDefenseDirection.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "Combat/Damage/DamageCalculator.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Infusion/InfusionCostHelper.h"
#include "Infusion/InfusionConstants.h"
#include "Combat/CombatConstants.h"
#include "Loadout/Entries/FItemLoadoutSlot.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Inventory/ItemEffectType.h"
#include "Combat/TurnManager.h"
#include "Skills/Definitions/SupportSkillRules.h"
#include "Skills/Definitions/WorldStatRequirements.h"
#include "HAL/IConsoleManager.h"
#include "Combat/Tuning/CombatTuningData.h"
#include "Combat/Actions/ActionPipsRules.h"
#include "Skills/Effects/BreakTable.h"
#include "Equipment/Crystals/AugmentStoneConstants.h"
#include "Inventory/ItemTier.h"
#include "AssetRegistry/AssetRegistryModule.h"

namespace
{
	TAutoConsoleVariable<float> CVarAIThinkDelayScale(
		TEXT("wor.AI.ThinkDelayScale"),
		1.0f,
		TEXT("Multiplier on the AI thinking delay (1 = live; 0 = decide on the next tick, for headless runs)."));

#if !UE_BUILD_SHIPPING
	FAutoConsoleCommandWithWorldAndArgs GAIForceNextSkillCmd(
		TEXT("wor.AI.ForceNextSkill"),
		TEXT("QA (S-124): wor.AI.ForceNextSkill <fighter name or enemy index> <skill asset name>. That fighter's next AI pick is that skill (in its kit or not), then it clears."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World)
		{
			UAIDecisionManager *AI = WoRFight::Get<UAIDecisionManager>(World);
			const ACombatOrchestrator *Combat = World ? ACombatOrchestrator::FindCurrent(World) : nullptr;
			if (Args.Num() < 2 || !AI || !Combat)
			{
				UE_LOG(LogWoR, Warning, TEXT("[AIDecisionManager] wor.AI.ForceNextSkill <fighter name or enemy index> <skill asset name>: needs both, in a fight"));
				return;
			}
			AActor *Fighter = UAIDecisionManager::FindFighterForDebug(Combat, Args[0]);
			USkillDataBase *Skill = Fighter ? UAIDecisionManager::FindSkillForDebug(Fighter, Args[1]) : nullptr;
			if (!Fighter)
			{
				UE_LOG(LogWoR, Warning, TEXT("[AIDecisionManager] wor.AI.ForceNextSkill: no fighter '%s'"), *Args[0]);
				return;
			}
			if (!Skill)
			{
				UE_LOG(LogWoR, Warning, TEXT("[AIDecisionManager] wor.AI.ForceNextSkill: no skill '%s'"), *Args[1]);
				return;
			}
			AI->ForceNextSkill(Fighter, Skill);
		}));
#endif
}

TArray<USpellData *> UAIDecisionManager::GetUsableSpells(const ULoadoutComponent *Loadout)
{
    TArray<USpellData *> Spells = Loadout ? Loadout->GetAvailableSpells() : TArray<USpellData *>();
    // D-083
    const FRingLoadoutEntry *Ring = Loadout ? (Loadout->GetActiveRingLoadout() ? Loadout->GetActiveRingLoadout()
                                                                              : Loadout->GetPrimaryRingLoadout())
                                            : nullptr;
    if (Ring && Ring->RingEntry.AttachedItem.IsSpellSource() && Ring->RingEntry.AttachedItem.IsBroken())
    {
        for (USpellData *Spell : Ring->GetAllSpells(/*bAsIfIntact=*/true))
        {
            if (Spell)
            {
                Spells.AddUnique(Spell);
            }
        }
    }
    Spells.RemoveAll([Loadout](const USpellData *Spell)
                     { return !Loadout->GetBrokenSourceReason(Spell).IsEmpty() || !Loadout->GetOverBudgetReason(Spell).IsEmpty(); });  // S-59
    return Spells;
}

TArray<USpellData *> UAIDecisionManager::GetEasySpellPicks(TArray<USpellData *> Spells, float HPFraction, float HealThreshold)
{
    const bool bMayHeal = HPFraction <= HealThreshold;
    Spells.RemoveAll([bMayHeal](const USpellData *Spell) { return !Spell || (!bMayHeal && IsHealPick(*Spell)); });
    return Spells;
}

USkillEffectManager *
UAIDecisionManager::GetSkillEffectManager() const
{
    return WoRFight::Get<USkillEffectManager>(this);
}

UActionExecutor *
UAIDecisionManager::GetActionExecutor() const
{
    return WoRFight::Get<UActionExecutor>(this);
}

void UAIDecisionManager::Initialize(FSubsystemCollectionBase &Collection)
{
    Super::Initialize(Collection);

    UE_LOG(LogTemp, Log, TEXT("[AIDecisionManager] Initialized"));
}

void UAIDecisionManager::Deinitialize()
{
    ClearCombatOrchestrator();
    UE_LOG(LogTemp, Log, TEXT("[AIDecisionManager] Deinitialized"));
    Super::Deinitialize();
}

void UAIDecisionManager::SetCombatOrchestrator(ACombatOrchestrator *Orchestrator)
{
    CurrentCombat = Orchestrator;
    ResetActedThisTurn();
    BuffRests.Reset();  // S-142: turn numbers restart each fight
    UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] Combat orchestrator set"));
}

void UAIDecisionManager::ClearCombatOrchestrator()
{
    if (UWorld *World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ThinkingTimerHandle);
    }
    CurrentCombat = nullptr;
    PendingActor = nullptr;
    ResetActedThisTurn();
    ForcedSkillActor.Reset();  // S-124: a force on a fighter that never acted does not carry into the next fight
    ForcedSkill = nullptr;
    BuffRests.Reset();  // S-142: a rest does not carry into the next fight
    UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] Combat orchestrator cleared"));
}

void UAIDecisionManager::RequestDecision(AActor *AIActor)
{
    if (!AIActor || !CurrentCombat)
    {
        UE_LOG(LogTemp, Warning, TEXT("[AIDecisionManager] RequestDecision failed - null actor or combat"));
        return;
    }

    PendingActor = AIActor;

    EAIDifficulty Difficulty = GetDifficultyFor(AIActor);
    float Delay = CalculateThinkingDelay(Difficulty);

    Delay *= FMath::Max(0.0f, CVarAIThinkDelayScale.GetValueOnGameThread());
    if (UWorld *World = GetWorld())
    {
        // S-2: one line per step of an AI turn, so its pace can be read from the log's world times.
        UE_LOG(LogWoRCombat, Log, TEXT("[TurnPace] %.2f: %s's turn, thinks %.2f s (difficulty %d)"),
               World->GetTimeSeconds(), *AIActor->GetName(), Delay, static_cast<int32>(Difficulty));
        World->GetTimerManager().ClearTimer(ThinkingTimerHandle);
        if (Delay > 0.0f)
        {
            World->GetTimerManager().SetTimer(
                ThinkingTimerHandle,
                this,
                &UAIDecisionManager::ExecuteDecision,
                Delay,
                false);
        }
        else
        {
            ThinkingTimerHandle = World->GetTimerManager().SetTimerForNextTick(this, &UAIDecisionManager::ExecuteDecision);
        }
    }
}

void UAIDecisionManager::CancelPendingDecision()
{
    if (UWorld *World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ThinkingTimerHandle);
    }
    if (PendingActor)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s decision cancelled"), *PendingActor->GetName());
    }
    PendingActor = nullptr;
}

void UAIDecisionManager::ExecuteDecision()
{
    if (!PendingActor || !CurrentCombat)
    {
        UE_LOG(LogTemp, Warning, TEXT("[AIDecisionManager] ExecuteDecision - no pending actor or combat"));
        return;
    }

    AActor *Actor = PendingActor;
    PendingActor = nullptr;

    AActor *CurrentTurnActor = CurrentCombat->GetCurrentActor();
    if (Actor != CurrentTurnActor)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[AIDecisionManager] %s decision dropped - turn moved to %s while thinking"),
               *Actor->GetName(),
               CurrentTurnActor ? *CurrentTurnActor->GetName() : TEXT("none"));
        return;
    }
    UE_LOG(LogWoRCombat, Log, TEXT("[TurnPace] %.2f: %s acts"), GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0, *Actor->GetName());
    if (WoRHitchLog::IsOn())
    {
        WoRHitchLog::Note(FString::Printf(TEXT("AI decides for %s"), *Actor->GetName()));  // S-90
    }

    // S-142: counted as the turn's decision ends, so a buff cast this turn (noted at submit, same turn) rests its next turns in full
    const int32 DecisionTurn = CurrentCombat->GetCurrentTurnNumber();
    ON_SCOPE_EXIT { CountDownBuffRest(Actor, DecisionTurn); };

    // D-001
    const USkillEffectManager *EffectManager = GetSkillEffectManager();
    const bool bStunned = EffectManager && EffectManager->IsStunned(Actor);
    const bool bRandomAction = !bStunned && EffectManager && EffectManager->HasEffectOfType(Actor, ESkillEffectType::RandomSkill);
    bool bForced = false;
    FAction Action = BuildTurnAction(Actor, bStunned, bRandomAction, bForced);

    const FActionValidationResult Validation = CurrentCombat->ValidateAction(Action);
    if (!Validation.bIsValid)
    {
        UE_LOG(LogTemp, Warning, TEXT("[AIDecisionManager] %s chose an invalid action (%s) - falling back%s"),
               *Actor->GetName(), *Validation.ErrorMessage, bForced ? TEXT(" (it was the forced pick, S-124; the force is used up)") : TEXT(""));
        Action = BuildFallbackAction(Actor);
        PickNotes.bScored = false;
        // D-282
        if (!bStunned && !bRandomAction && !CurrentCombat->ValidateAction(Action).bIsValid)
        {
            FAction Bank;
            Bank.ActionType = EActionType::EndTurn;
            CurrentCombat->SubmitActionAsync(Bank);
            return;
        }
    }

    if (Action.ActionType == EActionType::EndTurn)
    {
        LastSpendOrBankString = FString::Printf(TEXT("%s: bank (nothing to strike with, S-151)"), *Actor->GetName());
    }
    else if (!bStunned && !bRandomAction && CurrentCombat)
    {
        const FAISpendOrBankDecision Decision = DecideSpendOrBank(Actor, Action);
        LastSpendOrBankString = FString::Printf(TEXT("%s: %s"), *Actor->GetName(), *Decision.ToString());
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s"), *LastSpendOrBankString);
        if (Decision.Choice == EAISpendOrBank::Bank && !bForced)
        {
            FAction Bank;
            Bank.ActionType = EActionType::EndTurn;
            CurrentCombat->SubmitActionAsync(Bank);
            return;
        }
        LastActedActor = Actor;
        LastActedTurn = CurrentCombat->GetCurrentTurnNumber();
    }

    UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s executing action type %d"),
           *Actor->GetName(), static_cast<int32>(Action.ActionType));

    NoteIfSelfHeal(Actor, Action);
    NoteSupportCast(Actor, Action, DecisionTurn);
    CurrentCombat->SubmitActionAsync(Action);
}

void UAIDecisionManager::NoteSupportCast(const AActor *Actor, const FAction &Action, int32 TurnNumber)
{
    const USkillDataBase *Skill = Action.SpellData ? static_cast<const USkillDataBase *>(Action.SpellData) : Action.SkillData;
    if (!Actor || !Skill || !IsAllyBuffSkill(*Skill))
    {
        return;
    }
    int32 Lasts = AIConstants::MIN_BUFF_REST_TURNS;
    for (const FSkillEffect &Effect : Skill->GetAllEffects())
    {
        for (const FSkillEffectPayload &Payload : Effect.Payloads)
        {
            if (SkillEffectClassification::IsBuff(Payload.EffectType, Payload.GetClassifyingMagnitude()))
            {
                Lasts = FMath::Max(Lasts, Payload.Duration);
            }
        }
    }
    BuffRests.Add(Actor, {Lasts, TurnNumber});
    UE_LOG(LogTemp, Log, TEXT("[AIDecisionManager] %s cast %s: no buffs for its next %d turns (S-142)"), *Actor->GetName(), *Skill->GetName(), Lasts);
}

void UAIDecisionManager::CountDownBuffRest(const AActor *Actor, int32 TurnNumber)
{
    FBuffRest *Rest = BuffRests.Find(Actor);
    if (Rest && Rest->TurnsLeft > 0 && Rest->LastCountedTurn != TurnNumber)
    {
        --Rest->TurnsLeft;
        Rest->LastCountedTurn = TurnNumber;
    }
}

bool UAIDecisionManager::IsBuffResting(const AActor *Actor) const
{
    const FBuffRest *Rest = BuffRests.Find(Actor);
    return Rest && Rest->TurnsLeft > 0;
}

void UAIDecisionManager::ForceNextSkill(AActor *Actor, USkillDataBase *Skill)
{
    ForcedSkillActor = Actor;
    ForcedSkill = Skill;
    UE_LOG(LogWoR, Display, TEXT("[AIDecisionManager] %s's next pick is forced to %s (S-124)"), *GetNameSafe(Actor), *GetNameSafe(Skill));
}

bool UAIDecisionManager::TryForcedSkill(AActor *Actor, FAction &Action)
{
    if (!Actor || ForcedSkillActor.Get() != Actor || !ForcedSkill)
    {
        return false;
    }
    USkillDataBase *Skill = ForcedSkill;
    ForcedSkillActor.Reset();
    ForcedSkill = nullptr;
    const TArray<AActor *> Enemies = CurrentCombat ? CurrentCombat->GetLivingEnemies(Actor) : TArray<AActor *>();
    const bool bOnOwnSide = Skill->TargetType == ETargetType::Self || Skill->TargetType == ETargetType::Ally;
    AActor *Target = nullptr;
    if (bOnOwnSide)
    {
        Target = Actor;
    }
    else if (Action.Targets.Num() > 0 && Enemies.Contains(Action.Targets[0]))
    {
        Target = Action.Targets[0];
    }
    else if (Enemies.Num() > 0)
    {
        Target = Enemies[0];
    }
    Action = MakeSkillAction(Actor, Target, Skill);
    PickNotes.bScored = false;
    UE_LOG(LogWoR, Display, TEXT("[AIDecisionManager] %s uses its forced pick %s on %s (S-124)"), *Actor->GetName(), *Skill->GetName(),
           *GetNameSafe(Target));
    return true;
}

AActor *UAIDecisionManager::FindFighterForDebug(const ACombatOrchestrator *Combat, const FString &NameOrIndex)
{
    if (!Combat)
    {
        return nullptr;
    }
    const TArray<AActor *> &Enemies = Combat->GetOpposingParty();
    if (NameOrIndex.IsNumeric())
    {
        const int32 Index = FCString::Atoi(*NameOrIndex);
        return Enemies.IsValidIndex(Index) ? Enemies[Index] : nullptr;
    }
    AActor *Partial = nullptr;
    for (const TArray<AActor *> *Side : {&Enemies, &Combat->GetLocalParty()})
    {
        for (AActor *Fighter : *Side)
        {
            if (Fighter && Fighter->GetName().Equals(NameOrIndex, ESearchCase::IgnoreCase))
            {
                return Fighter;
            }
            if (!Partial && Fighter && Fighter->GetName().Contains(NameOrIndex))
            {
                Partial = Fighter;
            }
        }
    }
    return Partial;  // "Enemy_1" picks Enemy_1 itself before Enemy_10
}

USkillDataBase *UAIDecisionManager::FindSkillForDebug(const AActor *Actor, const FString &AssetName)
{
    TArray<USkillDataBase *> Kit;
    if (const ULoadoutComponent *Loadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr)
    {
        Kit.Append(GetUsableSpells(Loadout));
        Kit.Append(Loadout->GetAvailableAbilities());
        Kit.Append(Loadout->GetAllWeaponAttacks());
    }
    for (USkillDataBase *Skill : Kit)
    {
        if (Skill && Skill->GetName().Equals(AssetName, ESearchCase::IgnoreCase))
        {
            return Skill;
        }
    }
    const IAssetRegistry &Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    TArray<FAssetData> Assets;
    Registry.GetAssetsByClass(USkillDataBase::StaticClass()->GetClassPathName(), Assets, /*bSearchSubClasses=*/true);
    for (const FAssetData &Asset : Assets)
    {
        if (Asset.AssetName.ToString().Equals(AssetName, ESearchCase::IgnoreCase))
        {
            return Cast<USkillDataBase>(Asset.GetAsset());
        }
    }
    return nullptr;
}

bool UAIDecisionManager::ExpandGroupTargets(FAction &Action, const TArray<AActor *> &LivingEnemies)
{
    const USkillDataBase *Skill = Action.ActionType == EActionType::Spell ? Action.SpellData
                                  : Action.ActionType == EActionType::Ability ? Action.SkillData
                                                                              : nullptr;
    const bool bAtAnEnemy = Action.Targets.Num() > 0 && LivingEnemies.Contains(Action.Targets[0]);
    if (!Skill || Skill->TargetCount != ETargetCount::All || Skill->TargetType == ETargetType::Self || Skill->TargetType == ETargetType::Ally ||
        !bAtAnEnemy || LivingEnemies.Num() <= Action.Targets.Num())
    {
        return false;
    }
    AActor *Chosen = Action.Targets[0];
    Action.Targets = {Chosen};
    for (AActor *Enemy : LivingEnemies)
    {
        Action.Targets.AddUnique(Enemy);
    }
    return true;
}

void UAIDecisionManager::NoteIfSelfHeal(AActor *Actor, const FAction &Action) const
{
    // S-60: counted only once the heal passed validation and the spend-or-bank check, so a refused heal is not lost
    const bool bOnSelf = Action.Targets.Num() == 1 && Action.Targets[0] == Actor;
    const bool bHealSpell = Action.ActionType == EActionType::Spell && Action.SpellData && IsHealPick(*Action.SpellData);
    const bool bHealItem = Action.ActionType == EActionType::Item && ItemIdentity::GetItemEffectType(Action.ItemData) == EItemEffectType::RestoreHealth;
    if (CurrentCombat && bOnSelf && (bHealSpell || bHealItem))
    {
        CurrentCombat->NoteSelfHeal(Actor);
    }
}

FAction UAIDecisionManager::BuildTurnAction(AActor *Actor, bool bStunned, bool bRandomAction, bool &bOutForced)
{
    FAction Action = bStunned        ? BuildFallbackAction(Actor)
                     : bRandomAction ? BuildRandomAction(Actor)
                                     : BuildAction(Actor);
    bOutForced = !bStunned && !bRandomAction && TryForcedSkill(Actor, Action);  // S-124: a stun or random-skill effect wins; the force waits
    if (!CurrentCombat)
    {
        return Action;
    }
    if (ExpandGroupTargets(Action, CurrentCombat->GetLivingEnemies(Actor)))
    {
        UE_LOG(LogTemp, Log, TEXT("[AIDecisionManager] %s's %s hits all %d enemies (All count, S-79)"), *Actor->GetName(),
               *GetNameSafe(Action.ActionType == EActionType::Spell ? static_cast<UObject *>(Action.SpellData) : Action.SkillData), Action.Targets.Num());
    }
    if (AimOwnSideSkill(Actor, Action, CurrentCombat->GetLivingAllies(Actor)))
    {
        UE_LOG(LogWoRCombat, Log, TEXT("[AIDecisionManager] %s's %s aims at its own side (%s), not the enemy it picked (S-125)"), *Actor->GetName(),
               *GetNameSafe(Action.ActionType == EActionType::Spell ? static_cast<UObject *>(Action.SpellData) : Action.SkillData),
               *GetNameSafe(Action.Targets[0]));
    }
    return Action;
}

bool UAIDecisionManager::AimOwnSideSkill(AActor *Caster, FAction &Action, const TArray<AActor *> &LivingAllies)
{
    const USkillDataBase *Skill = Action.ActionType == EActionType::Spell     ? Action.SpellData
                                  : Action.ActionType == EActionType::Ability ? Action.SkillData
                                                                              : nullptr;
    if (!Caster || !Skill)
    {
        return false;
    }
    // an Anyone skill that cannot hurt (no damage, no status buildup, no debuff) is a buff: the old BlazingSpeed
    const bool bHarmlessAnyone = Skill->TargetType == ETargetType::Anyone && Skill->BaseDamage <= 0 &&
                                 SupportSkillRules::GetAuthoredStatusBuildup(Skill) <= 0 && !Skill->HasDebuffEffects();
    const bool bAlliesCount = Skill->TargetType == ETargetType::Ally || bHarmlessAnyone;
    if (Skill->TargetType != ETargetType::Self && !bAlliesCount)
    {
        return false;
    }
    const auto OnOwnSide = [Caster, &LivingAllies, bAlliesCount](const AActor *Target)
    { return Target == Caster || (bAlliesCount && LivingAllies.Contains(Target)); };
    const TArray<AActor *> OwnSide = Action.Targets.FilterByPredicate(OnOwnSide);
    if (OwnSide.Num() > 0 && OwnSide.Num() == Action.Targets.Num())
    {
        return false;
    }
    Action.Targets = OwnSide.Num() > 0 ? OwnSide : TArray<AActor *>{Caster};  // an enemy in a mixed list drops; none left: the caster
    return true;
}

FAction UAIDecisionManager::BuildFallbackAction(AActor *AIActor) const
{
    FAction Defend;
    Defend.ActionType = EActionType::Defend;

    if (!AIActor || !CurrentCombat)
    {
        return Defend;
    }

    ULoadoutComponent *Loadout = AIActor->FindComponentByClass<ULoadoutComponent>();
    const TArray<AActor *> Enemies = CurrentCombat->GetLivingEnemies(AIActor);
    if (Loadout && Enemies.Num() > 0)
    {
        FAction Attack;
        Attack.ActionType = EActionType::Ability;
        Attack.SkillData = Loadout->GetCurrentAttack();
        Attack.Targets.Add(Enemies[0]);
        if (Attack.SkillData && CurrentCombat->ValidateAction(Attack).bIsValid)
        {
            return Attack;
        }
    }

    // D-001
    return Defend;
}

FAction UAIDecisionManager::BuildRandomAction(AActor *Actor) const
{
    FAction Defend;
    Defend.ActionType = EActionType::Defend;

    const ULoadoutComponent *Loadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr;
    const TArray<AActor *> Enemies = CurrentCombat ? CurrentCombat->GetLivingEnemies(Actor) : TArray<AActor *>();
    if (!Loadout || Enemies.Num() == 0)
    {
        return Defend;
    }

    TArray<AActor *> Allies = CurrentCombat->GetLivingAllies(Actor);
    Allies.AddUnique(Actor);
    TArray<FAction> Candidates;
    Candidates.Add(Defend);
    auto AddIfValid = [this, Actor, &Candidates, &Enemies, &Allies](FAction Candidate, ETargetType TargetType)
    {
        const TArray<AActor *> &Side = TargetType == ETargetType::Ally ? Allies : Enemies;
        Candidate.Targets.Add(TargetType == ETargetType::Self ? Actor : Side[UBattleRandomSubsystem::RandRange(this, 0, Side.Num() - 1)]);
        if (CurrentCombat->ValidateAction(Candidate).bIsValid)
        {
            Candidates.Add(Candidate);
        }
    };

    FAction Attack;
    Attack.ActionType = EActionType::Ability;
    Attack.SkillData = Loadout->GetCurrentAttack();
    if (Attack.SkillData)
    {
        AddIfValid(Attack, ETargetType::Enemy);
    }
    for (USpellData *Spell : GetUsableSpells(Loadout))
    {
        FAction Cast;
        Cast.ActionType = EActionType::Spell;
        Cast.SpellData = Spell;
        AddIfValid(Cast, Spell->TargetType);
    }
    for (UAbilityData *Ability : Loadout->GetAvailableAbilities())
    {
        FAction Use;
        Use.ActionType = EActionType::Ability;
        Use.SkillData = Ability;
        AddIfValid(Use, Ability->TargetType);
    }

    const FAction &Picked = Candidates[UBattleRandomSubsystem::RandRange(this, 0, Candidates.Num() - 1)];
    const FString PickedName = Picked.SpellData   ? Picked.SpellData->GetName()
                               : Picked.SkillData ? Picked.SkillData->GetName()
                                                  : FString(TEXT("Defend"));
    UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s is Void-broken - random action %s (%d choices)"),
           *Actor->GetName(), *PickedName, Candidates.Num());
    return Picked;
}

float UAIDecisionManager::EstimateBaseStatusBuildup(const UCharacterDataComponent *AttackerComp, const USkillDataBase *Skill)
{
    if (!AttackerComp || !Skill)
    {
        return 0.0f;
    }
    // TODO(B-200): element-keyed StatusMultiplierBuff/Debuff (AddStatusBuildup step 5b) is not read; the cast element is resolved only at execution.
    return SupportSkillRules::GetAuthoredStatusBuildup(Skill) * AttackerComp->GetEffectiveStatusMultiplier();
}

EAIDifficulty UAIDecisionManager::GetCurrentDifficulty() const
{
    if (CurrentCombat)
    {
        return CurrentCombat->GetCombatDifficulty();
    }
    return EAIDifficulty::Medium;
}

EAIDifficulty UAIDecisionManager::GetDifficultyFor(const AActor *ForActor) const
{
    if (CurrentCombat && ForActor &&
        CurrentCombat->GetLocalParty().ContainsByPredicate([ForActor](const AActor *Member) { return Member == ForActor; }))
    {
        // Q-21
        return CombatControl::GetAISeatDifficulty(ForActor);
    }
    const UBossPhaseComponent *Boss = ForActor ? ForActor->FindComponentByClass<UBossPhaseComponent>() : nullptr;
    if (Boss && Boss->GetAggressionSteps() > 0)
    {
        const int32 Stepped = FMath::Min(static_cast<int32>(GetCurrentDifficulty()) + Boss->GetAggressionSteps(),
                                         static_cast<int32>(EAIDifficulty::Expert));
        return static_cast<EAIDifficulty>(Stepped);
    }
    return GetCurrentDifficulty();
}

FAction UAIDecisionManager::BuildAction(AActor *AIActor)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(WoR_AIBuildAction);
    EstimateMemo.Reset();
    EstimatePreviewCount = 0;
    EstimateMemoHitCount = 0;
    PickNotes = FAIPickNotes();
    TGuardValue<bool> MemoScope(bEstimateMemoActive, true);
    ON_SCOPE_EXIT
    {
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s decision: %d damage previews, %d memo hits"),
               AIActor ? *AIActor->GetName() : TEXT("null"), EstimatePreviewCount, EstimateMemoHitCount);
        EstimateMemo.Reset();
    };
    FAction Action;
    Action.ActionType = EActionType::Defend;

    if (!AIActor)
    {
        return Action;
    }

    ULoadoutComponent *Loadout = AIActor->FindComponentByClass<ULoadoutComponent>();
    UCharacterDataComponent *CharComp = AIActor->FindComponentByClass<UCharacterDataComponent>();

    if (!Loadout || !CharComp || !CharComp->CharacterData)
    {
        UE_LOG(LogTemp, Warning, TEXT("[AIDecisionManager] %s missing Loadout or CharacterData"),
               *AIActor->GetName());
        return Action;
    }

    TArray<AActor *> Enemies = CurrentCombat->GetLivingEnemies(AIActor);
    if (Enemies.Num() == 0)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] No living enemies - defending"));
        return Action;
    }

    EAIDifficulty Difficulty = GetDifficultyFor(AIActor);

    if (Difficulty == EAIDifficulty::Easy)
    {
        AActor *Target = Enemies[UBattleRandomSubsystem::RandRange(this, 0, Enemies.Num() - 1)];
        EAIActionChoice ChosenType = ChooseActionType(AIActor, Loadout);

        Action.Targets.Add(Target);
        // S-107b: Easy picks at random, but only among skills it can pay for (an unpaid pick is refused, the turn lost);
        // S-145: and, as the scored path, no second wind-up while one is armed (it stacked Tidal Waves)
        const auto Unusable = [this, AIActor](USkillDataBase *Skill) { return !Skill || !CanAffordSkill(AIActor, Skill) || !MayArm(AIActor, Skill); };

        switch (ChosenType)
        {
        case EAIActionChoice::Spell:
        {
            const float HPFraction = CharComp->MaxHP > 0 ? static_cast<float>(CharComp->CurrentHP) / CharComp->MaxHP : 0.0f;
            // S-60: a boss that has used its one self-heal gets no heal pick (a threshold no HP fraction reaches)
            constexpr float NoHealThreshold = -1.0f;
            const bool bMaySelfHeal = !CurrentCombat || CurrentCombat->CanSelfHeal(AIActor);
            TArray<USpellData *> Spells = GetEasySpellPicks(GetUsableSpells(Loadout), HPFraction, bMaySelfHeal ? WoRTuning::Get().AIHealHPThresholdEasy : NoHealThreshold);
            Spells.RemoveAll(Unusable);
            if (Spells.Num() == 0)
            {
                // S-36: only a heal was left, above the threshold: the basic attack (Defend without one).
                Action.SkillData = Loadout->GetCurrentAttack();
                Action.ActionType = Unusable(Action.SkillData) ? EActionType::Defend : EActionType::Ability;
                break;
            }
            Action.ActionType = EActionType::Spell;
            Action.SpellData = Spells[UBattleRandomSubsystem::RandRange(this, 0, Spells.Num() - 1)];
            if (IsHealPick(*Action.SpellData))
            {
                Action.Targets = {AIActor};  // as TrySurvivalBranch heals itself
            }
            break;
        }
        case EAIActionChoice::Ability:
        {
            TArray<UAbilityData *> Abilities = Loadout->GetAvailableAbilities();
            Abilities.RemoveAll(Unusable);
            Action.ActionType = Abilities.Num() > 0 ? EActionType::Ability : EActionType::Defend;
            if (Abilities.Num() > 0)
            {
                Action.SkillData = Abilities[UBattleRandomSubsystem::RandRange(this, 0, Abilities.Num() - 1)];
            }
            break;
        }
        case EAIActionChoice::Attack:
        {
            // S-108 (Q-S108): any weapon's attack, not only the current one; one attack draws no random number
            TArray<USkillDataBase *> Attacks = Loadout->GetAllWeaponAttacks();
            Attacks.RemoveAll(Unusable);
            Action.ActionType = Attacks.Num() > 0 ? EActionType::Ability : EActionType::Defend;
            Action.SkillData = Attacks.Num() > 1    ? Attacks[UBattleRandomSubsystem::RandRange(this, 0, Attacks.Num() - 1)]
                               : Attacks.Num() == 1 ? Attacks[0]
                                                    : nullptr;
            break;
        }
        case EAIActionChoice::Defend:
        default:
            Action.ActionType = EActionType::Defend;
            break;
        }

        return Action;
    }

    return BuildAction_Smart(AIActor, Loadout, CharComp);
}

EAIActionChoice UAIDecisionManager::ChooseActionType(AActor *AIActor, ULoadoutComponent *Loadout)
{
    if (!Loadout)
    {
        return EAIActionChoice::Defend;
    }

    TArray<EAIActionChoice> Options;

    if (Loadout->GetAllWeaponAttacks().Num() > 0)
    {
        Options.Add(EAIActionChoice::Attack);
    }

    if (GetUsableSpells(Loadout).Num() > 0)
    {
        Options.Add(EAIActionChoice::Spell);
    }

    if (Loadout->GetAvailableAbilities().Num() > 0)
    {
        Options.Add(EAIActionChoice::Ability);
    }

    if (Options.Num() > 0)
    {
        int32 Index = UBattleRandomSubsystem::RandRange(this, 0, Options.Num() - 1);
        return Options[Index];
    }

    return EAIActionChoice::Defend;
}

void UAIDecisionManager::GetThinkingDelayRange(EAIDifficulty Difficulty, float &OutMin, float &OutMax) const
{
    switch (Difficulty)
    {
    case EAIDifficulty::Easy:
        OutMin = AIConstants::EASY_THINK_MIN;
        OutMax = AIConstants::EASY_THINK_MAX;
        break;
    case EAIDifficulty::Medium:
        OutMin = AIConstants::MEDIUM_THINK_MIN;
        OutMax = AIConstants::MEDIUM_THINK_MAX;
        break;
    case EAIDifficulty::Hard:
        OutMin = AIConstants::HARD_THINK_MIN;
        OutMax = AIConstants::HARD_THINK_MAX;
        break;
    case EAIDifficulty::Expert:
        OutMin = AIConstants::EXPERT_THINK_MIN;
        OutMax = AIConstants::EXPERT_THINK_MAX;
        break;
    default:
        OutMin = AIConstants::MEDIUM_THINK_MIN;
        OutMax = AIConstants::MEDIUM_THINK_MAX;
        break;
    }
}

float UAIDecisionManager::CalculateThinkingDelay(EAIDifficulty Difficulty) const
{
    float Min, Max;
    GetThinkingDelayRange(Difficulty, Min, Max);
    return UBattleRandomSubsystem::FRandRange(this, Min, Max);
}

EDefenseType UAIDecisionManager::ChooseDefenseType(AActor *Defender, float AttackSize, int32 BaseDamage, EAIDifficulty Difficulty) const
{
    // S-132 (Q-132): a lethal hit gets the same pick as any other hit (no last-stand Dodge).
    const bool bCanDodge = true;

    if (Difficulty == EAIDifficulty::Easy)
    {
        return EDefenseType::Block;
    }

    if (Difficulty == EAIDifficulty::Medium)
    {
        if (bCanDodge && UBattleRandomSubsystem::RandBool(this))
        {
            return EDefenseType::Dodge;
        }
        return EDefenseType::Block;
    }

    if (bCanDodge)
    {
        return EDefenseType::Dodge;
    }

    float ParryChance = (Difficulty == EAIDifficulty::Expert) ? AIConstants::EXPERT_PARRY_CHANCE : AIConstants::HARD_PARRY_CHANCE;
    if (UBattleRandomSubsystem::FRand(this) < ParryChance)
    {
        return EDefenseType::Parry;
    }

    return EDefenseType::Block;
}

float UAIDecisionManager::GetDefenseAttemptChance(EAIDifficulty Difficulty) const
{
    switch (Difficulty)
    {
    case EAIDifficulty::Easy:
        return WoRTuning::Get().AIDefenseAttemptEasy;
    case EAIDifficulty::Medium:
        return WoRTuning::Get().AIDefenseAttemptMedium;
    case EAIDifficulty::Hard:
        return WoRTuning::Get().AIDefenseAttemptHard;
    case EAIDifficulty::Expert:
        return WoRTuning::Get().AIDefenseAttemptExpert;
    default:
        return WoRTuning::Get().AIDefenseAttemptMedium;
    }
}

double UAIDecisionManager::CalculateDefenseDelta(EAIDifficulty AIDiff, EDefenseType ChosenType,
                                                 const FDefenseDifficultyTriple &ImpactDifficulty,
                                                 AActor *Defender, AActor *Attacker, EActionType AttackType) const
{
    if (!DefenseSystemRef)
    {
        return 0.0;
    }

    const EDefenseDifficulty BandTier =
        (ChosenType == EDefenseType::Parry) ? ImpactDifficulty.Parry :
        (ChosenType == EDefenseType::Dodge) ? ImpactDifficulty.Dodge :
        (ChosenType == EDefenseType::Block) ? ImpactDifficulty.Block :
                                              EDefenseDifficulty::Easy;

    const float Mult = DefenseDifficultyMultiplier(BandTier);
    const float Window = DefenseSystemRef->GetEffectiveDefenseInputWindow(Defender, Attacker, AttackType);
    const float Band = DefenseSystemRef->PerfectThreshold * Mult;

    float BandMult;
    switch (AIDiff)
    {
    case EAIDifficulty::Easy:
        BandMult = AIConstants::EASY_DELTA_BAND_MULT;
        break;
    case EAIDifficulty::Medium:
        BandMult = AIConstants::MEDIUM_DELTA_BAND_MULT;
        break;
    case EAIDifficulty::Hard:
        BandMult = AIConstants::HARD_DELTA_BAND_MULT;
        break;
    case EAIDifficulty::Expert:
        BandMult = AIConstants::EXPERT_DELTA_BAND_MULT;
        break;
    default:
        BandMult = AIConstants::MEDIUM_DELTA_BAND_MULT;
        break;
    }

    double Delta = static_cast<double>(Band) * BandMult;
    Delta += Delta * UBattleRandomSubsystem::FRandRange(this, -AIConstants::DEFENSE_DELTA_JITTER_FRAC, AIConstants::DEFENSE_DELTA_JITTER_FRAC);

    Delta = FMath::Clamp(Delta, 0.0, static_cast<double>(Window * Mult));
    return Delta;
}

void UAIDecisionManager::TrySynthesizeImpactDefense(AActor *Defender, AActor *Attacker, EActionType AttackType,
                                                    int32 BaseDamage, float AttackSize,
                                                    const FDefenseDifficultyTriple &ImpactDifficulty, double ImpactTime)
{
    if (!Defender)
    {
        return;
    }

    if (!DefenseSystemRef)
    {
        DefenseSystemRef = WoRFight::Get<UDefenseSystem>(this);
    }
    if (!DefenseSystemRef)
    {
        UE_LOG(LogTemp, Warning, TEXT("[AIDecisionManager] TrySynthesizeImpactDefense - no DefenseSystem"));
        return;
    }

    const EAIDifficulty Diff = GetDifficultyFor(Defender);

    if (UBattleRandomSubsystem::FRand(this) > GetDefenseAttemptChance(Diff))
    {
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s eats impact (attempt roll failed)"),
               *Defender->GetName());
        return;
    }

    // D-084
    const EDefenseType Choice = GuardRules::Normalize(ChooseDefenseType(Defender, AttackSize, BaseDamage, Diff));
    if (Choice == EDefenseType::None)
    {
        return;
    }

    EDefenseDirection Dir = EDefenseDirection::None;
    if (Choice == EDefenseType::Dodge)
    {
        Dir = UBattleRandomSubsystem::RandBool(this) ? EDefenseDirection::Left : EDefenseDirection::Right;
    }

    const double Delta = CalculateDefenseDelta(Diff, Choice, ImpactDifficulty, Defender, Attacker, AttackType);
    const double InputTime = ImpactTime - Delta;

    DefenseSystemRef->SubmitDefenseInput(Defender, Choice, Dir, InputTime);

    UE_LOG(LogTemp, Verbose,
           TEXT("[AIDecisionManager] %s synthesized defense type %d (tier %d, Delta %.3fs, InputTime %.3f, ImpactTime %.3f)"),
           *Defender->GetName(), static_cast<int32>(Choice), static_cast<int32>(Diff), Delta, InputTime, ImpactTime);
}

int32 UAIDecisionManager::ScoreTarget(AActor *Attacker, AActor *Target, int32 EstimatedDamage)
{
    if (!Target)
    {
        return 0;
    }

    int32 Score = 0;
    int32 TargetHP = GetCurrentHP(Target);
    int32 TargetMaxHP = GetMaxHP(Target);
    const UCombatTuningData &Tuning = WoRTuning::Get();

    if (CanKillTarget(Attacker, Target, EstimatedDamage))
    {
        Score += Tuning.AIKillPotentialScore;

        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s can kill %s (+%d)"),
               *Attacker->GetName(), *Target->GetName(), Tuning.AIKillPotentialScore);
    }

    float HPPercent = GetHPPercent(Target);
    int32 HPMissingScore = FMath::RoundToInt((1.0f - HPPercent) * Tuning.AIHPMissingWeight);
    Score += HPMissingScore;

    int32 ThreatScore = FMath::RoundToInt(CalculateThreatLevel(Target) * Tuning.AIThreatWeight);
    Score += ThreatScore;

    UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] Score for %s: %d (Kill:%s, HP:%.0f%%, Threat:%d)"),
           *Target->GetName(), Score,
           CanKillTarget(Attacker, Target, EstimatedDamage) ? TEXT("Yes") : TEXT("No"),
           HPPercent * 100.0f, ThreatScore);

    return Score;
}

AActor *UAIDecisionManager::SelectBestTarget(AActor *Attacker, const TArray<AActor *> &Enemies)
{
    if (Enemies.Num() == 0)
    {
        return nullptr;
    }

    EAIDifficulty Difficulty = GetDifficultyFor(Attacker);
    if (Difficulty == EAIDifficulty::Easy)
    {
        int32 RandomIndex = UBattleRandomSubsystem::RandRange(this, 0, Enemies.Num() - 1);
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] Easy difficulty - random target: %s"),
               *Enemies[RandomIndex]->GetName());
        return Enemies[RandomIndex];
    }

    AActor *BestTarget = nullptr;
    int32 BestScore = -1;

    for (AActor *Enemy : Enemies)
    {
        int32 EstimatedDamage = EstimateBestDamage(Attacker, Enemy);
        int32 Score = ScoreTarget(Attacker, Enemy, EstimatedDamage);

        if (Score > BestScore)
        {
            BestScore = Score;
            BestTarget = Enemy;
        }
    }

    if (BestTarget)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] Best target: %s (Score: %d)"),
               *BestTarget->GetName(), BestScore);
    }

    return BestTarget ? BestTarget : Enemies[0];
}

int32 UAIDecisionManager::EstimateBestDamage(AActor *Attacker, AActor *Target)
{
    ULoadoutComponent *Loadout = Attacker->FindComponentByClass<ULoadoutComponent>();
    UCharacterDataComponent *CharComp = Attacker->FindComponentByClass<UCharacterDataComponent>();

    if (!Loadout || !CharComp || !CharComp->CharacterData)
    {
        return 50;
    }

    int32 BestDamage = 0;

    TArray<USpellData *> Spells = GetUsableSpells(Loadout);
    for (USpellData *Spell : Spells)
    {
        if (Spell)
        {
            int32 SpellDamage = EstimateSkillDamage(Attacker, Target, Spell);
            BestDamage = FMath::Max(BestDamage, SpellDamage);
        }
    }

    TArray<UAbilityData *> Abilities = Loadout->GetAvailableAbilities();
    for (UAbilityData *Ability : Abilities)
    {
        if (Ability)
        {
            int32 AbilityDamage = EstimateSkillDamage(Attacker, Target, Ability);
            BestDamage = FMath::Max(BestDamage, AbilityDamage);
        }
    }

    if (USkillDataBase *Attack = Loadout->GetCurrentAttack())
    {
        if (UAbilityData *AttackAbility = Cast<UAbilityData>(Attack))
        {
            const int32 AttackDamage = EstimateSkillDamage(Attacker, Target, AttackAbility);
            BestDamage = FMath::Max(BestDamage, AttackDamage);
        }
    }

    return BestDamage > 0 ? BestDamage : 50;
}

int32 UAIDecisionManager::EstimateSpellDamage(AActor *Attacker, AActor *Target, USpellData *Spell, int32 InfusionLevel, EInfusionSourceOption InfusionSource) const
{
    // OBSOLETE (B-345): the one skill path.
    return EstimateSkillDamage(Attacker, Target, Spell, InfusionLevel, InfusionSource);
}

int32 UAIDecisionManager::EstimateAbilityDamage(AActor *Attacker, AActor *Target, UAbilityData *Ability, int32 InfusionLevel, EInfusionSourceOption InfusionSource) const
{
    // OBSOLETE (B-345): the one skill path.
    return EstimateSkillDamage(Attacker, Target, Ability, InfusionLevel, InfusionSource);
}

// D-136

FAction UAIDecisionManager::MakeSkillAction(AActor *Attacker, AActor *Target, USkillDataBase *Skill, int32 InfusionLevel,
                                            EInfusionSourceOption InfusionSource) const
{
    FAction Action;
    if (USpellData *Spell = Cast<USpellData>(Skill))
    {
        const ULoadoutComponent *AttackerLoadout = Attacker ? Attacker->FindComponentByClass<ULoadoutComponent>() : nullptr;
        Action.ActionType = EActionType::Spell;
        Action.SpellData = Spell;
        Action.SpellSource = AttackerLoadout ? AttackerLoadout->ResolveSpellSource(Spell) : ESpellSource::Innate;
        Action.SpellInfusionLevel = InfusionLevel;
    }
    else
    {
        Action.ActionType = EActionType::Ability;
        Action.SkillData = Skill;
        Action.AbilityInfusionLevel = InfusionLevel;
    }
    Action.SelectedSource = InfusionLevel > 0 ? InfusionSource : EInfusionSourceOption::None;
    if (Target)
    {
        Action.Targets.Add(Target);
    }
    return Action;
}

int32 UAIDecisionManager::EstimateSkillDamage(AActor *Attacker, AActor *Target, USkillDataBase *Skill, int32 InfusionLevel,
                                              EInfusionSourceOption InfusionSource) const
{
    if (!Attacker || !Skill)
    {
        return 0;
    }
    return EstimateActionDamage(Attacker, Target, MakeSkillAction(Attacker, Target, Skill, InfusionLevel, InfusionSource));
}

float UAIDecisionManager::EstimateSkillStatusScore(AActor *Attacker, AActor *Target, USkillDataBase *Skill)
{
    if (!Attacker || !Target || !Skill)
    {
        return 0.0f;
    }

    UCharacterDataComponent *AttackerComp = Attacker->FindComponentByClass<UCharacterDataComponent>();
    if (!AttackerComp || !AttackerComp->CharacterData)
    {
        return 0.0f;
    }

    // TODO(ai-parity): charge StatusMultiplier omitted — infusion level undecided at score time; estimate uses un-infused (L0) baseline.
    int32 Buildup = FMath::RoundToInt(EstimateBaseStatusBuildup(AttackerComp, Skill));
    if (Buildup <= 0)
    {
        return 0.0f;
    }

    // D-224
    const EItemTier OwnTier = Cast<USpellData>(Skill) ? UInventoryComponent::ResolveSpellTier(Attacker, Cast<USpellData>(Skill))
                                                      : UInventoryComponent::ResolveAbilityTier(Attacker, Skill);
    float TierFactor = TierPowerScaling::GetTierPowerMultiplier(OwnTier);
    if (UActionExecutor *ActionExec = GetActionExecutor())
    {
        TierFactor *= ActionExec->GetTierGapDamageMultiplier(Attacker, MakeSkillAction(Attacker, Target, Skill));
    }
    Buildup = FMath::RoundToInt(Buildup * TierFactor);

    const UCombatTuningData &Tuning = WoRTuning::Get();

    if (HasDangerousDebuff(Target))
    {
        return Tuning.AIStatusScoreRedundant;
    }

    if (WouldTriggerStatusBar(Attacker, Target, static_cast<float>(Buildup)) ||
        IsStatusBarNearTrigger(Target))
    {
        return Tuning.AIStatusScoreTrigger;
    }

    return Tuning.AIStatusScoreContribute;
}

float UAIDecisionManager::ScoreSkill(AActor *Attacker, AActor *Target, USkillDataBase *Skill)
{
    const float Score = EstimateSkillDamage(Attacker, Target, Skill) +
                        EstimateSkillStatusScore(Attacker, Target, Skill) * WoRTuning::Get().AIStatusScoreWeight +
                        ScoreActionEffects(Attacker, Target, Skill);
    return ValueByLanding(Attacker, Skill, Score);
}

int32 UAIDecisionManager::GetSkillActivationDelay(AActor * /*Actor*/, USkillDataBase *Skill) const
{
    return Skill ? Skill->ActivationDelay : 0;  // what UActionExecutor::GetActionActivationDelay reads for a resolved skill
}

float UAIDecisionManager::ValueByLanding(AActor *Actor, USkillDataBase *Skill, float Score) const
{
    const int32 Delay = GetSkillActivationDelay(Actor, Skill);
    return Delay > 0 ? Score / (1.0f + WoRTuning::Get().AIDelayDecay * Delay) : Score;
}

bool UAIDecisionManager::MayArm(AActor *Actor, USkillDataBase *Skill)
{
    if (!Actor || GetSkillActivationDelay(Actor, Skill) <= 0)
    {
        return true;
    }
    const bool bArmed = CurrentCombat && CurrentCombat->HasArmedSkill(Actor);
    const bool bTooHurt = GetHPPercent(Actor) <= WoRTuning::Get().AILastStandHPThreshold;
    if (bArmed || bTooHurt)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s does not arm %s (%s)"), *Actor->GetName(), *GetNameSafe(Skill),
               bArmed ? TEXT("one is armed already") : TEXT("too hurt to wait for it"));
        return false;
    }
    return true;
}

bool UAIDecisionManager::CanAffordSkill(AActor *Actor, USkillDataBase *Skill, int32 InfusionLevel) const
{
    if (!Actor || !Skill)
    {
        return false;
    }

    UActionExecutor *ActionExec = GetActionExecutor();
    if (!ActionExec)
    {
        return true;
    }

    const EInfusionSourceOption Source = InfusionLevel > 0 ? DecideSkillInfusionSource(Actor, Skill) : EInfusionSourceOption::None;
    const int32 Cost = ActionExec->CalculateActionEnergyCost(Actor, MakeSkillAction(Actor, nullptr, Skill, InfusionLevel, Source));
    return GetCurrentEP(Actor) >= Cost;
}

EInfusionSourceOption UAIDecisionManager::DecideSkillInfusionSource(AActor *Attacker, USkillDataBase *Skill) const
{
    if (USpellData *Spell = Cast<USpellData>(Skill))
    {
        return DecideSpellInfusionSource(Attacker, Spell);
    }
    return DecideAbilityInfusionSource(Attacker);
}

int32 UAIDecisionManager::DecideSkillInfusionLevel(AActor *Attacker, AActor *Target, USkillDataBase *Skill) const
{
    if (!Attacker || !Target || !Skill)
    {
        return 0;
    }
    const EInfusionSourceOption Source = DecideSkillInfusionSource(Attacker, Skill);
    return DecideInfusionLevel(Attacker, Target, Skill, Source,
                               [this, Attacker, Target, Skill, Source](int32 Level)
                               { return EstimateSkillDamage(Attacker, Target, Skill, Level, Source); });
}

USkillDataBase *UAIDecisionManager::ChooseBestSkill(AActor *AIActor, AActor *Target, const TArray<USkillDataBase *> &Candidates,
                                                    float &OutBestScore, float &InOutUnaffordableBest, int32 &InOutUnaffordableCost,
                                                    TArray<FAIScoredSkill> *OutScored)
{
    USkillDataBase *Best = nullptr;
    float BestScore = -1.0f;
    for (USkillDataBase *Skill : Candidates)
    {
        if (!Skill || !MayArm(AIActor, Skill))
        {
            continue;
        }
        const float Score = ScoreSkill(AIActor, Target, Skill);
        const bool bEnergyAffordable = CanAffordSkill(AIActor, Skill);
        if (bEnergyAffordable && !CanPayActionsOrHold(AIActor, MakeSkillAction(AIActor, nullptr, Skill).GetActionCost(), Score))
        {
            continue;
        }
        if (bEnergyAffordable)
        {
            if (OutScored)
            {
                OutScored->Add({Skill, Score, false});
            }
            if (Score > BestScore)
            {
                BestScore = Score;
                Best = Skill;
            }
        }
        else if (Score > InOutUnaffordableBest)
        {
            InOutUnaffordableBest = Score;
            if (UActionExecutor *Exec = GetActionExecutor())
            {
                InOutUnaffordableCost = Exec->CalculateActionEnergyCost(AIActor, MakeSkillAction(AIActor, nullptr, Skill));
            }
        }
    }
    OutBestScore = FMath::Max(0.0f, BestScore);
    return Best;
}

USkillDataBase *UAIDecisionManager::RollNearBest(const TArray<FAIScoredSkill> &Scored) const
{
    float Top = 0.0f;
    for (const FAIScoredSkill &Pick : Scored)
    {
        Top = FMath::Max(Top, Pick.Score);
    }
    if (Top <= 0.0f)
    {
        return nullptr;
    }
    const float Floor = Top * (1.0f - AIConstants::NEAR_BEST_SCORE_SHARE);
    TArray<const FAIScoredSkill *> Near;
    float Total = 0.0f;
    for (const FAIScoredSkill &Pick : Scored)
    {
        if (Pick.Skill && Pick.Score >= Floor && !Near.ContainsByPredicate([&Pick](const FAIScoredSkill *Kept) { return Kept->Skill == Pick.Skill; }))
        {
            Near.Add(&Pick);
            Total += Pick.Score;
        }
    }
    if (Near.Num() <= 1)
    {
        return Near.Num() == 1 ? Near[0]->Skill : nullptr;
    }
    float Roll = UBattleRandomSubsystem::FRandRange(this, 0.0f, Total);
    for (const FAIScoredSkill *Pick : Near)
    {
        Roll -= Pick->Score;
        if (Roll <= 0.0f)
        {
            return Pick->Skill;
        }
    }
    return Near.Last()->Skill;
}

void UAIDecisionManager::ApplySkillChoice(AActor *AIActor, UCharacterDataComponent *CharComp, USkillDataBase *Skill, FAction &Action) const
{
    AActor *Target = Action.Targets.Num() > 0 ? Action.Targets[0] : nullptr;
    const FAction Chosen = MakeSkillAction(AIActor, Target, Skill);
    Action.ActionType = Chosen.ActionType;
    Action.SpellData = Chosen.SpellData;
    Action.SpellSource = Chosen.SpellSource;
    Action.SkillData = Chosen.SkillData;
    const bool bIsSpell = Chosen.ActionType == EActionType::Spell;

    int32 Level = DecideSkillInfusionLevel(AIActor, Target, Skill);
    if (Level > 0 && !CanAffordSkill(AIActor, Skill, Level))
    {
        Level = 0;
    }

    if (Level > 0)
    {
        const EInfusionSourceOption Source = DecideSkillInfusionSource(AIActor, Skill);
        if (Source == EInfusionSourceOption::None)
        {
            Level = 0;
        }
        else
        {
            UCharacterData *Data = CharComp ? CharComp->CharacterData : nullptr;
            const USpellData *Spell = Cast<USpellData>(Skill);
            const UAbilityData *Ability = Cast<UAbilityData>(Skill);
            const int32 BaseEP = Spell     ? Spell->CalculateEnergyCost(Data)
                                 : Ability ? Ability->CalculateEnergyCost(Data, /*bIsInfused*/ true)
                                           : Skill->CalculateEnergyCost(Data, /*bIsInfused*/ true);
            Level = ClampInfusionLevelForHP(AIActor, CharComp, BaseEP, bIsSpell, Source, Level, Action);
            if (Level > 0)
            {
                Action.SelectedSource = Source;
            }
        }
    }
    if (bIsSpell)
    {
        Action.SpellInfusionLevel = Level;
    }
    else
    {
        Action.AbilityInfusionLevel = Level;
    }
}

bool UAIDecisionManager::IsOffensiveSpell(const USpellData &Spell)
{
    const bool bAimsAtEnemies = Spell.TargetType == ETargetType::Enemy || Spell.TargetType == ETargetType::Anyone;
    // Q-356c
    return bAimsAtEnemies
           && (Spell.BaseDamage > 0 || SupportSkillRules::GetAuthoredStatusBuildup(&Spell) > 0 || Spell.HasDebuffEffects());
}

bool UAIDecisionManager::IsHealingSpell(const USpellData &Spell)
{
    for (const FSkillEffect &Effect : Spell.GetAllEffects())
    {
        for (const FSkillEffectPayload &P : Effect.Payloads)
        {
            if (SkillEffectClassification::IsHealthRestore(P.EffectType))
            {
                return true;
            }
        }
    }
    return false;
}

bool UAIDecisionManager::IsHealPick(const USpellData &Spell)
{
    return IsHealingSpell(Spell) && !IsOffensiveSpell(Spell);
}

TArray<USkillDataBase *> UAIDecisionManager::GetOffensiveSkills(ULoadoutComponent *Loadout, EAIActionChoice Category)
{
    TArray<USkillDataBase *> Skills;
    if (!Loadout)
    {
        return Skills;
    }
    if (Category == EAIActionChoice::Spell)
    {
        for (USpellData *Spell : GetUsableSpells(Loadout))
        {
            // D-146
            if (Spell && IsOffensiveSpell(*Spell))
            {
                Skills.Add(Spell);
            }
        }
    }
    else if (Category == EAIActionChoice::Ability)
    {
        for (UAbilityData *Ability : Loadout->GetAvailableAbilities())
        {
            Skills.Add(Ability);
        }
    }
    return Skills;
}

int32 UAIDecisionManager::EstimateActionDamage(AActor *Attacker, AActor *Target, const FAction &Action) const
{
    if (!bEstimateMemoActive)
    {
        ++EstimatePreviewCount;
        return ComputeActionDamageEstimate(Attacker, Target, Action);
    }
    const bool bIsSpell = Action.ActionType == EActionType::Spell;
    const FEstimateKey Key(Attacker, Target, bIsSpell ? Action.SpellData : Action.SkillData, static_cast<uint8>(Action.ActionType),
                           bIsSpell ? Action.SpellInfusionLevel : Action.AbilityInfusionLevel,
                           static_cast<uint8>(Action.SelectedSource), static_cast<uint8>(Action.SpellSource));
    if (const int32 *Memo = EstimateMemo.Find(Key))
    {
        ++EstimateMemoHitCount;
        return *Memo;
    }
    ++EstimatePreviewCount;
    return EstimateMemo.Add(Key, ComputeActionDamageEstimate(Attacker, Target, Action));
}

int32 UAIDecisionManager::ComputeActionDamageEstimate(AActor *Attacker, AActor *Target, const FAction &Action) const
{
    const bool bIsSpell = Action.ActionType == EActionType::Spell;
    const USkillDataBase *Skill = bIsSpell ? Action.SpellData : Action.SkillData;
    if (!Attacker || !Target || !Skill)
    {
        return 0;
    }

    UCharacterDataComponent *AttackerComp = Attacker->FindComponentByClass<UCharacterDataComponent>();
    if (!AttackerComp || !AttackerComp->CharacterData)
    {
        return 0;
    }

    UDamageCalculator *DamageCalc = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDamageCalculator>() : nullptr;
    UActionExecutor *ActionExec = GetActionExecutor();

    if (!DamageCalc || !ActionExec)
    {
        return Skill->CalculateDamage(AttackerComp->CharacterData, /*bIsInfused*/ false);
    }

    const FActionStatModifiers ActionMods = ActionExec->ComputeActionStatModifiers(Action, Attacker);
    const FActionDamagePreview Preview = ActionExec->PreviewActionDamage(Attacker, Action, ActionMods);
    // TODO: multi-hit skills — execution splits FinalDamage per hit (DamageSplit) and rounds and floors each hit at MIN_DAMAGE separately; this estimates the whole as one hit.
    const int32 InfusionLevel = bIsSpell ? Action.SpellInfusionLevel : Action.AbilityInfusionLevel;

    FDamageCalculationInput Input;
    Input.BaseDamage = Preview.FinalDamage;
    Input.ActionType = Action.ActionType;
    Input.Element = Preview.Element;
    Input.DealtTypeOverride = UActionExecutor::GetActionDealtTypeOverride(Action, Preview.Element);
    Input.ActionMods = ActionMods;
    Input.bCanCrit = false;
    Input.bWasInfused = InfusionLevel > 0;
    Input.InfusionLevel = InfusionLevel;
    if (!WeaponRequirement::IsUnmetFactor(ActionExec->GetSkillRequirementFactor(Attacker, Skill)))
    {
        Input.StatScaling = Skill->StatScaling;
    }
    Input.IgnoreDefensePercent = Skill->IgnoreDefensePercent;
    const FDamageCalculationResult Result = DamageCalc->CalculateDamage(Attacker, Target, Input);

    USkillEffectManager *CritMgr = GetSkillEffectManager();
    const bool bGuaranteedCrit = CritMgr && CritMgr->HasEffectOfType(Attacker, ESkillEffectType::GuaranteedCrit);
    const float CritChance = bGuaranteedCrit ? 1.0f : DamageCalc->GetCriticalChance(Attacker);
    const float CritMult = DamageCalc->GetCritDamageMultiplier(Attacker);
    return FMath::RoundToInt(Result.FinalDamage * (1.0f + CritChance * (CritMult - 1.0f)));
}

float UAIDecisionManager::EstimateStatusScore(AActor *Attacker, AActor *Target, USpellData *Spell)
{
    // OBSOLETE (B-345): the one skill path.
    return EstimateSkillStatusScore(Attacker, Target, Spell);
}

float UAIDecisionManager::EstimateStatusScore(AActor *Attacker, AActor *Target, UAbilityData *Ability)
{
    // OBSOLETE (B-345): the one skill path.
    return EstimateSkillStatusScore(Attacker, Target, Ability);
}

bool UAIDecisionManager::CanAffordSpell(AActor *Actor, USpellData *Spell, int32 InfusionLevel) const
{
    // OBSOLETE (B-345): the one skill path.
    return CanAffordSkill(Actor, Spell, InfusionLevel);
}

bool UAIDecisionManager::CanAffordAbility(AActor *Actor, UAbilityData *Ability, int32 InfusionLevel) const
{
    // OBSOLETE (B-345): the one skill path.
    return CanAffordSkill(Actor, Ability, InfusionLevel);
}

int32 UAIDecisionManager::CalculateThreatLevel(AActor *Actor)
{
    UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    if (!CharComp || !CharComp->CharacterData)
    {
        return 50;
    }

    UCharacterData *Data = CharComp->CharacterData;
    const UCombatTuningData &Tuning = WoRTuning::Get();
    int32 Threat = 0;

    Threat += FMath::RoundToInt(CharComp->GetEffectiveRawDamage() * Tuning.AIRawDamageThreatMult);

    Threat += FMath::RoundToInt(Data->GetTotalStatusMultiplier() * Tuning.AIStatusMultiplierThreatMult);

    Threat += FMath::RoundToInt(CharComp->GetEffectiveSpellDamage() * Tuning.AISpellPowerThreatMult);

    return Threat;
}

bool UAIDecisionManager::CanKillTarget(AActor *Attacker, AActor *Target, int32 Damage)
{
    int32 TargetHP = GetCurrentHP(Target);
    return Damage >= TargetHP && TargetHP > 0;
}

float UAIDecisionManager::GetHPPercent(AActor *Actor)
{
    int32 Current = GetCurrentHP(Actor);
    int32 Max = GetMaxHP(Actor);

    if (Max <= 0)
        return 1.0f;
    return FMath::Clamp((float)Current / (float)Max, 0.0f, 1.0f);
}

int32 UAIDecisionManager::GetCurrentHP(AActor *Actor)
{
    UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    return CharComp ? CharComp->CurrentHP : 0;
}

int32 UAIDecisionManager::GetMaxHP(AActor *Actor)
{
    UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    if (CharComp)
    {
        return CharComp->MaxHP;
    }
    return 100;
}

FAction UAIDecisionManager::BuildAction_Smart(AActor *AIActor, ULoadoutComponent *Loadout, UCharacterDataComponent *CharComp)
{
    FAction Action;

    if (TrySurvivalBranch(AIActor, Loadout, Action))
    {
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s chose survival action"), *AIActor->GetName());
        return Action;
    }

    if (TryGuardLethalWindUp(AIActor, *CharComp, Action))
    {
        return Action;
    }

    if (TryCleanseBranch(AIActor, Loadout, Action))
    {
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s chose cleanse action"), *AIActor->GetName());
        return Action;
    }

    if (TrySupportBranch(AIActor, Loadout, Action))
    {
        return Action;
    }

    Action = BuildOffensiveAction(AIActor, Loadout, CharComp);
    if (Action.ActionType == EActionType::Defend && !IsDefendWorthAnAction(AIActor, *CharComp))
    {
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s has nothing to strike with and no threat to guard against: ends its turn, %d banked (S-151)"),
               *AIActor->GetName(), CharComp->CurrentActions);
        Action = FAction();
        Action.ActionType = EActionType::EndTurn;
        return Action;
    }

    UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s chose offensive action"), *AIActor->GetName());
    return Action;
}

bool UAIDecisionManager::IsDefendWorthAnAction(AActor *Actor, const UCharacterDataComponent &CharComp)
{
    if (!CurrentCombat)
    {
        return true;
    }
    const bool bHurt = GetHPPercent(Actor) <= WoRTuning::Get().AILastStandHPThreshold;
    const bool bBankFull = CharComp.CurrentActions >= CharComp.GetMaxActions();
    return bHurt || bBankFull || IsFoeWindUpArmed(Actor);
}

bool UAIDecisionManager::IsFoeWindUpArmed(AActor *Actor) const
{
    return CurrentCombat && CurrentCombat->GetLivingEnemies(Actor).ContainsByPredicate(
                                [this](const AActor *Foe) { return CurrentCombat->HasArmedSkill(Foe); });
}

bool UAIDecisionManager::IsLethalWindUpGuardable(AActor *Actor)
{
    if (!CurrentCombat || !Actor)
    {
        return false;
    }
    // shortcut: an estimate, not the fire-time hit (no presses, multi-hit split or stat changes before it lands; PA-35g)
    int32 Incoming = 0;
    for (const FDeferredActivation &Armed : CurrentCombat->GetArmedHitsLandingBeforeNextTurn(Actor))
    {
        Incoming += EstimateActionDamage(Armed.Caster, Actor, Armed.Action);
    }
    const int32 HP = GetCurrentHP(Actor);
    const float GuardedShare = 1.0f - CombatConstants::DEFEND_DAMAGE_TAKEN_DOWN_PERCENT / CombatConstants::STAT_PERCENT_DIVISOR;
    return Incoming >= HP && FMath::RoundToInt(Incoming * GuardedShare) < HP;
}

bool UAIDecisionManager::TryGuardLethalWindUp(AActor *AIActor, const UCharacterDataComponent &CharComp, FAction &OutAction)
{
    const USkillEffectManager *Effects = GetSkillEffectManager();
    const bool bHoldsDefend = Effects && Effects->HasEffectByID(AIActor, CombatConstants::DEFEND_EFFECT_ID);
    if (bHoldsDefend || !ActionPipsRules::CanUseCategory(EWoRActionCategory::Defend, CharComp.GetTurnActionUse()) ||
        !IsLethalWindUpGuardable(AIActor))
    {
        return false;
    }
    OutAction = FAction();
    OutAction.ActionType = EActionType::Defend;
    UE_LOG(LogTemp, Log, TEXT("[AIDecisionManager] %s defends: an armed wind-up at it would kill it, guarded it lives (S-155)"), *AIActor->GetName());
    return true;
}

bool UAIDecisionManager::CanAllyHeal(AActor *Actor)
{
    if (!CurrentCombat)
    {
        return false;
    }
    for (AActor *Ally : CurrentCombat->GetLivingAllies(Actor))
    {
        ULoadoutComponent *AllyLoadout = Ally && Ally != Actor ? Ally->FindComponentByClass<ULoadoutComponent>() : nullptr;
        if (AllyLoadout && FindHealingSpell(AllyLoadout))
        {
            return true;
        }
    }
    return false;
}

bool UAIDecisionManager::TrySurvivalBranch(AActor *AIActor, ULoadoutComponent *Loadout, FAction &OutAction)
{
    if (!AIActor || !Loadout)
    {
        return false;
    }

    UCharacterDataComponent *CharComp = AIActor->FindComponentByClass<UCharacterDataComponent>();
    if (!CharComp || !CharComp->CharacterData)
    {
        return false;
    }

    float HPPercent = static_cast<float>(CharComp->CurrentHP) / CharComp->MaxHP;
    const int32 CurrentEnergy = GetCurrentEP(AIActor);
    const float EnergyPercent = GetEnergyFraction(AIActor);

    EAIDifficulty Difficulty = GetDifficultyFor(AIActor);
    const UCombatTuningData &Tuning = WoRTuning::Get();
    float HealThreshold = (Difficulty == EAIDifficulty::Hard || Difficulty == EAIDifficulty::Expert) ? Tuning.AIHealHPThresholdHard : Tuning.AIHealHPThresholdEasy;

    // S-60 (Q-S60): a boss heals itself at most once per fight; after it, it fights on instead of defending
    const bool bMaySelfHeal = !CurrentCombat || CurrentCombat->CanSelfHeal(AIActor);

    if (HPPercent <= Tuning.AILastStandHPThreshold)
    {
        if (bMaySelfHeal && HPPercent <= HealThreshold)
        {
            USpellData *HealSpell = FindHealingSpell(Loadout);
            if (HealSpell)
            {
                const ESpellSource HealSource = Loadout->ResolveSpellSource(HealSpell);
                FAction HealProbe;
                HealProbe.ActionType = EActionType::Spell;
                HealProbe.SpellData = HealSpell;
                HealProbe.SpellSource = HealSource;
                HealProbe.Targets.Add(AIActor);

                UActionExecutor *ActionExec = GetActionExecutor();
                const int32 HealCost = ActionExec
                                           ? ActionExec->CalculateActionEnergyCost(AIActor, HealProbe)
                                           : HealSpell->CalculateEnergyCost(CharComp->CharacterData);

                if (CurrentEnergy >= HealCost)
                {
                    OutAction.ActionType = EActionType::Spell;
                    OutAction.SpellData = HealSpell;
                    OutAction.Targets.Add(AIActor);
                    OutAction.SpellSource = HealSource;
                    UE_LOG(LogTemp, Verbose, TEXT("[AI Survival] Using healing spell"));
                    return true;
                }
            }

            // D-253, D-252
            bool bFoundHeal = false;
            const FCrystalId HealId = FindHealingItem(Loadout, bFoundHeal);
            if (bFoundHeal)
            {
                OutAction.ActionType = EActionType::Item;
                OutAction.ItemData = HealId;
                OutAction.Targets.Add(AIActor);
                UE_LOG(LogTemp, Verbose, TEXT("[AI Survival] Using healing item (%s)"), *ItemIdentity::GetDisplayName(HealId));
                return true;
            }
        }

        USkillEffectManager *SEM = GetSkillEffectManager();
        const bool bAlreadyWarded = SEM && SEM->HasEffectOfType(AIActor, ESkillEffectType::LastStand);
        if (!bAlreadyWarded)
        {
            bool bFoundDefy = false;
            const FCrystalId DefyId = FindDefyDeathItem(Loadout, bFoundDefy);
            if (bFoundDefy)
            {
                OutAction.ActionType = EActionType::Item;
                OutAction.ItemData = DefyId;
                OutAction.Targets.Add(AIActor);
                UE_LOG(LogTemp, Verbose, TEXT("[AI Survival] Warding self with Last Stand (Sapphire)"));
                return true;
            }
        }

        // S-151: guarding only buys time, so it guards when a heal can come or a telegraphed hit is armed; else it fights on
        if (bMaySelfHeal && HPPercent <= HealThreshold && (CanAllyHeal(AIActor) || IsFoeWindUpArmed(AIActor)))
        {
            OutAction.ActionType = EActionType::Defend;
            UE_LOG(LogTemp, Verbose, TEXT("[AI Survival] No healing or ward available - defending"));
            return true;
        }
    }

    if (GetMaxEP(AIActor) > 0 && EnergyPercent < Tuning.AIEnergyConservationThreshold)
    {
        bool bFoundEnergy = false;
        const FCrystalId EnergyId = FindEnergyItem(Loadout, bFoundEnergy);
        if (bFoundEnergy)
        {
            OutAction.ActionType = EActionType::Item;
            OutAction.ItemData = EnergyId;
            OutAction.Targets.Add(AIActor);
            UE_LOG(LogTemp, Verbose, TEXT("[AI Survival] Using energy item (Citrine)"));
            return true;
        }
    }

    return false;
}

bool UAIDecisionManager::TryCleanseBranch(AActor *AIActor, ULoadoutComponent *Loadout, FAction &OutAction)
{
    if (!AIActor || !Loadout)
    {
        return false;
    }

    if (!HasDangerousDebuff(AIActor))
    {
        return false;
    }

    UCharacterDataComponent *CharComp = AIActor->FindComponentByClass<UCharacterDataComponent>();
    if (!CharComp)
    {
        return false;
    }

    int32 CurrentEnergy = GetCurrentEP(AIActor);

    USpellData *CleanseSpell = FindCleanseSpell(Loadout);
    if (CleanseSpell)
    {
        const ESpellSource CleanseSource = Loadout->ResolveSpellSource(CleanseSpell);
        FAction CleanseProbe;
        CleanseProbe.ActionType = EActionType::Spell;
        CleanseProbe.SpellData = CleanseSpell;
        CleanseProbe.SpellSource = CleanseSource;
        CleanseProbe.Targets.Add(AIActor);

        UActionExecutor *ActionExec = GetActionExecutor();
        const int32 Cost = ActionExec
                               ? ActionExec->CalculateActionEnergyCost(AIActor, CleanseProbe)
                               : CleanseSpell->CalculateEnergyCost(CharComp->CharacterData);
        if (CurrentEnergy >= Cost)
        {
            OutAction.ActionType = EActionType::Spell;
            OutAction.SpellData = CleanseSpell;
            OutAction.Targets.Add(AIActor);
            OutAction.SpellSource = CleanseSource;
            UE_LOG(LogTemp, Verbose, TEXT("[AI Cleanse] Using cleanse spell"));
            return true;
        }
    }

    bool bFoundCleanse = false;
    const FCrystalId CleanseId = FindCleanseItem(Loadout, bFoundCleanse);
    if (bFoundCleanse)
    {
        OutAction.ActionType = EActionType::Item;
        OutAction.ItemData = CleanseId;
        OutAction.Targets.Add(AIActor);
        UE_LOG(LogTemp, Verbose, TEXT("[AI Cleanse] Using cleanse item (Iolite)"));
        return true;
    }

    return false;
}

FCrystalId UAIDecisionManager::FindHealingItem(ULoadoutComponent *Loadout, bool &bOutFound)
{
    bOutFound = false;
    if (!Loadout)
    {
        return FCrystalId{};
    }

    for (const FItemLoadoutSlot &Slot : Loadout->GetUsableItems())
    {
        if (Slot.IsEmpty())
        {
            continue;
        }
        // D-252
        if (ItemIdentity::GetItemEffectType(Slot.CrystalId) == EItemEffectType::RestoreHealth)
        {
            bOutFound = true;
            return Slot.CrystalId;
        }
    }

    return FCrystalId{};
}

FCrystalId UAIDecisionManager::FindDefyDeathItem(ULoadoutComponent *Loadout, bool &bOutFound)
{
    bOutFound = false;
    if (!Loadout)
    {
        return FCrystalId{};
    }

    for (const FItemLoadoutSlot &Slot : Loadout->GetUsableItems())
    {
        if (Slot.IsEmpty())
        {
            continue;
        }
        if (ItemIdentity::GetItemEffectType(Slot.CrystalId) == EItemEffectType::DefyDeath)
        {
            bOutFound = true;
            return Slot.CrystalId;
        }
    }

    return FCrystalId{};
}

FCrystalId UAIDecisionManager::FindCleanseItem(ULoadoutComponent *Loadout, bool &bOutFound)
{
    bOutFound = false;
    if (!Loadout)
    {
        return FCrystalId{};
    }

    for (const FItemLoadoutSlot &Slot : Loadout->GetUsableItems())
    {
        if (Slot.IsEmpty())
        {
            continue;
        }
        if (ItemIdentity::GetItemEffectType(Slot.CrystalId) == EItemEffectType::Cleanse)
        {
            bOutFound = true;
            return Slot.CrystalId;
        }
    }

    return FCrystalId{};
}

FCrystalId UAIDecisionManager::FindEnergyItem(ULoadoutComponent *Loadout, bool &bOutFound)
{
    bOutFound = false;
    if (!Loadout)
    {
        return FCrystalId{};
    }

    for (const FItemLoadoutSlot &Slot : Loadout->GetUsableItems())
    {
        if (Slot.IsEmpty())
        {
            continue;
        }
        if (ItemIdentity::GetItemEffectType(Slot.CrystalId) == EItemEffectType::EnergyRestore)
        {
            bOutFound = true;
            return Slot.CrystalId;
        }
    }

    return FCrystalId{};
}

FAction UAIDecisionManager::BuildOffensiveAction(AActor *AIActor, ULoadoutComponent *Loadout, UCharacterDataComponent *CharComp)
{
    FAction Action;

    if (!CurrentCombat)
    {
        Action.ActionType = EActionType::Defend;
        return Action;
    }

    TArray<AActor *> Enemies = CurrentCombat->GetLivingEnemies(AIActor);
    if (Enemies.Num() == 0)
    {
        Action.ActionType = EActionType::Defend;
        return Action;
    }

    AActor *BestTarget = SelectBestTarget(AIActor, Enemies);
    if (!BestTarget)
    {
        Action.ActionType = EActionType::Defend;
        return Action;
    }

    Action.Targets.Add(BestTarget);

    TArray<EAIActionChoice> AvailableActions;
    TMap<EAIActionChoice, int32> ActionScores;

    TArray<USkillDataBase *> AllAttacks = Loadout->GetAllWeaponAttacks();
    if (AllAttacks.Num() > 0)
    {
        AvailableActions.Add(EAIActionChoice::Attack);
    }

    if (GetUsableSpells(Loadout).Num() > 0)
    {
        AvailableActions.Add(EAIActionChoice::Spell);
    }

    if (Loadout->GetAvailableAbilities().Num() > 0)
    {
        AvailableActions.Add(EAIActionChoice::Ability);
    }

    if (AvailableActions.Num() == 0)
    {
        Action.ActionType = EActionType::Defend;
        return Action;
    }

    float UnaffordableBest = 0.0f;
    int32 UnaffordableBestCost = 0;
    const UCombatTuningData &Tuning = WoRTuning::Get();

    // D-136
    TMap<EAIActionChoice, USkillDataBase *> ChosenSkills;
    TArray<FAIScoredSkill> Scored;  // S-108: every affordable pick, for the near-best roll
    for (EAIActionChoice ActionType : AvailableActions)
    {
        int32 Score = 0;

        switch (ActionType)
        {
        case EAIActionChoice::Attack:
        {
            for (USkillDataBase *Attack : AllAttacks)
            {
                UAbilityData *AttackAbility = Cast<UAbilityData>(Attack);
                // S-107b: a weapon attack can cost EP too; one it cannot pay for is neither scored nor rolled
                if (AttackAbility && MayArm(AIActor, AttackAbility) && CanAffordSkill(AIActor, AttackAbility))
                {
                    const int32 AttackDamage = FMath::RoundToInt(
                        ValueByLanding(AIActor, AttackAbility, static_cast<float>(EstimateSkillDamage(AIActor, BestTarget, AttackAbility))));
                    if (CanPayActionsOrHold(AIActor, MakeSkillAction(AIActor, nullptr, AttackAbility).GetActionCost(),
                                            static_cast<float>(AttackDamage)))
                    {
                        Score = FMath::Max(Score, AttackDamage);
                        Scored.Add({AttackAbility, static_cast<float>(AttackDamage), true});
                    }
                }
            }
            break;
        }
        case EAIActionChoice::Spell:
        case EAIActionChoice::Ability:
        {
            float SkillScore = 0.0f;
            ChosenSkills.Add(ActionType, ChooseBestSkill(AIActor, BestTarget, GetOffensiveSkills(Loadout, ActionType),
                                                         SkillScore, UnaffordableBest, UnaffordableBestCost, &Scored));
            Score = FMath::RoundToInt(SkillScore);
            break;
        }
        default:
            break;
        }

        ActionScores.Add(ActionType, Score);
    }

    EAIActionChoice BestActionType = EAIActionChoice::Defend;
    int32 BestScore = -1;

    for (const auto &Pair : ActionScores)
    {
        if (Pair.Value > BestScore)
        {
            BestScore = Pair.Value;
            BestActionType = Pair.Key;
        }
    }

    // Q-170f
    if (CurrentCombat && GetDifficultyFor(AIActor) != EAIDifficulty::Easy)
    {
        bool bFoundEmerald = false;
        const FCrystalId EmeraldId = FindBonusTurnItem(Loadout, bFoundEmerald);
        FAction Emerald;
        if (bFoundEmerald && TryActionPipsEmerald(AIActor, EmeraldId, BestTarget, static_cast<float>(BestScore), Emerald))
        {
            return Emerald;
        }
    }

    Action.ActionType = (BestActionType == EAIActionChoice::Spell)    ? EActionType::Spell
                        : (BestActionType == EAIActionChoice::Defend) ? EActionType::Defend
                                                                      : EActionType::Ability;

    switch (BestActionType)
    {
    case EAIActionChoice::Attack:
    {
        USkillDataBase *BestAttack = nullptr;
        float BestAttackScore = -1.0f;
        for (const FAIScoredSkill &Pick : Scored)
        {
            if (Pick.bWeaponAttack && Pick.Score > BestAttackScore)
            {
                BestAttackScore = Pick.Score;
                BestAttack = Pick.Skill;
            }
        }

        Action.SkillData = BestAttack;
        if (!BestAttack && CurrentCombat)
        {
            Action.ActionType = EActionType::Defend;
        }
        break;
    }
    case EAIActionChoice::Spell:
    case EAIActionChoice::Ability:
    {
        USkillDataBase *BestSkill = ChosenSkills.FindRef(BestActionType);
        if (!BestSkill)
        {
            Action.ActionType = EActionType::Defend;
            break;
        }
        ApplySkillChoice(AIActor, CharComp, BestSkill, Action);
        break;
    }
    default:
        Action.ActionType = EActionType::Defend;
        break;
    }

    // S-108 (Q-S108): a weighted roll among the near-best picks, so one skill is not used every turn
    const USkillDataBase *Picked = Action.ActionType == EActionType::Spell ? Action.SpellData : Action.SkillData;
    USkillDataBase *Rolled = Action.ActionType != EActionType::Defend ? RollNearBest(Scored) : nullptr;
    if (Rolled && Rolled != Picked)
    {
        const FAIScoredSkill *RolledPick = Scored.FindByPredicate([Rolled](const FAIScoredSkill &Pick) { return Pick.Skill == Rolled; });
        FAction Rerolled;
        Rerolled.Targets = Action.Targets;
        if (RolledPick && RolledPick->bWeaponAttack)
        {
            Rerolled.ActionType = EActionType::Ability;
            Rerolled.SkillData = Rolled;
        }
        else
        {
            ApplySkillChoice(AIActor, CharComp, Rolled, Rerolled);
        }
        UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s rolls %s over %s (near-best)"), *AIActor->GetName(), *Rolled->GetName(),
               *GetNameSafe(Picked));
        Action = Rerolled;
    }

    PickNotes.bScored = Action.ActionType != EActionType::Defend;
    PickNotes.Score = static_cast<float>(BestScore);
    return Action;
}

void UAIDecisionManager::ResetActedThisTurn()
{
    LastActedActor.Reset();
    LastActedTurn = INDEX_NONE;
}

bool UAIDecisionManager::CanPayActionsOrHold(AActor *Actor, int32 ActionCost, float Score)
{
    if (!CurrentCombat)
    {
        return true;
    }
    const UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    if (!CharComp)
    {
        return true;
    }
    if (!ActionPipsRules::CanUseCategory(EWoRActionCategory::Skill, CharComp->GetTurnActionUse()))
    {
        return false;  // D-282
    }
    if (ActionPipsRules::CanAfford(ActionCost, CharComp->CurrentActions))
    {
        return true;
    }
    if (!ActionPipsRules::IsCostAboveMax(ActionCost, CharComp->GetMaxActions()) && Score > PickNotes.HeldScore)
    {
        PickNotes.HeldScore = Score;
        PickNotes.HeldActionCost = ActionCost;
    }
    return false;
}

FAISpendOrBankDecision UAIDecisionManager::DecideSpendOrBank(AActor *Actor, const FAction &Pick) const
{
    const UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    FAISpendOrBankInput In;
    In.CurrentActions = CharComp ? CharComp->CurrentActions : 0;
    In.MaxActions = CharComp ? CharComp->GetMaxActions() : 0;
    In.PickActionCost = Pick.GetActionCost();
    In.PickScore = PickNotes.Score;
    In.bPickIsScored = PickNotes.bScored;
    // OBSOLETE (B-645, D-282): Defend no longer ends the turn, so bPickEndsTurn stays false; Defend spends as a pick by need.
    In.HeldActionCost = PickNotes.HeldActionCost;
    In.HeldScore = PickNotes.HeldScore;
    In.bEasy = GetDifficultyFor(Actor) == EAIDifficulty::Easy;
    In.bActedThisTurn = CurrentCombat && LastActedActor.Get() == Actor && LastActedTurn == CurrentCombat->GetCurrentTurnNumber();
    if (In.bEasy && In.bActedThisTurn)
    {
        In.EasyRoll = UBattleRandomSubsystem::FRand(this);
    }
    return AIActionPips::DecideSpendOrBank(In);
}

float UAIDecisionManager::GetActionWorth(AActor *Unit, AActor *Victim)
{
    return Unit && Victim ? static_cast<float>(EstimateBestDamage(Unit, Victim)) : 0.0f;
}

float UAIDecisionManager::ScoreActionEffects(AActor *Attacker, AActor *Target, USkillDataBase *Skill)
{
    if (!Attacker || !Target || !Skill || !CurrentCombat)
    {
        return 0.0f;
    }

    float Worth = 0.0f;
    for (const FSkillEffect &Effect : Skill->GetAllEffects())
    {
        for (const FSkillEffectPayload &Payload : Effect.Payloads)
        {
            if (!SkillEffectClassification::CountsWholeActions(Payload.EffectType))
            {
                continue;
            }
            const bool bOnOwnSide = Payload.Target == ETargetType::Self || Payload.Target == ETargetType::Ally;
            const bool bGain = Payload.EffectType == ESkillEffectType::GainActions || Payload.EffectType == ESkillEffectType::MaxActionsBuff;
            const bool bMaxChange = !SkillEffectClassification::IsActionChange(Payload.EffectType);
            const float UnitWorth = bOnOwnSide ? GetActionWorth(Attacker, Target) : GetActionWorth(Target, Attacker);
            Worth += AIActionPips::ActionChangeWorth(Payload.Value, UnitWorth, bOnOwnSide, bGain, bMaxChange);
        }
    }

    // Q-170e
    const UStatusBuildupManager *BuildupManager = WoRFight::Get<UStatusBuildupManager>(this);
    const FBreakRow *Break = BuildupManager ? BreakTable::For(BuildupManager->GetPendingTrigger(Target)) : nullptr;
    const int32 BreakActionsLost = Break ? Break->ActionsLostNow + Break->ActionsLostNextTurn : 0;
    if (BreakActionsLost > 0 && EstimateSkillStatusScore(Attacker, Target, Skill) >= WoRTuning::Get().AIStatusScoreTrigger)
    {
        Worth += AIActionPips::ActionChangeWorth(BreakActionsLost, GetActionWorth(Target, Attacker), /*bOnOwnSide=*/false,
                                                 /*bGain=*/false, /*bMaxChange=*/false);
    }
    return Worth;
}

bool UAIDecisionManager::TryActionPipsEmerald(AActor *AIActor, const FCrystalId &EmeraldId, AActor *BestTarget, float BestScore,
                                              FAction &OutEmerald)
{
    const UCharacterDataComponent *Own = AIActor ? AIActor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    const UCharacterDataComponent *Foe = BestTarget ? BestTarget->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    if (!Own || !Foe || !ActionPipsRules::CanAfford(ActionPipsRules::ClampActionCost(CrystalEffectTable::GetActionCost(EmeraldId)), Own->CurrentActions))
    {
        return false;
    }

    const float OnFoe = GetActionWorth(BestTarget, AIActor) * Foe->GetActionRegain() *
                        CrystalEffectTable::GetEmeraldBonusTurnCount(EmeraldId);

    float OnSelf = 0.0f;
    const int32 TierIndex = TierHelpers::GetTierValue(EmeraldId.Tier);
    if (TierIndex >= 0 && TierIndex < static_cast<int32>(UE_ARRAY_COUNT(AugmentStoneConstants::EMERALD_ALLY_ACTIONS_GAINED)))
    {
        const int32 Delay = AugmentStoneConstants::EMERALD_ALLY_GAIN_DELAY_TURNS[TierIndex];
        const float DelayDiscount = 1.0f / (1.0f + WoRTuning::Get().AIDelayDecay * Delay);
        OnSelf = AIActionPips::ActionChangeWorth(AugmentStoneConstants::EMERALD_ALLY_ACTIONS_GAINED[TierIndex],
                                                 GetActionWorth(AIActor, BestTarget), /*bOnOwnSide=*/true, /*bGain=*/true,
                                                 /*bMaxChange=*/false) *
                 DelayDiscount;
    }

    const bool bOnFoe = OnFoe >= OnSelf;
    const float Worth = bOnFoe ? OnFoe : OnSelf;
    if (Worth <= BestScore)
    {
        return false;
    }
    OutEmerald = FAction();
    OutEmerald.ActionType = EActionType::Item;
    OutEmerald.ItemData = EmeraldId;
    OutEmerald.Targets.Add(bOnFoe ? BestTarget : AIActor);
    PickNotes.bScored = true;
    PickNotes.Score = Worth;
    UE_LOG(LogTemp, Verbose, TEXT("[AIDecisionManager] %s: Emerald on %s (worth %.0f, best pick %.0f)"), *AIActor->GetName(),
           bOnFoe ? *BestTarget->GetName() : TEXT("itself"), Worth, BestScore);
    return true;
}

bool UAIDecisionManager::HasDangerousDebuff(AActor *Actor)
{
    if (!Actor)
    {
        return false;
    }

    USkillEffectManager *StatusManager = GetSkillEffectManager();
    if (!StatusManager)
    {
        return false;
    }

    // D-015, D-014
    if (StatusManager->HasCleansableEffectOfType(Actor, ESkillEffectType::Stun))
    {
        return true;
    }
    if (!StatusManager->HasCleansableEffectOfType(Actor, ESkillEffectType::DOT))
    {
        return false;
    }
    for (const FActiveSkillEffect &Effect : StatusManager->GetHeldEffects(Actor))
    {
        if (Effect.IsDOT() && Effect.IsCleansable() &&
            StatusManager->PreviewDotTickDamage(Actor, Effect) +
                    StatusManager->PreviewDotTickDamage(Actor, Effect, /*bAfterAbsorbers=*/false) * FMath::Max(0, Effect.RemainingTurns - 1) >=
                GetCurrentHP(Actor))
        {
            return true;
        }
    }

    return false;
}

FCrystalId UAIDecisionManager::FindBonusTurnItem(ULoadoutComponent *Loadout, bool &bOutFound)
{
    bOutFound = false;
    if (!Loadout)
    {
        return FCrystalId{};
    }

    for (const FItemLoadoutSlot &Slot : Loadout->GetUsableItems())
    {
        if (Slot.IsEmpty())
        {
            continue;
        }
        if (ItemIdentity::GetItemEffectType(Slot.CrystalId) == EItemEffectType::GrantBonusTurn)
        {
            bOutFound = true;
            return Slot.CrystalId;
        }
    }

    return FCrystalId{};
}

float UAIDecisionManager::GetLethalDoTPerTick(AActor *Target)
{
    if (!Target)
    {
        return 0.0f;
    }

    USkillEffectManager *StatusManager = GetSkillEffectManager();
    if (!StatusManager)
    {
        return 0.0f;
    }

    const int32 TargetHP = GetCurrentHP(Target);
    if (TargetHP <= 0 || !StatusManager->HasActiveDOT(Target))
    {
        return 0.0f;
    }

    float BestPerTick = 0.0f;
    for (const FActiveSkillEffect &Effect : StatusManager->GetHeldEffects(Target))
    {
        if (Effect.EffectType != ESkillEffectType::DOT)
        {
            continue;
        }
        const float Tick = static_cast<float>(StatusManager->PreviewDotTickDamage(Target, Effect));
        if (Tick >= static_cast<float>(TargetHP) && Tick > BestPerTick)
        {
            BestPerTick = Tick;
        }
    }

    return BestPerTick;
}

int32 UAIDecisionManager::GetRescueExposureTurns(AActor *AIActor, AActor *Target) const
{
    if (!AIActor || !Target || !CurrentCombat)
    {
        return 0;
    }

    UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(this);
    if (!TurnMgr)
    {
        return 0;
    }

    const TArray<AActor *> Enemies = CurrentCombat->GetLivingEnemies(AIActor);
    const TSet<AActor *> EnemySet(Enemies);

    int32 Exposure = 0;
    for (const FPreviewTurnEntry &Entry : TurnMgr->PreviewTurnOrder(AIConstants::EMERALD_EXPOSURE_LOOKAHEAD))
    {
        if (Entry.Actor == Target)
        {
            break;
        }
        if (Entry.Actor && Entry.Actor != Target && EnemySet.Contains(Entry.Actor))
        {
            ++Exposure;
        }
    }

    return Exposure;
}

USpellData *UAIDecisionManager::FindHealingSpell(ULoadoutComponent *Loadout)
{
    if (!Loadout)
    {
        return nullptr;
    }

    TArray<USpellData *> Spells = GetUsableSpells(Loadout);
    for (USpellData *Spell : Spells)
    {
        // D-146
        if (Spell && IsHealPick(*Spell))
        {
            return Spell;
        }
    }

    return nullptr;
}

bool UAIDecisionManager::TrySupportBranch(AActor *AIActor, ULoadoutComponent *Loadout, FAction &OutAction)
{
    if (!AIActor || !Loadout || !CurrentCombat)
    {
        return false;
    }

    // S-108 (Q-S108): the most-hurt ally first, as healer enemies do in Final Fantasy and Persona
    USpellData *Heal = nullptr;
    for (USpellData *Spell : GetUsableSpells(Loadout))
    {
        const bool bReachesAllies = Spell && (Spell->TargetType == ETargetType::Ally || Spell->TargetType == ETargetType::Anyone);
        if (bReachesAllies && IsHealPick(*Spell) && CanAffordSkill(AIActor, Spell))
        {
            Heal = Spell;
            break;
        }
    }
    AActor *Hurt = Heal ? FindMostHurtAlly(AIActor, AIConstants::ALLY_HEAL_HP_THRESHOLD) : nullptr;
    if (Hurt && CanPayActionsOrHold(AIActor, MakeSkillAction(AIActor, nullptr, Heal).GetActionCost(), 0.0f))
    {
        OutAction = MakeSkillAction(AIActor, Hurt, Heal);
        UE_LOG(LogTemp, Log, TEXT("[AIDecisionManager] %s heals %s (%.0f%% HP) with %s%s"), *AIActor->GetName(), *Hurt->GetName(),
               GetHPPercent(Hurt) * 100.0f, *Heal->GetName(),
               Heal->TargetCount == ETargetCount::All ? TEXT(", which reaches every ally (S-149c)") : TEXT(""));
        return true;
    }

    // S-108: then a buff an ally lacks; one it already holds is not cast again. S-142: none while resting after its last buff
    if (IsBuffResting(AIActor))
    {
        return false;
    }
    TArray<USkillDataBase *> Buffs;
    for (USpellData *Spell : GetUsableSpells(Loadout))
    {
        Buffs.Add(Spell);
    }
    for (UAbilityData *Ability : Loadout->GetAvailableAbilities())
    {
        Buffs.Add(Ability);
    }
    const TArray<AActor *> Allies = CurrentCombat->GetLivingAllies(AIActor);
    const TArray<AActor *> OnlySelf = {AIActor};
    for (USkillDataBase *Buff : Buffs)
    {
        if (!Buff || !IsAllyBuffSkill(*Buff) || !CanAffordSkill(AIActor, Buff) ||
            !CanPayActionsOrHold(AIActor, MakeSkillAction(AIActor, nullptr, Buff).GetActionCost(), 0.0f))
        {
            continue;
        }
        AActor *BestAlly = nullptr;
        int32 BestThreat = -1;
        // S-107b: a self-target buff (the Warden's Rally) has one candidate, the caster
        for (AActor *Ally : Buff->TargetType == ETargetType::Self ? OnlySelf : Allies)
        {
            const int32 Threat = Ally && !AllyHasBuff(Ally, *Buff) ? CalculateThreatLevel(Ally) : -1;
            if (Threat > BestThreat)
            {
                BestThreat = Threat;
                BestAlly = Ally;
            }
        }
        if (BestAlly)
        {
            OutAction = MakeSkillAction(AIActor, BestAlly, Buff);
            UE_LOG(LogTemp, Log, TEXT("[AIDecisionManager] %s buffs %s with %s"), *AIActor->GetName(), *BestAlly->GetName(), *Buff->GetName());
            return true;
        }
    }
    return false;
}

AActor *UAIDecisionManager::FindMostHurtAlly(AActor *AIActor, float HPThreshold)
{
    AActor *MostHurt = nullptr;
    float Lowest = HPThreshold;
    for (AActor *Ally : CurrentCombat ? CurrentCombat->GetLivingAllies(AIActor) : TArray<AActor *>())
    {
        const float HP = GetHPPercent(Ally);
        if (Ally && HP <= Lowest && (!MostHurt || HP < Lowest))
        {
            Lowest = HP;
            MostHurt = Ally;
        }
    }
    return MostHurt;
}

bool UAIDecisionManager::IsAllyBuffSkill(const USkillDataBase &Skill)
{
    if ((Skill.TargetType != ETargetType::Ally && Skill.TargetType != ETargetType::Self) || Skill.BaseDamage > 0)
    {
        return false;
    }
    bool bBuffs = false;
    for (const FSkillEffect &Effect : Skill.GetAllEffects())
    {
        for (const FSkillEffectPayload &Payload : Effect.Payloads)
        {
            if (SkillEffectClassification::IsHealthRestore(Payload.EffectType))
            {
                return false;
            }
            bBuffs |= SkillEffectClassification::IsBuff(Payload.EffectType, Payload.GetClassifyingMagnitude());
        }
    }
    return bBuffs;
}

bool UAIDecisionManager::AllyHasBuff(AActor *Ally, const USkillDataBase &Buff) const
{
    const USkillEffectManager *EffectManager = GetSkillEffectManager();
    if (!EffectManager || !Ally)
    {
        return false;
    }
    bool bChecked = false;
    for (const FSkillEffect &Effect : Buff.GetAllEffects())
    {
        for (const FSkillEffectPayload &Payload : Effect.Payloads)
        {
            if (!SkillEffectClassification::IsBuff(Payload.EffectType, Payload.GetClassifyingMagnitude()))
            {
                continue;
            }
            bChecked = true;
            const bool bHeld = EffectManager->GetEffectsByType(Ally, Payload.EffectType).ContainsByPredicate(
                [](const FActiveSkillEffect &Active)
                { return !Active.bPermanent && Active.RemainingTurns > AIConstants::ALLY_BUFF_REFRESH_TURNS_LEFT; });
            if (!bHeld)
            {
                return false;
            }
        }
    }
    return bChecked;
}

USpellData *UAIDecisionManager::FindCleanseSpell(ULoadoutComponent *Loadout)
{
    if (!Loadout)
    {
        return nullptr;
    }

    TArray<USpellData *> Spells = GetUsableSpells(Loadout);
    for (USpellData *Spell : Spells)
    {
        if (!Spell)
        {
            continue;
        }

        for (const FSkillEffect &Effect : Spell->GetAllEffects())
        {
            for (const FSkillEffectPayload &P : Effect.Payloads)
            {
                if (P.EffectType == ESkillEffectType::CleanseSelf)
                {
                    return Spell;
                }
            }
        }
    }

    return nullptr;
}

bool UAIDecisionManager::IsStatusBarNearTrigger(AActor *Target, float Threshold) const
{
    if (!Target)
    {
        return false;
    }

    UStatusBuildupManager *BuildupManager = WoRFight::Get<UStatusBuildupManager>(this);
    if (!BuildupManager)
    {
        return false;
    }

    float BarPercent = BuildupManager->GetStatusBarPercent(Target);

    return BarPercent >= Threshold;
}

bool UAIDecisionManager::IsStatusBarNearTrigger(AActor *Target) const
{
    return IsStatusBarNearTrigger(Target, WoRTuning::Get().AIStatusBarNearTrigger);
}

bool UAIDecisionManager::WouldTriggerStatusBar(AActor *Attacker, AActor *Target, float BuildupAmount) const
{
    if (!Attacker || !Target)
    {
        return false;
    }

    UStatusBuildupManager *BuildupManager = WoRFight::Get<UStatusBuildupManager>(this);
    if (!BuildupManager)
    {
        return false;
    }

    float RemainingBuildup = BuildupManager->GetBuildupToTrigger(Target);

    // TODO (vulnerability awareness): BuildupAmount here is the RAW attacker-side buildup — the target's resistance shave is NOT applied.
    return BuildupAmount >= RemainingBuildup;
}

bool UAIDecisionManager::IsValuableStatus(ESkillEffectType StatusType, AActor *Target) const
{
    // D-014
    if (StatusType == ESkillEffectType::Stun)
    {
        return true;
    }

    USkillEffectManager *StatusManager = WoRFight::Get<USkillEffectManager>(this);
    if (!StatusManager)
    {
        return true;
    }

    if (StatusType == ESkillEffectType::DOT)
    {
        return !StatusManager->HasActiveDOT(Target);
    }

    int32 DebuffCount = StatusManager->GetDebuffCount(Target);
    return DebuffCount < 3;
}

int32 UAIDecisionManager::DecideSpellInfusionLevel(AActor *Attacker, AActor *Target, USpellData *Spell) const
{
    // OBSOLETE (B-345): the one skill path.
    return DecideSkillInfusionLevel(Attacker, Target, Spell);
}

int32 UAIDecisionManager::DecideAbilityInfusionLevel(AActor *Attacker, AActor *Target, UAbilityData *Ability) const
{
    // OBSOLETE (B-345): the one skill path.
    return DecideSkillInfusionLevel(Attacker, Target, Ability);
}

int32 UAIDecisionManager::DecideInfusionLevel(AActor *Attacker, AActor *Target, const USkillDataBase *Skill,
                                              EInfusionSourceOption Source, TFunctionRef<int32(int32)> EstimateDamageAtLevel) const
{
    UCharacterDataComponent *AttackerComp = Attacker->FindComponentByClass<UCharacterDataComponent>();
    UCharacterDataComponent *TargetComp = Target->FindComponentByClass<UCharacterDataComponent>();
    if (!AttackerComp || !TargetComp || !AttackerComp->CharacterData)
    {
        return 0;
    }

    const EAIDifficulty Difficulty = GetDifficultyFor(Attacker);
    if (Difficulty == EAIDifficulty::Easy)
    {
        return 0;
    }

    const float EnergyPercent = GetEnergyFraction(Attacker);
    const UCombatTuningData &Tuning = WoRTuning::Get();

    const int32 L0Damage = EstimateDamageAtLevel(0);
    const int32 L2Damage = EstimateDamageAtLevel(2);
    const int32 TargetHP = TargetComp->CurrentHP;

    // Don't waste energy
    if (L0Damage >= TargetHP)
    {
        return 0;
    }

    if (L2Damage >= TargetHP && EnergyPercent > Tuning.AIEnergyConservationThreshold)
    {
        return 2;
    }

    UStatusBuildupManager *BuildupManager = WoRFight::Get<UStatusBuildupManager>(this);
    if (BuildupManager && Difficulty >= EAIDifficulty::Medium)
    {
        const float BaseBuildup = EstimateBaseStatusBuildup(AttackerComp, Skill);
        UActionExecutor *StatusExec = GetActionExecutor();
        const float L1StatusMult = StatusExec
                                       ? StatusExec->GetChargeStatusMultiplier(1, StatusExec->ResolveInfusionMode(Source, Attacker), AttackerComp)
                                       : 1.0f;
        const float L1Buildup = BaseBuildup * L1StatusMult;

        const bool bL1WouldTrigger = WouldTriggerStatusBar(Attacker, Target, L1Buildup);
        const bool bL0WouldTrigger = WouldTriggerStatusBar(Attacker, Target, BaseBuildup);

        ESkillEffectType PendingTrigger = BuildupManager->GetPendingTrigger(Target);
        if (PendingTrigger == ESkillEffectType::None)
        {
            PendingTrigger = ESkillEffectType::DOT;
        }

        if (bL1WouldTrigger && !bL0WouldTrigger && IsValuableStatus(PendingTrigger, Target))
        {
            return 1;
        }

        if (Difficulty >= EAIDifficulty::Hard &&
            IsStatusBarNearTrigger(Target) &&
            EnergyPercent > Tuning.AIEnergyAbundantThreshold &&
            IsValuableStatus(PendingTrigger, Target))
        {
            return 1;
        }
    }

    return 0;
}

float UAIDecisionManager::GetEnergyFraction(AActor *Actor) const
{
    const int32 MaxEnergy = GetMaxEP(Actor);
    return MaxEnergy > 0 ? static_cast<float>(GetCurrentEP(Actor)) / MaxEnergy : 0.0f;
}

EInfusionSourceOption UAIDecisionManager::DecideSpellInfusionSource(AActor *Attacker, USpellData *Spell) const
{
    UActionExecutor *ActionExec = GetActionExecutor();
    if (!ActionExec)
    {
        return EInfusionSourceOption::None;
    }

    // Q-163
    const TArray<EInfusionSourceOption> Available = ActionExec->GetAvailableInfusionSources(Attacker);
    TArray<EInfusionSourceOption> Allowed = ActionExec->GetAllowedInfusionSourcesForSpell(Attacker, Spell);
    Allowed.RemoveAll([&Available](EInfusionSourceOption Source) { return !Available.Contains(Source); });
    if (Allowed.Num() == 0)
    {
        return EInfusionSourceOption::None;
    }

    return Allowed.Contains(EInfusionSourceOption::Evolution)
               ? EInfusionSourceOption::Evolution
               : Allowed[0];
}

EInfusionSourceOption UAIDecisionManager::DecideAbilityInfusionSource(AActor *Attacker) const
{
    UActionExecutor *ActionExec = GetActionExecutor();
    if (!ActionExec)
    {
        return EInfusionSourceOption::Raw;
    }

    const TArray<EInfusionSourceOption> Available = ActionExec->GetAvailableInfusionSources(Attacker);

    UCharacterDataComponent *Comp = Attacker ? Attacker->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    const UCharacterData *Data = Comp ? Comp->CharacterData : nullptr;

    if (Data && Data->IsCaster() && Available.Contains(EInfusionSourceOption::Innate))
    {
        return EInfusionSourceOption::Innate;
    }

    if (Data && Data->IsResonator() && Available.Contains(EInfusionSourceOption::ActiveRing))
    {
        return EInfusionSourceOption::ActiveRing;
    }

    for (const EInfusionSourceOption Crystal : {EInfusionSourceOption::PrimaryRing,
                                                EInfusionSourceOption::WeaponCrystal,
                                                EInfusionSourceOption::Evolution})
    {
        if (Available.Contains(Crystal))
        {
            return Crystal;
        }
    }

    return EInfusionSourceOption::Raw;
}

int32 UAIDecisionManager::ClampInfusionLevelForHP(AActor *Attacker, UCharacterDataComponent *Comp, int32 BaseEnergyCost,
                                                  bool bIsSpell, EInfusionSourceOption Source, int32 Level,
                                                  const FAction &Action) const
{
    if (Level <= 0)
    {
        return Level;
    }

    UActionExecutor *ActionExec = GetActionExecutor();
    if (!ActionExec || !Comp)
    {
        return Level;
    }

    // D-174
    FAction Infused = Action;
    Infused.SelectedSource = Source;
    Infused.SpellInfusionLevel = Level;
    Infused.AbilityInfusionLevel = Level;
    const int32 HPSources = ActionExec->CountHPPayingInfusionSources(Attacker, Infused);
    if (HPSources <= 0)
    {
        return Level;
    }

    // D-126
    const EItemTier OwnTier = bIsSpell
                                  ? UInventoryComponent::ResolveSpellTier(Attacker, Action.SpellData)
                                  : UInventoryComponent::ResolveAbilityTier(Attacker, Action.SkillData);
    const float PowerMult = TierPowerScaling::GetTierPowerMultiplier(OwnTier);
    const float TierGapCostMult = ActionExec->GetTierGapCostMultiplier(Attacker, Action);
    const float IceMult = UActionExecutor::GetIceInfusionCostMultiplier(Infused, ActionExec->GetActionHitElement(Attacker, Infused));
    // D-126
    while (InfusionConstants::LevelPaysHP(Level))
    {
        const int32 PreEffEP = FMath::RoundToInt(
            BaseEnergyCost * ActionExec->ComputeInfusionCostMultiplier(Level, bIsSpell, Comp) * IceMult * PowerMult * TierGapCostMult);
        if (UInfusionCostHelper::WouldKill(Attacker, PreEffEP * HPSources))
        {
            Level--;
        }
        else
        {
            break;
        }
    }
    return Level;
}

int32 UAIDecisionManager::GetCurrentEP(AActor *Actor) const
{
    if (!Actor)
    {
        return 0;
    }

    UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    if (!CharComp)
    {
        return 0;
    }

    // D-038
    if (USkillEffectManager *StatusManager = WoRFight::Get<USkillEffectManager>(this))
    {
        return StatusManager->GetSpendableEP(Actor);
    }
    return CharComp->CurrentEP;
}

int32 UAIDecisionManager::GetMaxEP(AActor *Actor) const
{
    if (!Actor)
    {
        return 1;
    }

    UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    if (CharComp)
    {
        return CharComp->MaxEP;
    }

    return 1;
}

UCharacterData *UAIDecisionManager::GetCharacterData(AActor *Actor) const
{
    if (!Actor)
    {
        return nullptr;
    }

    UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    if (CharComp)
    {
        return CharComp->CharacterData;
    }

    return nullptr;
}
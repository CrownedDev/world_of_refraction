
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "Player/TurnStateComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SupportSkillRules.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Save/SaveSubsystem.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Combat/TurnManager.h"
#include "Character/CharacterData.h"
#include "Loadout/Entries/FItemLoadoutSlot.h"
#include "Loadout/FCombatLoadout.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/CombatPlayerController.h"
#include "Player/RunStateComponent.h"
#include "Combat/Actions/ActionStructs.h"
#include "Combat/Actions/CombatPickRequest.h"
#include "WoRAuthority.h"
#include "Infusion/InfusionVFXComponent.h"
#include "Infusion/InfusionConstants.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Engine/GameInstance.h"
#include "Misc/ScopeExit.h"
#include "WoRGameNames.h"
#include "Character/PlayerBuild.h"
#include "Combat/Actions/ActionPipsText.h"
#include "UI/WoRIconTable.h"
#include "UI/Combat/CombatHUD.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
    int32 TeamOf(const UTurnStateComponent *TurnState, UTurnManager *TM, AActor *Actor)
    {
        return TurnState ? TurnState->GetActorTeam(Actor) : (TM ? TM->GetActorTeam(Actor) : INDEX_NONE);
    }

    TArray<AActor *> MembersOf(const UTurnStateComponent *TurnState, UTurnManager *TM, int32 Team)
    {
        return TurnState ? TurnState->GetTeamMembers(Team) : (TM ? TM->GetTeamMembers(Team) : TArray<AActor *>());
    }

    constexpr int32 MOVE_ROW_BACK_INDEX = 0;
    constexpr int32 MOVE_ROW_FORWARD_INDEX = 1;
    constexpr int32 POSITION_OPEN_INDEX = INDEX_NONE;
    constexpr ECombatRow POSITION_PICKER_ROWS[] = {ECombatRow::Front, ECombatRow::Middle, ECombatRow::Back};

    bool ResolveImmuneFlag(UObject *ActionData, AActor *Actor)
    {
        bool bEquipmentImmune = false;
        if (Actor)
        {
            if (ULoadoutComponent *LC = Actor->FindComponentByClass<ULoadoutComponent>())
            {
                if (UWeaponData *Weapon = LC->GetActiveWeapon())
                {
                    if (Weapon->bImmuneToInfusion) bEquipmentImmune = true;
                }
                if (URingData *Ring = LC->GetActiveRing())
                {
                    if (Ring->bImmuneToInfusion) bEquipmentImmune = true;
                }
            }
        }

        // D-275
        if (const USkillDataBase *Skill = Cast<USkillDataBase>(ActionData))
        {
            return bEquipmentImmune || Skill->bImmuneToInfusion || SupportSkillRules::IsWeaponBuffOrDebuff(Skill);
        }

        return bEquipmentImmune;
    }
}

void UCombatCommandMenuSubsystem::Initialize(FSubsystemCollectionBase &Collection)
{
    Super::Initialize(Collection);
    UE_LOG(LogTemp, Log, TEXT("[CombatCommandMenu] Initialized"));
}

void UCombatCommandMenuSubsystem::Deinitialize()
{
    ClearCombatOrchestrator();
    CurrentActor.Reset();
    Super::Deinitialize();
    UE_LOG(LogTemp, Log, TEXT("[CombatCommandMenu] Deinitialized"));
}

void UCombatCommandMenuSubsystem::SetCombatOrchestrator(ACombatOrchestrator *Orchestrator)
{
    ClearCombatOrchestrator();

    if (!Orchestrator)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandMenu] SetCombatOrchestrator called with null"));
        return;
    }

    CurrentOrchestrator = Orchestrator;

    Orchestrator->OnActionRequested.AddDynamic(this, &UCombatCommandMenuSubsystem::HandlePlayerActionRequested);
    Orchestrator->OnActionExecuted.AddDynamic(this, &UCombatCommandMenuSubsystem::HandleActionExecuted);

    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Combat orchestrator set"));
}

void UCombatCommandMenuSubsystem::ClearCombatOrchestrator()
{
    if (ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get())
    {
        Orchestrator->OnActionRequested.RemoveDynamic(this, &UCombatCommandMenuSubsystem::HandlePlayerActionRequested);
        Orchestrator->OnActionExecuted.RemoveDynamic(this, &UCombatCommandMenuSubsystem::HandleActionExecuted);
    }

    CurrentOrchestrator.Reset();

    if (bIsOpen)
    {
        Close();
    }

    ActiveSubmenuType = EPieMenuCategory::None;
    PendingActionCategory = EPieMenuCategory::None;
    PendingActionID.Empty();
    PendingActionData.Reset();
    PendingActionDataIndex = -1;
    PendingInfusionLevel = 0;
    PendingTargetType = ETargetType::Enemy;
    PendingTargetCount = ETargetCount::Single;
    ResolvedTargetType = PendingTargetType;
    ResolvedTargetCount = PendingTargetCount;
    DepthBeforeTargetSelection = ECombatMenuDepth::Main;
    CurrentCapabilities = FCombatCapabilities();
    LastAttackTargets.Reset();
    StickyInfusions.Reset();
    bStickyInfusionDropped = false;

    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Combat orchestrator cleared"));
}

void UCombatCommandMenuSubsystem::HandlePlayerActionRequested(AActor *Actor)
{
    if (!Actor)
    {
        return;
    }

    ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get();
    if (!Orchestrator)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandMenu] HandlePlayerActionRequested - no orchestrator"));
        return;
    }

    const URunStateComponent *Run = URunStateComponent::Find(this);
    const UWorld *World = GetWorld();
    const bool bOnRoster = Run && Run->FindRosterEntry(Actor);
    const bool bCommandedHere = bOnRoster && World && Run->IsCommandedBy(Actor, World->GetFirstPlayerController());
    if (!CommandMenuRules::OpensHere(Orchestrator->IsActorAIControlled(Actor), bOnRoster, bCommandedHere))
    {
        UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] %s is not commanded here - no menu on this machine"), *Actor->GetName());
        return;
    }

    OpenForActor(Actor);
}

void UCombatCommandMenuSubsystem::HandleActionExecuted(AActor *Actor, const FActionResult &Result)
{
    if (bIsOpen)
    {
        Close();
    }
}

void UCombatCommandMenuSubsystem::OpenForActor(AActor *Actor)
{
    ON_SCOPE_EXIT { BroadcastMenuDepthIfChanged(); RefreshTargetHighlight(); };
    if (!Actor)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandMenu] OpenForActor: null actor"));
        return;
    }

    CurrentActor = Actor;

    ULoadoutComponent *LC = GetLoadoutComponent();
    if (!LC)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandMenu] OpenForActor: no LoadoutComponent on %s"),
               *Actor->GetName());
        return;
    }

    UCharacterDataComponent *CDC = Actor->FindComponentByClass<UCharacterDataComponent>();
    if (!CDC || !CDC->CharacterData)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandMenu] OpenForActor: no CharacterData on %s"),
               *Actor->GetName());
        return;
    }

    RebuildCapabilities();

    BindBDAbsorptionDelegate();

    CurrentDepth = ECombatMenuDepth::Main;
    bIsOpen = true;

    TArray<FPieMenuButtonData> Buttons = BuildMainMenuButtons();
    OnCommandMenuReady.Broadcast(Buttons);

    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Opened for %s — %d buttons"),
           *Actor->GetName(), Buttons.Num());
}

void UCombatCommandMenuSubsystem::HandleSelection(const FPieMenuButtonData &ButtonData)
{
    NoteTurnActivity();
    ON_SCOPE_EXIT { BroadcastMenuDepthIfChanged(); RefreshTargetHighlight(); };
    // D-083
    if (!bIsOpen || !ButtonData.bEnabled)
    {
        return;
    }

    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Selected: %s (ID: %s)"),
           *ButtonData.DisplayName.ToString(),
           *ButtonData.ButtonID);

    switch (ButtonData.Category)
    {
    case EPieMenuCategory::Attack:
    {
        USkillDataBase *Attack = Cast<USkillDataBase>(ButtonData.DataReference);
        if (!Attack)
        {
            if (ULoadoutComponent *LC = GetLoadoutComponent())
            {
                Attack = LC->GetCurrentAttack();
            }
        }
        const ETargetType TT = Attack ? Attack->TargetType : ETargetType::Enemy;
        const ETargetCount TC = Attack ? Attack->TargetCount : ETargetCount::Single;
        OpenTargetSelection(EPieMenuCategory::Attack, ButtonData, TT, TC);
        break;
    }

    case EPieMenuCategory::Ability:
    {
        UAbilityData *Ability = Cast<UAbilityData>(ButtonData.DataReference);
        ETargetType TT = Ability ? Ability->TargetType : ETargetType::Enemy;
        ETargetCount TC = Ability ? Ability->TargetCount : ETargetCount::Single;
        OpenTargetSelection(EPieMenuCategory::Ability, ButtonData, TT, TC);
        break;
    }

    case EPieMenuCategory::Spell:
    {
        USpellData *Spell = Cast<USpellData>(ButtonData.DataReference);
        ETargetType TT = Spell ? Spell->TargetType : ETargetType::Enemy;
        ETargetCount TC = Spell ? Spell->TargetCount : ETargetCount::Single;
        OpenTargetSelection(EPieMenuCategory::Spell, ButtonData, TT, TC);
        break;
    }

    case EPieMenuCategory::Item:
    {
        UEvolutionItemData *Item = Cast<UEvolutionItemData>(ButtonData.DataReference);
        ETargetType TT = Item ? Item->GetItemTargetType() : ETargetType::Anyone;
        if (BuildActionFromButton(ButtonData).ItemData.Type == ECrystalType::ActionStone)
        {
            TT = ETargetType::Self;  // D-282
        }
        OpenTargetSelection(EPieMenuCategory::Item, ButtonData, TT, ETargetCount::Single);
        break;
    }

    case EPieMenuCategory::Target:
    {
        if (ButtonData.Targets.Num() > 0)
        {
            ConfirmActionWithTargets(ButtonData.Targets);
        }
        else
        {
            AActor *Selected = Cast<AActor>(ButtonData.DataReference);
            ConfirmActionWithTarget(Selected);
        }
        break;
    }

    case EPieMenuCategory::TargetCategory:
    {
        ResolvedTargetType = static_cast<ETargetType>(ButtonData.DataIndex);
        ResolvedTargetCount = ETargetCount::Single;
        const TArray<AActor *> Targets = ResolveTargets(ResolvedTargetType);
        CurrentDepth = ECombatMenuDepth::TargetSelection;
        OnCommandMenuReady.Broadcast(BuildTargetButtons(Targets));
        break;
    }

    case EPieMenuCategory::Skills:
        OpenSkills();
        break;

    case EPieMenuCategory::Abilities:
        OpenAbilitySubmenu();
        break;

    case EPieMenuCategory::Items:
        OpenItemsSubmenu();
        break;

    case EPieMenuCategory::ResonateWeapon:
        OpenSpellSubmenu(EPieMenuCategory::ResonateWeapon);
        break;

    case EPieMenuCategory::Refractions:
    case EPieMenuCategory::Breakthrough:
    case EPieMenuCategory::ResonateRing:
        OpenSpellSubmenu(ButtonData.Category);
        break;

    case EPieMenuCategory::School:
    {
        const int32 Tab = GetSpellTabs().IndexOfByPredicate([&ButtonData](const FPieMenuButtonData &Each) { return Each.ButtonID == ButtonData.ButtonID; });
        ActiveTab = FMath::Max(Tab, 0);
        OpenSpellTab(ButtonData);
        break;
    }

    case EPieMenuCategory::Flee:
        // D-091
        SubmitConfirmedAction(ButtonData);
        break;

    case EPieMenuCategory::HandToAI:
    {
        // D-026
        AActor *Member = CurrentActor.Get();
        ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get();
        if (SendFreeCommandToServer(ECombatFreeCommand::HandToAI))
        {
            Close();
            break;
        }
        Close();
        if (Orchestrator)
        {
            Orchestrator->SwitchMemberControl(Member);
        }
        break;
    }

    case EPieMenuCategory::MoveRow:
        // D-263, D-096
        if (ButtonData.DataIndex == POSITION_OPEN_INDEX)
        {
            OpenPositionPicker();
        }
        else
        {
            ExecuteMoveToRow(CombatRowHelpers::GetRowFromIndex(ButtonData.DataIndex));
        }
        break;

    case EPieMenuCategory::Defend:
        SubmitConfirmedAction(ButtonData);
        break;

    case EPieMenuCategory::EndTurn:
        SubmitConfirmedAction(ButtonData);
        break;

    case EPieMenuCategory::SwitchWeapon:
        ExecuteSwitchWeapon();
        break;

    case EPieMenuCategory::ChangeRing:
        ExecuteSwitchRing();
        break;

    case EPieMenuCategory::CycleSource:
    {
        if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent())
        {
            // ED-51
            constexpr int32 NEXT_ELEMENT = 1;
            const TArray<TArray<int32>> Groups = GetInfusionElementGroups();
            const int32 Next = CommandMenuRules::CycleIndex(FindInfusionElementGroup(Groups, VFX->GetCurrentSourceIndex()), NEXT_ELEMENT, Groups.Num());
            if (Groups.IsValidIndex(Next))
            {
                VFX->SetSourceIndex(Groups[Next][0]);
            }
            else
            {
                VFX->CycleToNextSource();
            }
            if (PendingInfusionLevel > 0)
            {
                VFX->ActivateCurrentSource();
            }
        }
        if (CurrentDepth == ECombatMenuDepth::TargetSelection)
        {
            OnCommandMenuReady.Broadcast(RebuildCurrentPicker());
        }
        break;
    }

    case EPieMenuCategory::CycleLevel:
    {
        if (GetInfusionVFXComponent())
        {
            SetPendingInfusionLevel((PendingInfusionLevel + 1) % (InfusionConstants::MAX_INFUSION_LEVEL + 1));
        }
        if (CurrentDepth == ECombatMenuDepth::TargetSelection)
        {
            OnCommandMenuReady.Broadcast(RebuildCurrentPicker());
        }
        break;
    }

    // D-268
    case EPieMenuCategory::TargetPanelWeapon:
        if (OpenTargetPanelLine == ETargetPanelLine::Weapon)
        {
            ExecuteSwitchWeapon();
            break;
        }
        OpenTargetPanelLine = ETargetPanelLine::Weapon;
        OnCommandMenuReady.Broadcast(RebuildCurrentPicker());
        break;

    case EPieMenuCategory::TargetPanelInfusion:
        OpenTargetPanelLine = OpenTargetPanelLine == ETargetPanelLine::Infusion ? ETargetPanelLine::None : ETargetPanelLine::Infusion;
        OnCommandMenuReady.Broadcast(RebuildCurrentPicker());
        break;

    case EPieMenuCategory::Back:
        HandleBack();
        break;

    default:
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandMenu] Unhandled category: %d"),
               static_cast<int32>(ButtonData.Category));
        break;
    }
}

void UCombatCommandMenuSubsystem::HandleBack()
{
    NoteTurnActivity();
    ON_SCOPE_EXIT { BroadcastMenuDepthIfChanged(); RefreshTargetHighlight(); };
    if (!bIsOpen)
    {
        return;
    }

    switch (CurrentDepth)
    {
    case ECombatMenuDepth::TargetSelection:
        if (OpenTargetPanelLine != ETargetPanelLine::None)
        {
            // D-268
            OpenTargetPanelLine = ETargetPanelLine::None;
            OnCommandMenuReady.Broadcast(RebuildCurrentPicker());
        }
        else if (ResolvedTargetType != PendingTargetType && !UCombatHUD::WantsNewHUD())
        {
            ResolvedTargetType = PendingTargetType;
            CurrentDepth = ECombatMenuDepth::TargetCategory;
            OnCommandMenuReady.Broadcast(BuildTargetCategoryButtons());
        }
        else
        {
            ExitTargetSelectionToActionMenu();
        }
        break;

    case ECombatMenuDepth::TargetCategory:
        ExitTargetSelectionToActionMenu();
        break;

    case ECombatMenuDepth::Submenu:
    {
        if (ActiveSubmenuType == EPieMenuCategory::School)
        {
            ActiveSubmenuType = ActiveSubmenuSource;  // S-70: the schools are tabs now, so Back leaves the kind
        }
        const TArray<FPieMenuButtonData> Kinds = BuildSkillKindButtons();
        const EPieMenuCategory Open = ActiveSubmenuType;
        if (Kinds.Num() > 1 &&
            Kinds.ContainsByPredicate([Open](const FPieMenuButtonData &Kind) { return Kind.Category == Open; }))
        {
            OpenSkillKinds();
            break;
        }
        CurrentDepth = ECombatMenuDepth::Main;
        ActiveSubmenuSource = EPieMenuCategory::None;
        ActiveSubmenuType = EPieMenuCategory::None;
        OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
        break;
    }

    case ECombatMenuDepth::Main:
        Close();
        break;

    default:
        break;
    }
}

void UCombatCommandMenuSubsystem::Close()
{
    bIsOpen = false;
    CurrentDepth = ECombatMenuDepth::Closed;
    ActiveSubmenuSource = EPieMenuCategory::None;
    RefreshTargetHighlight();
    UnbindBDAbsorptionDelegate();
    CurrentActor.Reset();
    OnCommandMenuClosed.Broadcast();

    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Closed"));
}

void UCombatCommandMenuSubsystem::BroadcastMenuDepthIfChanged()
{
    if (!bIsOpen)
    {
        return;
    }
    const int32 Depth = CommandMenuRules::CameraDepthFor(CurrentDepth, DepthBeforeTargetSelection);
    if (Depth == BroadcastMenuDepth)
    {
        return;
    }
    BroadcastMenuDepth = Depth;
    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Menu depth %d for %s"), Depth, *GetNameSafe(CurrentActor.Get()));
    OnMenuDepthChanged.Broadcast(CurrentActor.Get(), Depth);
}

bool UCombatCommandMenuSubsystem::IsSingleTargetPickerOpen() const
{
    return bIsOpen && CurrentDepth == ECombatMenuDepth::TargetSelection && ResolvedTargetType != ETargetType::Self &&
           ResolvedTargetCount != ETargetCount::All;
}

int32 UCombatCommandMenuSubsystem::IndexOfHighlightTarget(const AActor *Target) const
{
    return Target ? HighlightTargets.IndexOfByPredicate([Target](const TWeakObjectPtr<AActor> &Entry) { return Entry.Get() == Target; })
                  : INDEX_NONE;
}

CommandMenuRules::ERestoreNeed CommandMenuRules::GetRestoreNeed(const UObject *Skill)
{
    const USkillDataBase *AsSkill = Cast<USkillDataBase>(Skill);
    bool bRestoresEP = false;
    for (const FSkillEffect &Effect : AsSkill ? AsSkill->GetAllEffects() : TArray<FSkillEffect>())
    {
        for (const FSkillEffectPayload &Payload : Effect.Payloads)
        {
            if (SkillEffectClassification::IsHealthRestore(Payload.EffectType))
            {
                return ERestoreNeed::Health;
            }
            bRestoresEP |= SkillEffectClassification::IsEnergyRestore(Payload.EffectType);
        }
    }
    return bRestoresEP ? ERestoreNeed::Energy : ERestoreNeed::None;
}

CommandMenuRules::ERestoreNeed CommandMenuRules::GetRestoreNeed(EItemEffectType ItemEffect)
{
    switch (ItemEffect)
    {
    case EItemEffectType::RestoreHealth:
        return ERestoreNeed::Health;
    case EItemEffectType::EnergyRestore:
        return ERestoreNeed::Energy;
    default:
        return ERestoreNeed::None;
    }
}

AActor *CommandMenuRules::PickMostInNeed(ERestoreNeed Need, const TArray<TWeakObjectPtr<AActor>> &Targets)
{
    if (Need == ERestoreNeed::None)
    {
        return nullptr;
    }
    const bool bHeals = Need == ERestoreNeed::Health;
    AActor *MostInNeed = nullptr;
    float LowestShare = TNumericLimits<float>::Max();
    for (const TWeakObjectPtr<AActor> &Target : Targets)
    {
        const UCharacterDataComponent *Stats = Target.IsValid() ? Target->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        if (!Stats)
        {
            continue;
        }
        const float Share = bHeals ? static_cast<float>(Stats->CurrentHP) / FMath::Max(1, Stats->MaxHP)
                                   : static_cast<float>(Stats->CurrentEP) / FMath::Max(1, Stats->MaxEP);
        if (Share < LowestShare)
        {
            LowestShare = Share;
            MostInNeed = Target.Get();
        }
    }
    return MostInNeed;
}

void CommandMenuRules::SortLeftToRight(TArray<TWeakObjectPtr<AActor>> &Targets, const FVector &ViewRight)
{
    const auto Side = [&ViewRight](const TWeakObjectPtr<AActor> &Target) { return Target.IsValid() ? FVector::DotProduct(Target->GetActorLocation(), ViewRight) : 0.0; };
    Targets.StableSort([&Side](const TWeakObjectPtr<AActor> &A, const TWeakObjectPtr<AActor> &B) { return Side(A) < Side(B); });
}

void UCombatCommandMenuSubsystem::RefreshTargetHighlight()
{
    HighlightTargets.Reset();
    if (IsSingleTargetPickerOpen())
    {
        for (AActor *Target : ResolveTargets(ResolvedTargetType))
        {
            HighlightTargets.Add(Target);
        }
    }
    // S-149: team order put A / D's first step on a fighter across the screen; step them as the player's view shows them
    if (const APlayerController *Viewer = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
    {
        FVector ViewAt;
        FRotator ViewRotation;
        Viewer->GetPlayerViewPoint(ViewAt, ViewRotation);
        CommandMenuRules::SortLeftToRight(HighlightTargets, FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Y));
    }
    AActor *Keep = HighlightedTarget.Get();
    if (!Keep || IndexOfHighlightTarget(Keep) == INDEX_NONE)
    {
        // D-266
        AActor *Last = PendingActionCategory == EPieMenuCategory::Attack ? GetLastAttackTarget(CurrentActor.Get()) : nullptr;
        AActor *InNeed = ResolvedTargetType != ETargetType::Enemy ? CommandMenuRules::PickMostInNeed(PendingRestoreNeed, HighlightTargets) : nullptr;
        Keep = IndexOfHighlightTarget(Last) != INDEX_NONE ? Last : InNeed ? InNeed : (HighlightTargets.IsEmpty() ? nullptr : HighlightTargets[0].Get());
    }
    SetHighlightedTarget(Keep);
}

bool UCombatCommandMenuSubsystem::ConfirmHighlightedTarget()
{
    if (bIsOpen && CurrentDepth == ECombatMenuDepth::TargetSelection && !IsSingleTargetPickerOpen())
    {
        // S-130: a group pick (Self / All) has one confirm row, the same as clicking it
        const TArray<FPieMenuButtonData> GroupRows = RebuildCurrentPicker();
        const FPieMenuButtonData *GroupRow = GroupRows.FindByPredicate([](const FPieMenuButtonData &Candidate)
                                                                       { return Candidate.Category == EPieMenuCategory::Target && !Candidate.Targets.IsEmpty() && Candidate.bEnabled; });
        if (!GroupRow)
        {
            return false;
        }
        const FPieMenuButtonData Pressed = *GroupRow;
        HandleSelection(Pressed);
        return true;
    }
    const AActor *Highlighted = IsSingleTargetPickerOpen() ? HighlightedTarget.Get() : nullptr;
    if (!Highlighted)
    {
        return false;
    }
    const TArray<FPieMenuButtonData> Rows = RebuildCurrentPicker();
    const FPieMenuButtonData *Row = Rows.FindByPredicate([Highlighted](const FPieMenuButtonData &Candidate)
                                                         { return Candidate.Category == EPieMenuCategory::Target && Candidate.DataReference == Highlighted &&
                                                                  Candidate.Targets.IsEmpty() && Candidate.bEnabled; });
    if (!Row)
    {
        return false;
    }
    const FPieMenuButtonData Pressed = *Row;
    HandleSelection(Pressed);
    return true;
}

bool UCombatCommandMenuSubsystem::CanFlipTargetSide() const
{
    return IsSingleTargetPickerOpen() && PendingTargetType == ETargetType::Anyone && PendingTargetCount != ETargetCount::All &&
           UCombatHUD::WantsNewHUD();
}

bool UCombatCommandMenuSubsystem::FlipTargetSide()
{
    if (!CanFlipTargetSide())
    {
        return false;
    }
    NoteTurnActivity();
    const bool bOnEnemies = ResolvedTargetType == ETargetType::Enemy;
    const ETargetType Other = bOnEnemies ? ETargetType::Ally : ETargetType::Enemy;
    const ETargetType Flipped = CommandMenuRules::FlippedAnyoneSide(ResolvedTargetType, !ResolveTargets(Other).IsEmpty());
    if (Flipped == ResolvedTargetType)
    {
        return false;
    }
    ResolvedTargetType = Flipped;
    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Target side flipped to %s for %s"), bOnEnemies ? TEXT("allies") : TEXT("enemies"),
           *GetNameSafe(CurrentActor.Get()));
    OnCommandMenuReady.Broadcast(RebuildCurrentPicker());
    RefreshTargetHighlight();
    return true;
}

AActor *UCombatCommandMenuSubsystem::GetLastAttackTarget(const AActor *Fighter) const
{
    const TWeakObjectPtr<AActor> *Last = Fighter ? LastAttackTargets.Find(Fighter) : nullptr;
    return Last ? Last->Get() : nullptr;
}

int32 UCombatCommandMenuSubsystem::GetStickyInfusionLevel(const AActor *Fighter) const
{
    const FStickyInfusion *Sticky = Fighter ? StickyInfusions.Find(Fighter) : nullptr;
    return Sticky ? Sticky->Level : 0;
}

void UCombatCommandMenuSubsystem::ApplyStickyInfusion(UInfusionVFXComponent &VFX)
{
    const FStickyInfusion *Sticky = CurrentActor.IsValid() ? StickyInfusions.Find(CurrentActor.Get()) : nullptr;
    if (!Sticky || !CanInfusePendingAction() || VFX.IsImmuneToInfusion())
    {
        return;
    }
    const TArray<EInfusionSourceOption> &Sources = VFX.GetCachedSources();
    for (int32 Index = 0; Sticky->bHasSource && Index < Sources.Num(); ++Index)
    {
        if (Sources[Index] == Sticky->Source && VFX.IsSourceIce(Index) == Sticky->bIce)
        {
            VFX.SetSourceIndex(Index);
            break;
        }
    }
    SetPendingInfusionLevel(Sticky->Level);

    const UActionExecutor *Exec = WoRFight::Get<UActionExecutor>(this);
    const UCharacterDataComponent *CDC = CurrentActor->FindComponentByClass<UCharacterDataComponent>();
    FPieMenuButtonData Pending;
    Pending.Category = EPieMenuCategory::Target;
    if (Exec && CDC && Exec->PreviewActionCost(CurrentActor.Get(), BuildActionFromButton(Pending)).EP > Exec->GetSpendableEP(CurrentActor.Get()))
    {
        SetPendingInfusionLevel(0);
        bStickyInfusionDropped = true;
        UE_LOG(LogTemp, Log, TEXT("[CombatCommandMenu] %s: infusion Lv %d off for %s, not enough EP (B-613)"),
               *CurrentActor->GetName(), Sticky->Level, *PendingActionID);
    }
}

void UCombatCommandMenuSubsystem::RememberStickyInfusion()
{
    const UInfusionVFXComponent *VFX = GetInfusionVFXComponent();
    if (!VFX || !CurrentActor.IsValid() || !CanInfusePendingAction() || VFX->IsImmuneToInfusion())
    {
        return;
    }
    if (PendingInfusionLevel <= 0)
    {
        if (!bStickyInfusionDropped)
        {
            StickyInfusions.Remove(CurrentActor.Get());
        }
        return;
    }
    FStickyInfusion &Sticky = StickyInfusions.FindOrAdd(CurrentActor.Get());
    Sticky.Level = PendingInfusionLevel;
    const TArray<EInfusionSourceOption> &Sources = VFX->GetCachedSources();
    const int32 Index = VFX->GetCurrentSourceIndex();
    if (CanChooseInfusionElement() && Sources.IsValidIndex(Index))
    {
        Sticky.bHasSource = true;
        Sticky.Source = Sources[Index];
        Sticky.bIce = VFX->IsSourceIce(Index);
    }
}

void UCombatCommandMenuSubsystem::SetHighlightedTarget(AActor *Target)
{
    if (HighlightedTarget.Get() == Target)
    {
        return;
    }
    HighlightedTarget = Target;
    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Highlighted target %s (%d to pick from) for %s"), *GetNameSafe(Target),
           HighlightTargets.Num(), *GetNameSafe(CurrentActor.Get()));
    OnTargetHighlighted.Broadcast(CurrentActor.Get(), Target, HighlightTargets.Num());
}

void UCombatCommandMenuSubsystem::HighlightTarget(AActor *Target)
{
    if (Target && IsSingleTargetPickerOpen() && IndexOfHighlightTarget(Target) != INDEX_NONE)
    {
        SetHighlightedTarget(Target);
    }
}

void UCombatCommandMenuSubsystem::CycleHighlightedTarget(int32 Direction)
{
    NoteTurnActivity();
    if (!IsSingleTargetPickerOpen())
    {
        return;
    }
    int32 Index = IndexOfHighlightTarget(HighlightedTarget.Get());
    for (int32 Step = 0; Step < HighlightTargets.Num(); ++Step)
    {
        Index = CommandMenuRules::CycleIndex(Index, Direction, HighlightTargets.Num());
        if (Index == INDEX_NONE)
        {
            return;
        }
        if (AActor *Next = HighlightTargets[Index].Get(); IsValid(Next))
        {
            SetHighlightedTarget(Next);
            return;
        }
    }
}

void UCombatCommandMenuSubsystem::RebuildCapabilities()
{
    ULoadoutComponent *LC = GetLoadoutComponent();
    UCharacterDataComponent *CDC =
        CurrentActor.IsValid() ? CurrentActor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    if (!LC || !CDC || !CDC->CharacterData)
    {
        return;
    }

    const FLinearColor RefractionColor = CDC->IsBrokenDarkness()
        ? ElementColors::BrokenDarkness
        : GetElementColor(static_cast<int32>(CDC->GetDisplayElement()));

    CurrentCapabilities = FCombatCapabilities::BuildFrom(
        LC,
        CDC->CharacterData->CharacterClass,
        RefractionColor,
        [this](int32 ElementIndex)
        { return GetElementColor(ElementIndex); });
}

void UCombatCommandMenuSubsystem::RebroadcastCurrentView()
{
    switch (CurrentDepth)
    {
    case ECombatMenuDepth::Main:
        OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
        break;

    case ECombatMenuDepth::Submenu:
        BroadcastCurrentSubmenu();
        break;

    default:
        break;
    }
}

void UCombatCommandMenuSubsystem::BindBDAbsorptionDelegate()
{
    UnbindBDAbsorptionDelegate();

    AActor *Actor = CurrentActor.Get();
    if (!Actor)
    {
        return;
    }

    if (UBrokenDarknessManager *BDManager = Actor->FindComponentByClass<UBrokenDarknessManager>())
    {
        BDManager->OnAlignmentChanged.AddDynamic(this, &UCombatCommandMenuSubsystem::HandleBDAlignmentChanged);
        BoundBDManager = BDManager;
    }
}

void UCombatCommandMenuSubsystem::UnbindBDAbsorptionDelegate()
{
    if (UBrokenDarknessManager *BDManager = BoundBDManager.Get())
    {
        BDManager->OnAlignmentChanged.RemoveDynamic(this, &UCombatCommandMenuSubsystem::HandleBDAlignmentChanged);
    }
    BoundBDManager.Reset();
}

void UCombatCommandMenuSubsystem::HandleBDAlignmentChanged(AActor *Actor, ESpellElement OldElement, ESpellElement NewElement)
{
    if (!bIsOpen || Actor != CurrentActor.Get())
    {
        return;
    }

    RebuildCapabilities();
    RebroadcastCurrentView();
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildMainMenuButtons() const
{
    TArray<FPieMenuButtonData> Buttons;

    if (IsCurrentActorStunned())
    {
        // D-001
        if (CurrentCapabilities.bCanAttack)
            Buttons.Add(CreateAttackButton());
        Buttons.Add(CreateDefendButton());
        return Buttons;
    }

    // D-258, D-260
    FPieMenuButtonData Attack = CreateAttackButton();
    if (!CurrentCapabilities.bCanAttack)
    {
        // S-85: armed with a weapon that has no attack of its own yet (test bows and guns, D-247)
        const FText Reason = CurrentCapabilities.ActiveWeaponName.IsEmpty()
                                 ? NSLOCTEXT("CombatCommandMenu", "NoAttack", "No weapon to attack with.")
                                 : NSLOCTEXT("CombatCommandMenu", "WeaponNoAttack", "This weapon has no attack yet.");
        Attack = FPieMenuButtonData::MakeDisabledButton(Attack.ButtonID, Attack.DisplayName, Reason, EPieMenuCategory::Attack);
    }
    Buttons.Add(Attack);

    const FText SkillsName = NSLOCTEXT("CombatCommandMenu", "Skills", "Skills");
    if (BuildSkillKindButtons().IsEmpty())
    {
        Buttons.Add(FPieMenuButtonData::MakeDisabledButton(TEXT("Skills"), SkillsName, FText::GetEmpty(), EPieMenuCategory::Skills));
    }
    else
    {
        Buttons.Add(FPieMenuButtonData(TEXT("Skills"), SkillsName, EPieMenuCategory::Skills));
    }

    FPieMenuButtonData Items = CreateItemsButton();
    if (!CurrentCapabilities.bHasItems)
    {
        Items = FPieMenuButtonData::MakeDisabledButton(Items.ButtonID, Items.DisplayName,
                                                       NSLOCTEXT("CombatCommandMenu", "NoItems", "No items to use."),
                                                       EPieMenuCategory::Items);
    }
    Buttons.Add(Items);

    if (CurrentCapabilities.bCanSwitchWeapon)
        Buttons.Add(CreateSwitchWeaponButton());
    if (CurrentCapabilities.bCanSwitchRing)
        Buttons.Add(CreateSwitchRingButton());
    Buttons.Add(CreatePositionButton());  // D-263
    // D-001
    if (ActionPipsText::ShouldShowEndTurnButton(this))
        Buttons.Add(CreateEndTurnButton());
    Buttons.Add(CreateFleeButton());
    Buttons.Add(CreateDefendButton());  // D-260
    // OBSOLETE (B-346): no "Let AI Play" button; seats are fixed for the fight (Q-21-audit, PA-13).

    return Buttons;
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildSkillKindButtons() const
{
    TArray<FPieMenuButtonData> Kinds;
    if (CurrentCapabilities.bCanUseAbilities)
        Kinds.Add(CreateAbilitiesButton());
    if (CurrentCapabilities.bHasWeaponCrystal)
        Kinds.Add(CreateResonateWeaponButton());
    if (CurrentCapabilities.bHasRefractions)
        Kinds.Add(CreateRefractionsButton());
    if (CurrentCapabilities.bHasBreakthrough)
        Kinds.Add(CreateBreakthroughButton());
    if (CurrentCapabilities.ShouldShowResonateRing())
        Kinds.Add(CreateResonateRingButton());
    for (FPieMenuButtonData &Kind : Kinds)
    {
        Kind.Description = FText::GetEmpty();  // D-260
    }
    return Kinds;
}

void UCombatCommandMenuSubsystem::OpenSkills()
{
    const TArray<FPieMenuButtonData> Kinds = BuildSkillKindButtons();
    if (Kinds.Num() > 1)
    {
        OpenSkillKinds();
    }
    else if (Kinds.Num() == 1)
    {
        if (Kinds[0].Category == EPieMenuCategory::Abilities)
            OpenAbilitySubmenu();
        else
            OpenSpellSubmenu(Kinds[0].Category);
    }
}

void UCombatCommandMenuSubsystem::OpenSkillKinds()
{
    CurrentDepth = ECombatMenuDepth::Submenu;
    ActiveSubmenuType = EPieMenuCategory::Skills;
    ActiveSubmenuSource = EPieMenuCategory::None;
    BroadcastCurrentSubmenu();
}

bool UCombatCommandMenuSubsystem::BroadcastCurrentSubmenu()
{
    if (ActiveSubmenuType == EPieMenuCategory::School)
    {
        // S-70: back on the open tab's spells, or the kind's empty list when its tabs are gone
        const TArray<FPieMenuButtonData> Tabs = GetSpellTabs();
        if (!Tabs.IsEmpty())
        {
            ActiveTab = Tabs.IsValidIndex(ActiveTab) ? ActiveTab : 0;
            OpenSpellTab(Tabs[ActiveTab]);
            return true;
        }
        ActiveSubmenuType = ActiveSubmenuSource;
    }
    switch (ActiveSubmenuType)
    {
    case EPieMenuCategory::Skills:
    {
        TArray<FPieMenuButtonData> Kinds = BuildSkillKindButtons();
        Kinds.Add(FPieMenuButtonData::MakeBackButton());
        OnCommandMenuReady.Broadcast(Kinds);
        return true;
    }
    case EPieMenuCategory::Abilities:
        OnCommandMenuReady.Broadcast(BuildAbilitySubmenu());
        return true;
    case EPieMenuCategory::Items:
        OnCommandMenuReady.Broadcast(BuildItemsSubmenu());
        return true;
    case EPieMenuCategory::MoveRow:
        OnCommandMenuReady.Broadcast(BuildPositionButtons());
        return true;
    case EPieMenuCategory::Refractions:
    case EPieMenuCategory::Breakthrough:
    case EPieMenuCategory::ResonateWeapon:
    case EPieMenuCategory::ResonateRing:
        OnCommandMenuReady.Broadcast(BuildSpellGroupButtons(ActiveSubmenuSource));
        return true;
    default:
        return false;
    }
}

FText UCombatCommandMenuSubsystem::GetViewTitle() const
{
    if (CurrentDepth == ECombatMenuDepth::TargetSelection || CurrentDepth == ECombatMenuDepth::TargetCategory)
    {
        // D-268
        const bool bTargets = CurrentDepth == ECombatMenuDepth::TargetSelection;
        const bool bInfused = PendingInfusionLevel > 0 && CanInfusePendingAction();
        const FText Action = MakeInfusedActionName(PendingActionLabel, bInfused ? GetCurrentInfusionSourceName() : FText::GetEmpty());
        if (bTargets && OpenTargetPanelLine == ETargetPanelLine::Weapon)
        {
            return FText::Format(NSLOCTEXT("CombatCommandMenu", "TitleWeaponLines", "{0}\nweapon"), Action);
        }
        if (bTargets && OpenTargetPanelLine == ETargetPanelLine::Infusion)
        {
            return FText::Format(NSLOCTEXT("CombatCommandMenu", "TitleInfusionLines", "{0}\ninfusion"), Action);
        }
        return FText::Format(NSLOCTEXT("CombatCommandMenu", "TitleTargetsLines", "{0}\nchoose a target"), Action);
    }
    if (CurrentDepth != ECombatMenuDepth::Submenu)
    {
        return FText::GetEmpty();
    }
    if (ActiveSubmenuType == EPieMenuCategory::Items)
    {
        return NSLOCTEXT("CombatCommandMenu", "TitleItems", "Items");
    }
    if (ActiveSubmenuType == EPieMenuCategory::MoveRow)
    {
        return NSLOCTEXT("CombatCommandMenu", "Position", "Position");
    }
    const FText Skills = NSLOCTEXT("CombatCommandMenu", "Skills", "Skills");
    const EPieMenuCategory KindShown = ActiveSubmenuType == EPieMenuCategory::School ? ActiveSubmenuSource : ActiveSubmenuType;
    for (const FPieMenuButtonData &Kind : BuildSkillKindButtons())
    {
        if (Kind.Category == KindShown)
        {
            return FText::Format(NSLOCTEXT("CombatCommandMenu", "TitleSkillKind", "{0} > {1}"), Skills, Kind.DisplayName);
        }
    }
    return Skills;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateAttackButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("Attack");
    Button.DisplayName = FText::FromString(TEXT("Attack"));
    Button.Description = FText::FromString(CurrentCapabilities.ActiveWeaponName);
    Button.Category = EPieMenuCategory::Attack;
    Button.bEnabled = true;
    ShowActionCost(Button);
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateAbilitiesButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("Abilities");
    Button.DisplayName = FText::FromString(TEXT("Abilities"));
    Button.Description = FText::FromString(
        FString::Printf(TEXT("%d abilities"), CurrentCapabilities.WeaponAbilities.Num()));
    Button.Category = EPieMenuCategory::Abilities;
    Button.bEnabled = true;
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateResonateWeaponButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("ResonateWeapon");
    Button.DisplayName = FText::FromString(TEXT("Resonate (W)"));
    Button.Description = FText::FromString(
        FString::Printf(TEXT("%d spells"), CurrentCapabilities.WeaponCrystalSpells.Num()));
    Button.ButtonTint = CurrentCapabilities.WeaponCrystalColor;
    Button.Category = EPieMenuCategory::ResonateWeapon;
    Button.bEnabled = true;
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateRefractionsButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("Refractions");
    Button.DisplayName = FText::FromString(TEXT("Refractions"));
    Button.Description = FText::FromString(
        FString::Printf(TEXT("%d spells"), CurrentCapabilities.RefractionSpells.Num()));
    Button.Category = EPieMenuCategory::Refractions;
    Button.ButtonTint = CurrentCapabilities.RefractionColor;
    Button.bEnabled = true;
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateBreakthroughButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("Breakthrough");
    Button.DisplayName = FText::FromString(TEXT("Breakthrough"));
    Button.Description = FText::FromString(
        FString::Printf(TEXT("%d spells"), CurrentCapabilities.BreakthroughSpells.Num()));
    Button.Category = EPieMenuCategory::Breakthrough;
    Button.ButtonTint = CurrentCapabilities.BreakthroughColor;
    Button.bEnabled = true;
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateResonateRingButton() const
{
    const FString BreakText = CurrentCapabilities.bRingHasBreakChance
                                  ? TEXT(" (break chance)")
                                  : TEXT("");

    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("ResonateRing");
    Button.DisplayName = NSLOCTEXT("CombatCommandMenu", "ResonateAdapter", "Resonate (A)");  // D-107
    Button.Description = FText::FromString(
        FString::Printf(TEXT("%s — %d spells%s"),
                        *CurrentCapabilities.ActiveRingName,
                        CurrentCapabilities.RingSpells.Num(),
                        *BreakText));
    Button.Category = EPieMenuCategory::ResonateRing;
    Button.ButtonTint = CurrentCapabilities.RingColor;
    Button.bEnabled = true;
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateItemsButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("Items");
    Button.DisplayName = FText::FromString(TEXT("Items"));
    Button.Category = EPieMenuCategory::Items;
    Button.bEnabled = true;
    return Button;
}

void UCombatCommandMenuSubsystem::GreyIfTurnSwitchUsed(FPieMenuButtonData &Button) const
{
    const ULoadoutComponent *LC = GetLoadoutComponent();
    const FText Reason = LC ? LC->GetTurnSwitchRefusedReason() : FText::GetEmpty();
    if (Reason.IsEmpty())
    {
        return;
    }
    const FPieMenuButtonData Greyed = FPieMenuButtonData::MakeDisabledButton(Button.ButtonID, Button.DisplayName, Reason);
    Button.Description = Greyed.Description;
    Button.ButtonTint = Greyed.ButtonTint;
    Button.bEnabled = false;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateSwitchWeaponButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("SwitchWeapon");
    Button.DisplayName = FText::FromString(TEXT("Switch Weapon"));
    Button.Category = EPieMenuCategory::SwitchWeapon;
    Button.bEnabled = true;
    GreyIfTurnSwitchUsed(Button);
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateDefendButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("Defend");
    Button.DisplayName = FText::FromString(TEXT("Defend"));
    Button.Category = EPieMenuCategory::Defend;
    Button.bEnabled = true;
    Button.Description = ActionPipsText::GetDefendEndsTurnText();  // D-282
    ShowActionCost(Button);
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateEndTurnButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("EndTurn");
    Button.DisplayName = WoRGameNames::GetEndTurnVerb();
    Button.Description = ActionPipsText::GetEndTurnDescription();
    Button.Category = EPieMenuCategory::EndTurn;
    Button.bEnabled = true;
    return Button;
}

void UCombatCommandMenuSubsystem::ShowActionCost(FPieMenuButtonData &Button) const
{
    const UCharacterDataComponent *CDC = CurrentActor.IsValid() ? CurrentActor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    if (!CDC)
    {
        return;
    }
    FAction Plain = BuildActionFromButton(Button);
    const int32 Cost = Plain.GetActionCost();
    Button.ActionCost = Cost;
    // D-282
    FText Reason = ActionPipsText::GetActionRefusedReason(Plain.GetActionCategory(), Plain.ActionType == EActionType::Flee, Cost,
                                                          CDC->CurrentActions, CDC->GetMaxActions(), CDC->GetTurnActionUse());
    if (Reason.IsEmpty() && Plain.ActionType != EActionType::Defend && Plain.ActionType != EActionType::Flee)
    {
        Plain.SelectedSource = EInfusionSourceOption::None;
        Plain.SpellInfusionLevel = Plain.AbilityInfusionLevel = 0;
        Plain.bIceInfusion = false;
        Reason = GetNotEnoughEPReason(Plain);
    }
    if (Reason.IsEmpty() || !Button.bEnabled)
    {
        return;
    }
    const FPieMenuButtonData Greyed = FPieMenuButtonData::MakeDisabledButton(Button.ButtonID, Button.DisplayName, Reason);
    Button.Description = Greyed.Description;
    Button.ButtonTint = Greyed.ButtonTint;
    Button.bEnabled = false;
}

FText UCombatCommandMenuSubsystem::GetNotEnoughEPReason(const FAction &Action) const
{
    UActionExecutor *Exec = WoRFight::Get<UActionExecutor>(this);
    if (!Exec || !CurrentActor.IsValid())
    {
        return FText::GetEmpty();
    }
    const int32 EP = Exec->PreviewActionCost(CurrentActor.Get(), Action).EP;
    if (EP <= Exec->GetSpendableEP(CurrentActor.Get()))
    {
        return FText::GetEmpty();
    }
    return FText::Format(NSLOCTEXT("CombatCommandMenu", "NotEnoughEP", "Not enough EP ({0} needed)."), FText::AsNumber(EP));
}

void UCombatCommandMenuSubsystem::GreyTargetsShortOfEP(TArray<FPieMenuButtonData> &Buttons) const
{
    FPieMenuButtonData Pending;
    Pending.Category = EPieMenuCategory::Target;
    const FText Reason = GetNotEnoughEPReason(BuildActionFromButton(Pending));
    if (Reason.IsEmpty())
    {
        return;
    }
    for (FPieMenuButtonData &Button : Buttons)
    {
        if (Button.Category == EPieMenuCategory::Target && Button.bEnabled)
        {
            const FPieMenuButtonData Greyed = FPieMenuButtonData::MakeDisabledButton(Button.ButtonID, Button.DisplayName, Reason);
            Button.Description = Greyed.Description;
            Button.ButtonTint = Greyed.ButtonTint;
            Button.bEnabled = false;
        }
    }
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateFleeButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("Flee");
    Button.DisplayName = UTrialRunSubsystem::IsPracticeFight(this) ? NSLOCTEXT("CombatCommandMenu", "EndPractice", "End practice")
                                                                    : NSLOCTEXT("CombatCommandMenu", "Flee", "Flee");
    Button.Category = EPieMenuCategory::Flee;
    Button.bEnabled = true;

    // D-091
    const ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get();
    const FText Reason = Orchestrator ? Orchestrator->GetFleeRefusedReason(CurrentActor.Get()) : FText::GetEmpty();
    if (!Reason.IsEmpty())
    {
        const FPieMenuButtonData Greyed = FPieMenuButtonData::MakeDisabledButton(Button.ButtonID, Button.DisplayName, Reason);
        Button.Description = Greyed.Description;
        Button.ButtonTint = Greyed.ButtonTint;
        Button.bEnabled = false;
    }
    ShowActionCost(Button);  // D-282
    return Button;
}

void UCombatCommandMenuSubsystem::NoteTurnActivity() const
{
    if (ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get())
    {
        Orchestrator->NoteTurnActivity();
    }
}

bool UCombatCommandMenuSubsystem::CanHandToAI() const
{
    const ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get();
    return Orchestrator && Orchestrator->GetControlSwitchRefusedReason(CurrentActor.Get()).IsEmpty();
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateHandToAIButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("HandToAI");
    Button.DisplayName = NSLOCTEXT("CombatCommandMenu", "HandToAI", "Auto");
    Button.Category = EPieMenuCategory::HandToAI;
    Button.bEnabled = true;
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateMoveRowButton(bool bForward) const
{
    FPieMenuButtonData Button;
    Button.ButtonID = bForward ? TEXT("StepForward") : TEXT("StepBack");
    Button.DisplayName = bForward ? NSLOCTEXT("CombatCommandMenu", "StepForward", "Step Forward")
                                  : NSLOCTEXT("CombatCommandMenu", "StepBack", "Step Back");
    Button.Category = EPieMenuCategory::MoveRow;
    Button.DataIndex = bForward ? MOVE_ROW_FORWARD_INDEX : MOVE_ROW_BACK_INDEX;
    Button.bEnabled = true;

    const ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get();
    FText Reason = Orchestrator ? Orchestrator->GetRowMoveRefusedReason(CurrentActor.Get(), bForward) : FText::GetEmpty();
    FCombatGridPosition Position;
    const UCombatGridSubsystem *Grid = Orchestrator ? nullptr : WoRFight::Get<UCombatGridSubsystem>(this);
    if (Grid && Grid->GetActorPosition(CurrentActor.Get(), Position))
    {
        Reason = ACombatOrchestrator::GetRowEdgeRefusal(Position.Row, bForward);
    }
    if (!Reason.IsEmpty())
    {
        const FPieMenuButtonData Greyed = FPieMenuButtonData::MakeDisabledButton(Button.ButtonID, Button.DisplayName, Reason);
        Button.Description = Greyed.Description;
        Button.ButtonTint = Greyed.ButtonTint;
        Button.bEnabled = false;
    }
    return Button;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreatePositionButton() const
{
    FPieMenuButtonData Button(TEXT("Position"), NSLOCTEXT("CombatCommandMenu", "Position", "Position"), EPieMenuCategory::MoveRow);
    Button.DataIndex = POSITION_OPEN_INDEX;
    FText Reason;
    for (const FPieMenuButtonData &Row : BuildPositionButtons())
    {
        if (Row.Category != EPieMenuCategory::MoveRow)
        {
            continue;
        }
        if (Row.bEnabled)
        {
            return Button;
        }
        if (Reason.IsEmpty() && Row.ButtonID != TEXT("PositionHere"))
        {
            Reason = Row.Description;
        }
    }
    FPieMenuButtonData Greyed = FPieMenuButtonData::MakeDisabledButton(Button.ButtonID, Button.DisplayName, Reason, EPieMenuCategory::MoveRow);
    Greyed.DataIndex = POSITION_OPEN_INDEX;
    return Greyed;
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildPositionButtons() const
{
    const ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get();
    const UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(this);
    FCombatGridPosition Position;
    const bool bOnGrid = Grid && Grid->GetActorPosition(CurrentActor.Get(), Position);

    TArray<FPieMenuButtonData> Buttons;
    for (const ECombatRow Row : POSITION_PICKER_ROWS)
    {
        const FText Name = WoRGameNames::GetCombatRowName(Row);
        FPieMenuButtonData Button(TEXT("PositionRow"), Name, EPieMenuCategory::MoveRow);
        FText Reason;
        if (bOnGrid && Position.Row == Row)
        {
            Button.ButtonID = TEXT("PositionHere");  // D-263
            Reason = NSLOCTEXT("CombatCommandMenu", "PositionHere", "You are here.");
        }
        else if (Orchestrator)
        {
            Reason = Orchestrator->GetMoveToRowRefusedReason(CurrentActor.Get(), Row);
        }
        if (!Reason.IsEmpty())
        {
            Button = FPieMenuButtonData::MakeDisabledButton(Button.ButtonID, Name, Reason, EPieMenuCategory::MoveRow);
        }
        Button.DataIndex = CombatRowHelpers::GetRowIndex(Row);
        Buttons.Add(Button);
    }
    Buttons.Add(FPieMenuButtonData::MakeBackButton());
    return Buttons;
}

FPieMenuButtonData UCombatCommandMenuSubsystem::CreateSwitchRingButton() const
{
    FPieMenuButtonData Button;
    Button.ButtonID = TEXT("SwitchRing");
    Button.DisplayName = NSLOCTEXT("CombatCommandMenu", "SwitchAdapter", "Switch Adapter");  // D-107
    Button.Category = EPieMenuCategory::ChangeRing;
    Button.bEnabled = true;
    GreyIfTurnSwitchUsed(Button);
    return Button;
}

void UCombatCommandMenuSubsystem::OpenAbilitySubmenu()
{
    CurrentDepth = ECombatMenuDepth::Submenu;
    ActiveSubmenuType = EPieMenuCategory::Abilities;
    ActiveTab = 0;  // S-70: the weapon in hand
    TArray<FPieMenuButtonData> AbilityButtons = BuildAbilitySubmenu();
    OnCommandMenuReady.Broadcast(AbilityButtons);
}

TArray<FText> UCombatCommandMenuSubsystem::GetAbilityTabs() const
{
    // D-207: the other weapon's abilities are offered only with Switch to the skill's weapon on
    const USaveSubsystem *Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
    if (!Save || !Save->IsSwitchToSkillWeaponOn() || CurrentCapabilities.OtherWeaponAbilities.Num() == 0)
    {
        return {};
    }
    return {FText::FromString(CurrentCapabilities.ActiveWeaponName), FText::FromString(CurrentCapabilities.OtherWeaponName)};
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::GetSpellTabs() const
{
    return BuildSpellGroupButtons(ActiveSubmenuSource).FilterByPredicate([](const FPieMenuButtonData &Group)
                                                                         { return Group.Category == EPieMenuCategory::School; });
}

void UCombatCommandMenuSubsystem::OpenSpellTab(const FPieMenuButtonData &Tab)
{
    ActiveBDPool = Tab.BDPool;  // D-301 point 3
    const TArray<USpellData *> &Spells = ActiveBDPool != ESpellElement::None ? CurrentCapabilities.GetBDPoolSpells(ActiveBDPool)
                                                                             : CurrentCapabilities.GetSpellsForCategory(ActiveSubmenuSource);
    ActiveSubmenuType = EPieMenuCategory::School;
    OnCommandMenuReady.Broadcast(BuildSpellButtons(Spells, Tab.School, ActiveBDPool));
}

TArray<FText> UCombatCommandMenuSubsystem::GetViewTabs() const
{
    if (CurrentDepth != ECombatMenuDepth::Submenu)
    {
        return {};
    }
    if (ActiveSubmenuType == EPieMenuCategory::Abilities)
    {
        return GetAbilityTabs();
    }
    if (ActiveSubmenuType != EPieMenuCategory::School)
    {
        return {};
    }
    const TArray<FPieMenuButtonData> Tabs = GetSpellTabs();
    if (Tabs.Num() < 2)
    {
        return {};
    }
    TArray<FText> Names;
    for (const FPieMenuButtonData &Tab : Tabs)
    {
        Names.Add(Tab.DisplayName);
    }
    return Names;
}

bool UCombatCommandMenuSubsystem::SwitchTab(int32 Direction)
{
    const int32 Count = GetViewTabs().Num();
    if (!bIsOpen || Count < 2 || Direction == 0)
    {
        return false;
    }
    NoteTurnActivity();
    ActiveTab = CommandMenuRules::CycleIndex(ActiveTab, Direction > 0 ? 1 : -1, Count);
    if (ActiveSubmenuType == EPieMenuCategory::Abilities)
    {
        OnCommandMenuReady.Broadcast(BuildAbilitySubmenu());
    }
    else
    {
        OpenSpellTab(GetSpellTabs()[ActiveTab]);
    }
    return true;
}

void UCombatCommandMenuSubsystem::OpenItemsSubmenu()
{
    CurrentDepth = ECombatMenuDepth::Submenu;
    ActiveSubmenuType = EPieMenuCategory::Items;
    TArray<FPieMenuButtonData> ItemButtons = BuildItemsSubmenu();
    OnCommandMenuReady.Broadcast(ItemButtons);
}

void UCombatCommandMenuSubsystem::OpenSpellSubmenu(EPieMenuCategory Source)
{
    ActiveSubmenuSource = Source;
    ActiveSubmenuType = Source;
    ActiveBDPool = ESpellElement::None;
    CurrentDepth = ECombatMenuDepth::Submenu;
    // S-70 (D-302): the first school or pool opens at once; the others are tabs (LB / RB)
    ActiveTab = 0;
    const TArray<FPieMenuButtonData> Tabs = GetSpellTabs();
    if (!Tabs.IsEmpty())
    {
        OpenSpellTab(Tabs[0]);
        return;
    }
    OnCommandMenuReady.Broadcast(BuildSpellGroupButtons(Source));
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildSpellGroupButtons(EPieMenuCategory Source) const
{
    return Source == EPieMenuCategory::Refractions && CurrentCapabilities.bBDPoolTabs
               ? BuildBDPoolButtons()
               : BuildSchoolButtons(CurrentCapabilities.GetSpellsForCategory(Source));
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildBDPoolButtons() const
{
    TArray<FPieMenuButtonData> Buttons;
    // D-301 point 3: Darkness first, then the absorbed element; any spell type sits in a pool, so no schools
    for (const ESpellElement Pool : {ESpellElement::Darkness, CurrentCapabilities.BDAbsorbedElement})
    {
        const int32 Count = CurrentCapabilities.GetBDPoolSpells(Pool).Num();
        if (Pool == ESpellElement::None || Count == 0)
        {
            continue;
        }
        FPieMenuButtonData Button(FString::Printf(TEXT("BDPool_%d"), static_cast<int32>(Pool)), WoRGameNames::GetElementName(Pool),
                                  EPieMenuCategory::School);
        Button.BDPool = Pool;
        Button.DataIndex = static_cast<int32>(Pool);
        Button.ButtonTint = GetElementColor(static_cast<int32>(Pool));
        Button.Description = FText::Format(NSLOCTEXT("CombatCommandMenu", "SchoolSpellCount", "{0} {0}|plural(one=spell,other=spells)"), Count);
        Buttons.Add(Button);
    }
    if (Buttons.IsEmpty())
    {
        return BuildSchoolButtons({});  // S-6's "No spells" row and Back
    }
    Buttons.Add(FPieMenuButtonData::MakeBackButton());
    return Buttons;
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildAbilitySubmenu() const
{
    // S-70 (D-302): the other weapon's abilities (D-207) are its own tab, not tagged rows in one list
    constexpr int32 OTHER_WEAPON_TAB = 1;
    if (ActiveTab != OTHER_WEAPON_TAB || GetAbilityTabs().IsEmpty())
    {
        return BuildAbilityButtonsFrom(CurrentCapabilities.WeaponAbilities);
    }
    TArray<FPieMenuButtonData> Other = BuildAbilityButtonsFrom(CurrentCapabilities.OtherWeaponAbilities);
    for (FPieMenuButtonData &Button : Other)
    {
        if (Button.Category == EPieMenuCategory::Ability)
        {
            Button.ButtonID = TEXT("Other") + Button.ButtonID;
        }
    }
    return Other;
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildAbilityButtonsFrom(
    const TArray<UAbilityData *> &Abilities) const
{
    TArray<FPieMenuButtonData> Buttons;

    for (int32 i = 0; i < Abilities.Num(); i++)
    {
        UAbilityData *Ability = Abilities[i];
        if (!Ability)
            continue;

        FPieMenuButtonData Button = FPieMenuButtonData::MakeDataButton(
            FString::Printf(TEXT("Ability_%d"), i),
            FText::FromString(Ability->Name),
            EPieMenuCategory::Ability,
            Ability,
            i);

        Button.bEnabled = true;
        ShowActionCost(Button);
        Buttons.Add(Button);
    }

    Buttons.Add(FPieMenuButtonData::MakeBackButton());
    return Buttons;
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildItemsSubmenu() const
{
    TArray<FPieMenuButtonData> Buttons;

    // D-111, D-117
    ULoadoutComponent *LC = GetLoadoutComponent();
    if (LC)
    {
        const TArray<FItemLoadoutSlot> Items = LC->GetUsableItems();

        for (int32 ItemIndex = 0; ItemIndex < Items.Num(); ++ItemIndex)
        {
            const FItemLoadoutSlot &Item = Items[ItemIndex];
            const FText DisplayName = FText::FromString(ItemIdentity::GetDisplayName(Item.CrystalId));

            FPieMenuButtonData Button = FPieMenuButtonData::MakeDataButton(
                FString::Printf(TEXT("Item_%d"), ItemIndex),
                DisplayName,
                EPieMenuCategory::Item,
                nullptr,
                ItemIndex);

            Button.Quantity = Item.Quantity;  // D-260
            const bool bPlainStone = CrystalTypeHelpers::IsAugmentStoneType(Item.CrystalId.Type) ||
                                     CrystalTypeHelpers::IsPotionType(Item.CrystalId.Type);
            FWoRIcon Gem;
            Gem.Kind = bPlainStone ? EWoRIconKind::Stone : EWoRIconKind::LooseGem;
            Gem.Element = ItemIdentity::GetElement(Item.CrystalId);
            Button.Icon = WoRIcons::Find(Gem);
            Button.bEnabled = true;
            ShowActionCost(Button);
            Buttons.Add(Button);
        }
    }

    Buttons.Add(FPieMenuButtonData::MakeBackButton());
    return Buttons;
}

namespace
{
    // D-163
    EPieMenuSpellSchool ToPieMenuSchool(const USpellData &Spell)
    {
        switch (Spell.GetSchool())
        {
        case ESpellSchool::Destruction:
            return EPieMenuSpellSchool::Destruction;
        case ESpellSchool::Enhancement:
            return EPieMenuSpellSchool::Enhancement;
        case ESpellSchool::Restoration:
            return EPieMenuSpellSchool::Restoration;
        case ESpellSchool::Manipulation:
            return EPieMenuSpellSchool::Manipulation;
        case ESpellSchool::Impairment:
            return EPieMenuSpellSchool::Impairment;
        case ESpellSchool::Conjuration:
        default:
            return EPieMenuSpellSchool::Conjuration;
        }
    }

    ESpellSchool ToSpellSchool(EPieMenuSpellSchool School)
    {
        switch (School)
        {
        case EPieMenuSpellSchool::Destruction:
            return ESpellSchool::Destruction;
        case EPieMenuSpellSchool::Enhancement:
            return ESpellSchool::Enhancement;
        case EPieMenuSpellSchool::Restoration:
            return ESpellSchool::Restoration;
        case EPieMenuSpellSchool::Manipulation:
            return ESpellSchool::Manipulation;
        case EPieMenuSpellSchool::Impairment:
            return ESpellSchool::Impairment;
        case EPieMenuSpellSchool::Conjuration:
        default:
            return ESpellSchool::Conjuration;
        }
    }
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildSchoolButtons(const TArray<USpellData *> &Spells)
{
    TArray<FPieMenuButtonData> Buttons;

    TMap<EPieMenuSpellSchool, int32> SchoolCounts;
    for (USpellData *Spell : Spells)
    {
        if (!Spell)
            continue;
        SchoolCounts.FindOrAdd(ToPieMenuSchool(*Spell))++;
    }

    const UEnum *SchoolEnum = StaticEnum<EPieMenuSpellSchool>();
    for (int32 Index = 0; Index < SchoolEnum->NumEnums() - 1; ++Index)
    {
        const EPieMenuSpellSchool School = static_cast<EPieMenuSpellSchool>(SchoolEnum->GetValueByIndex(Index));
        const int32 *Count = SchoolCounts.Find(School);
        if (!Count)
            continue;
        FPieMenuButtonData Button = FPieMenuButtonData::MakeSchoolButton(School, *Count);
        // D-061, D-062
        Button.DisplayName = WoRGameNames::GetSpellSchoolName(ToSpellSchool(School));
        Button.Description = FText::Format(NSLOCTEXT("CombatCommandMenu", "SchoolSpellCount", "{0} {0}|plural(one=spell,other=spells)"), *Count);
        Buttons.Add(Button);
    }

    // S-6: an empty list says where its spells come from, instead of a dead end.
    if (Buttons.IsEmpty())
    {
        Buttons.Add(FPieMenuButtonData::MakeDisabledButton(TEXT("NoSpells"), NSLOCTEXT("CombatCommandMenu", "NoSpellsName", "No spells"),
                                                           NSLOCTEXT("CombatCommandMenu", "NoSpellsHere", "No spells in these slots. Fill them on the Loadout's Skills page, outside a fight."),
                                                           EPieMenuCategory::None));
    }
    Buttons.Add(FPieMenuButtonData::MakeBackButton());
    return Buttons;
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildSpellButtons(
    const TArray<USpellData *> &Spells, EPieMenuSpellSchool School, ESpellElement BDPool) const
{
    TArray<FPieMenuButtonData> Buttons;
    int32 Index = 0;

    for (USpellData *Spell : Spells)
    {
        if (!Spell)
            continue;

        const EPieMenuSpellSchool SpellSchool = ToPieMenuSchool(*Spell);

        if (BDPool == ESpellElement::None && SpellSchool != School)
            continue;
        if (Index >= 6)
            break;

        ESpellElement ResolvedElement = Spell->Element;
        bool bIsBD = false;
        if (CurrentActor.IsValid())
        {
            if (UActionExecutor *Exec = WoRFight::Get<UActionExecutor>(this))
            {
                ResolvedElement = Exec->ResolveSpellCastElement(CurrentActor.Get(), Spell, BDPool);
            }
            if (UCharacterDataComponent *CDC = CurrentActor->FindComponentByClass<UCharacterDataComponent>())
            {
                bIsBD = CDC->IsBrokenDarkness();
            }
        }

        FPieMenuButtonData Button = FPieMenuButtonData::MakeDataButton(
            FString::Printf(TEXT("Spell_%d"), Index),
            FText::FromString(Spell->GetDisplayName(ResolvedElement, bIsBD)),
            EPieMenuCategory::Spell,
            Spell,
            Index);

        Button.Description = FText::FromString(Spell->Description);
        Button.ButtonTint = GetElementColor(static_cast<int32>(ResolvedElement));
        Button.bEnabled = true;

        // D-083
        const FText BlockedReason = CurrentCapabilities.GetBlockedReason(Spell);
        if (!BlockedReason.IsEmpty())
        {
            const FPieMenuButtonData Greyed = FPieMenuButtonData::MakeDisabledButton(Button.ButtonID, Button.DisplayName, BlockedReason);
            Button.Description = Greyed.Description;
            Button.ButtonTint = Greyed.ButtonTint;
            Button.bEnabled = false;
        }
        ShowActionCost(Button);  // D-083
        Buttons.Add(Button);
        Index++;
    }

    Buttons.Add(FPieMenuButtonData::MakeBackButton());
    return Buttons;
}

void UCombatCommandMenuSubsystem::ExecuteSwitchWeapon()
{
    if (!CurrentActor.IsValid() || SendFreeCommandToServer(ECombatFreeCommand::SwitchWeapon))
        return;

    ULoadoutComponent *LC = GetLoadoutComponent();
    if (!LC)
        return;

    FText RefusedReason;
    if (!LC->TrySwitchActiveSlot(EGearKind::Weapon, RefusedReason))
    {
        return;
    }

    RebuildCapabilities();
    BroadcastAfterWeaponSwitch();
}

void UCombatCommandMenuSubsystem::ExecuteMoveRow(bool bForward)
{
    if (SendFreeCommandToServer(bForward ? ECombatFreeCommand::MoveRowForward : ECombatFreeCommand::MoveRowBack))
    {
        return;
    }
    ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get();
    FText RefusedReason;
    if (!Orchestrator || !Orchestrator->TryMoveRow(CurrentActor.Get(), bForward, RefusedReason))
    {
        UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Row step refused: %s"),
               Orchestrator ? *RefusedReason.ToString() : TEXT("no orchestrator"));
        return;
    }
    OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
}

void UCombatCommandMenuSubsystem::OpenPositionPicker()
{
    CurrentDepth = ECombatMenuDepth::Submenu;
    ActiveSubmenuType = EPieMenuCategory::MoveRow;
    ActiveSubmenuSource = EPieMenuCategory::None;
    BroadcastCurrentSubmenu();
}

void UCombatCommandMenuSubsystem::ExecuteMoveToRow(ECombatRow Row)
{
    // TODO: B-232d: a client's refused move gives no feedback (as the old step), and its Position stays lit.
    if (!SendFreeCommandToServer(CombatFreeCommands::MoveTo(Row)))
    {
        ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get();
        FText RefusedReason;
        if (!Orchestrator || !Orchestrator->TryMoveToRow(CurrentActor.Get(), Row, RefusedReason))
        {
            UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Move to the %s row refused: %s"), *CombatRowHelpers::GetRowName(Row),
                   Orchestrator ? *RefusedReason.ToString() : TEXT("no orchestrator"));
            BroadcastCurrentSubmenu();
            return;
        }
    }
    CurrentDepth = ECombatMenuDepth::Main;
    ActiveSubmenuType = EPieMenuCategory::None;
    OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
}

void UCombatCommandMenuSubsystem::ExecuteSwitchRing()
{
    if (!CurrentActor.IsValid() || SendFreeCommandToServer(ECombatFreeCommand::SwitchAdapter))
        return;

    ULoadoutComponent *LC = GetLoadoutComponent();
    if (!LC)
        return;

    FText RefusedReason;
    if (!LC->TrySwitchActiveSlot(EGearKind::Adapter, RefusedReason))
    {
        return;
    }

    RebuildCapabilities();

    OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
}

bool UCombatCommandMenuSubsystem::SendFreeCommandToServer(ECombatFreeCommand Command)
{
    const UWorld *World = GetWorld();
    ACombatPlayerController *PC = World && World->GetNetMode() == NM_Client ? ACombatPlayerController::FindLocal(this) : nullptr;
    if (!PC || !CurrentActor.IsValid())
    {
        return false;
    }
    PC->RequestFreeCommand(CurrentActor.Get(), Command);
    return true;
}

void UCombatCommandMenuSubsystem::HandleFreeCommandApplied(AActor *Actor, ECombatFreeCommand Command)
{
    if (!bIsOpen || Actor != CurrentActor.Get())
    {
        return;
    }
    if (Command == ECombatFreeCommand::SwitchWeapon || Command == ECombatFreeCommand::SwitchAdapter)
    {
        RebuildCapabilities();
    }
    if (Command == ECombatFreeCommand::SwitchWeapon)
    {
        BroadcastAfterWeaponSwitch();
        return;
    }
    // TODO: B-232d: the row lives on the server's orchestrator; the client's greyed row step can lag until then.
    OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
}

void UCombatCommandMenuSubsystem::OpenTargetSelection(
    EPieMenuCategory ActionCategory,
    const FPieMenuButtonData &ActionButton,
    ETargetType TargetType,
    ETargetCount TargetCount)
{
    if (UInfusionVFXComponent *EntryVFX = GetInfusionVFXComponent())
    {
        EntryVFX->SetImmuneToInfusion(false);
    }

    PendingActionCategory = ActionCategory;
    PendingActionLabel = ActionButton.DisplayName;
    PendingActionID = ActionButton.ButtonID;
    PendingActionData = ActionButton.DataReference;
    PendingActionDataIndex = ActionButton.DataIndex;
    PendingRestoreNeed = ActionCategory == EPieMenuCategory::Item
                             ? CommandMenuRules::GetRestoreNeed(ItemIdentity::GetItemEffectType(BuildActionFromButton(ActionButton).ItemData))
                             : CommandMenuRules::GetRestoreNeed(PendingActionData.Get());
    if (PendingRestoreNeed != CommandMenuRules::ERestoreNeed::None)
    {
        HighlightedTarget.Reset();  // S-13: open on the ally most in need, not the last highlight
    }
    PendingTargetType = TargetType;
    PendingTargetCount = TargetCount;
    ResolvedTargetType = TargetType;
    ResolvedTargetCount = TargetCount;
    DepthBeforeTargetSelection = CurrentDepth;
    OpenTargetPanelLine = ETargetPanelLine::None;

    const UEnum *TargetEnum = StaticEnum<ETargetType>();
    FString TargetTypeName = TargetEnum
                                 ? TargetEnum->GetNameStringByValue(static_cast<int64>(TargetType))
                                 : TEXT("Unknown");
    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] OpenTargetSelection: TargetType=%s"),
           *TargetTypeName);

    if (ActionCategory != EPieMenuCategory::Item)
    {
        if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent())
        {
            VFX->SetImmuneToInfusion(IsInfusionLockedForPendingAction());
            VFX->SetWeaponInfusion(ActionCategory != EPieMenuCategory::Spell);
            VFX->SetDealsIce(false);

            VFX->CacheAvailableSources();
            SetPendingInfusionLevel(0);

            if (ActionCategory == EPieMenuCategory::Spell &&
                ActiveSubmenuSource == EPieMenuCategory::Breakthrough)
            {
                USpellData *BreakthroughSpell = Cast<USpellData>(PendingActionData.Get());
                UActionExecutor *Exec = WoRFight::Get<UActionExecutor>(this);
                if (Exec && BreakthroughSpell && CurrentActor.IsValid())
                {
                    VFX->RestrictCachedSources(
                        Exec->GetAllowedInfusionSourcesForSpell(CurrentActor.Get(), BreakthroughSpell));
                }
                else
                {
                    VFX->RestrictCachedSources({
                        EInfusionSourceOption::Evolution,
                        EInfusionSourceOption::Innate});
                }
            }

            if (const USpellData *DealsIceSpell = Cast<USpellData>(PendingActionData.Get());
                ActionCategory == EPieMenuCategory::Spell && DealsIceSpell && DealsIceSpell->bDealsIce)
            {
                VFX->DropIceEntries();
            }

            const EPieMenuCategory SourceLookup =
                (ActionCategory == EPieMenuCategory::Spell)
                    ? ActiveSubmenuSource
                    : ActionCategory;
            EInfusionSourceOption SpellSource = EInfusionSourceOption::None;
            bool bIsSpell = true;

            switch (SourceLookup)
            {
            case EPieMenuCategory::Refractions:
                SpellSource = EInfusionSourceOption::Innate;
                break;
            case EPieMenuCategory::ResonateWeapon:
                SpellSource = EInfusionSourceOption::WeaponCrystal;
                break;
            case EPieMenuCategory::ResonateRing:
                SpellSource = (CurrentCapabilities.CharacterClass == ECharacterClass::Resonator)
                                  ? EInfusionSourceOption::ActiveRing
                                  : EInfusionSourceOption::PrimaryRing;
                break;
            case EPieMenuCategory::Breakthrough:
                SpellSource = EInfusionSourceOption::Evolution;
                break;
            default:
                bIsSpell = false;
                break;
            }

            if (bIsSpell)
            {
                const TArray<EInfusionSourceOption> &Cached = VFX->GetCachedSources();
                int32 Idx = Cached.IndexOfByKey(SpellSource);
                if (Idx != INDEX_NONE && SourceLookup != EPieMenuCategory::Breakthrough)
                {
                    // D-271
                    VFX->RestrictCachedSources({SpellSource});
                }
                else if (Idx != INDEX_NONE)
                {
                    VFX->SetSourceIndex(Idx);
                }
                else
                {
                    VFX->SetImmuneToInfusion(true);  // Q-163
                }
            }
            ApplyStickyInfusion(*VFX);  // Q-613

            UE_LOG(LogTemp, Verbose,
                   TEXT("[CombatCommandMenu] Picker opened — infusion reset to L0"));
        }
    }

    TArray<AActor *> Targets = ResolveTargets(TargetType);

    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu]   Resolved %d targets:"), Targets.Num());
    for (AActor *T : Targets)
    {
        if (!T)
            continue;
        FString TName = T->GetName();
        if (UCharacterDataComponent *CDC = T->FindComponentByClass<UCharacterDataComponent>())
        {
            if (CDC->CharacterData && !CDC->CharacterData->Name.IsEmpty())
            {
                TName = CDC->CharacterData->Name;
            }
        }
        // S-90: the actor too, as an enemy may share a party member's CharacterData name
        UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu]     - %s (%s)"), *TName, *T->GetName());
    }

    if (Targets.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandMenu] OpenTargetSelection: no valid targets"));
        PendingActionCategory = EPieMenuCategory::None;
        PendingActionID.Empty();
        PendingActionData.Reset();
        PendingActionDataIndex = -1;
        return;
    }

    if (TargetType == ETargetType::Anyone && TargetCount != ETargetCount::All && UCombatHUD::WantsNewHUD())
    {
        // Q-436d
        ResolvedTargetType = CommandMenuRules::DefaultAnyoneSide(!ResolveTargets(ETargetType::Enemy).IsEmpty(), !ResolveTargets(ETargetType::Ally).IsEmpty(),
                                                                 PendingRestoreNeed != CommandMenuRules::ERestoreNeed::None);
        ResolvedTargetCount = ETargetCount::Single;
        CurrentDepth = ECombatMenuDepth::TargetSelection;
        OnCommandMenuReady.Broadcast(BuildTargetButtons(ResolveTargets(ResolvedTargetType)));
        return;
    }
    if (TargetType == ETargetType::Anyone && TargetCount != ETargetCount::All)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu]   Showing Allies/Enemies category step"));
        CurrentDepth = ECombatMenuDepth::TargetCategory;
        OnCommandMenuReady.Broadcast(BuildTargetCategoryButtons());
        return;
    }

    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu]   Showing target picker"));

    CurrentDepth = ECombatMenuDepth::TargetSelection;

    TArray<FPieMenuButtonData> TargetButtons;
    if (TargetType == ETargetType::Self || TargetCount == ETargetCount::All)
    {
        TargetButtons = BuildGroupTargetButtons(TargetType, Targets);
    }
    else
    {
        // TODO: Double should let the player pick exactly 2 recipients (sequential single-picks); for now it falls through to a single pick.
        TargetButtons = BuildTargetButtons(Targets);
    }

    OnCommandMenuReady.Broadcast(TargetButtons);
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildTargetCategoryButtons() const
{
    const FLinearColor EnemyTint(1.0f, 0.3f, 0.3f, 1.0f);
    const FLinearColor AllyTint = FLinearColor::White;

    TArray<FPieMenuButtonData> Buttons;

    FPieMenuButtonData Allies;
    Allies.ButtonID = TEXT("TargetCategory_Allies");
    Allies.DisplayName = FText::FromString(TEXT("Allies"));
    Allies.Category = EPieMenuCategory::TargetCategory;
    Allies.DataIndex = static_cast<int32>(ETargetType::Ally);
    Allies.ButtonTint = AllyTint;
    Allies.bEnabled = true;
    Buttons.Add(Allies);

    FPieMenuButtonData Enemies;
    Enemies.ButtonID = TEXT("TargetCategory_Enemies");
    Enemies.DisplayName = FText::FromString(TEXT("Enemies"));
    Enemies.Category = EPieMenuCategory::TargetCategory;
    Enemies.DataIndex = static_cast<int32>(ETargetType::Enemy);
    Enemies.ButtonTint = EnemyTint;
    Enemies.bEnabled = true;
    Buttons.Add(Enemies);

    Buttons.Add(FPieMenuButtonData::MakeBackButton());
    return Buttons;
}

void UCombatCommandMenuSubsystem::ExitTargetSelectionToActionMenu()
{
    SetPendingInfusionLevel(0);
    if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent())
    {
        VFX->SetImmuneToInfusion(false);
    }

    PendingActionCategory = EPieMenuCategory::None;
    PendingActionID.Empty();
    PendingActionData.Reset();
    PendingActionDataIndex = -1;
    ResolvedTargetType = PendingTargetType;

    if (DepthBeforeTargetSelection == ECombatMenuDepth::Submenu)
    {
        CurrentDepth = ECombatMenuDepth::Submenu;
        if (!BroadcastCurrentSubmenu())
        {
            CurrentDepth = ECombatMenuDepth::Main;
            ActiveSubmenuSource = EPieMenuCategory::None;
            ActiveSubmenuType = EPieMenuCategory::None;
            OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
        }
    }
    else
    {
        CurrentDepth = ECombatMenuDepth::Main;
        OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
    }
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildTargetButtons(
    const TArray<AActor *> &Targets) const
{
    TArray<FPieMenuButtonData> Buttons;

    int32 UserTeam = -1;
    UTurnManager *TM = nullptr;
    if (UGameInstance *GI = GetGameInstance())
    {
        TM = WoRFight::Get<UTurnManager>(GI);
    }
    const UTurnStateComponent *TurnState = UTurnStateComponent::Find(GetGameInstance());
    if (TM || TurnState)
    {
        if (AActor *User = CurrentActor.Get())
        {
            UserTeam = TeamOf(TurnState, TM, User);
        }
    }

    const FLinearColor EnemyTint(1.0f, 0.3f, 0.3f, 1.0f);
    const FLinearColor AllyTint = FLinearColor::White;

    auto MakeTargetButton = [](AActor *Target, const FLinearColor &Tint) -> FPieMenuButtonData
    {
        const FText TargetName = UCombatCommandMenuSubsystem::GetTargetDisplayName(Target);

        FPieMenuButtonData Button;
        Button.ButtonID = Target->GetName();
        // D-253
        const UCharacterDataComponent *Life = Target->FindComponentByClass<UCharacterDataComponent>();
        Button.DisplayName = (Life && !Life->bIsAlive)
                                 ? FText::Format(NSLOCTEXT("CombatCommandMenu", "TargetDown", "{0} (down)"), TargetName)
                                 : TargetName;
        Button.Category = EPieMenuCategory::Target;
        Button.DataReference = Target;
        Button.ButtonTint = Tint;
        Button.bEnabled = true;
        return Button;
    };

    for (AActor *Target : Targets)
    {
        if (!Target)
            continue;

        FLinearColor Tint = AllyTint;
        if (UserTeam >= 0 && (TM || TurnState))
        {
            const int32 TargetTeam = TeamOf(TurnState, TM, Target);
            if (TargetTeam >= 0 && TargetTeam != UserTeam)
            {
                Tint = EnemyTint;
            }
        }
        Buttons.Add(MakeTargetButton(Target, Tint));
    }
    GreyTargetsShortOfEP(Buttons);

    AppendInfusionControls(Buttons);

    Buttons.Add(FPieMenuButtonData::MakeBackButton());

    return Buttons;
}

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::BuildGroupTargetButtons(
    ETargetType TargetType,
    const TArray<AActor *> &Targets) const
{
    TArray<FPieMenuButtonData> Buttons;

    FPieMenuButtonData ConfirmBtn;
    ConfirmBtn.Category = EPieMenuCategory::Target;
    ConfirmBtn.bEnabled = true;
    ConfirmBtn.Targets = Targets;

    switch (TargetType)
    {
    case ETargetType::Self:
    {
        FString CasterName = TEXT("Self");
        if (AActor *User = CurrentActor.Get())
        {
            if (UCharacterDataComponent *CDC = User->FindComponentByClass<UCharacterDataComponent>())
            {
                if (CDC->CharacterData && !CDC->CharacterData->Name.IsEmpty())
                {
                    CasterName = CDC->CharacterData->Name;
                }
                else
                {
                    CasterName = User->GetName();
                }
            }
        }
        ConfirmBtn.ButtonID = TEXT("GroupTarget_Self");
        ConfirmBtn.DisplayName = FText::FromString(CasterName);
        break;
    }
    case ETargetType::Enemy:
        ConfirmBtn.ButtonID = TEXT("GroupTarget_AllEnemies");
        ConfirmBtn.DisplayName = FText::FromString(TEXT("All Enemies"));
        break;
    case ETargetType::Ally:
        ConfirmBtn.ButtonID = TEXT("GroupTarget_AllAllies");
        ConfirmBtn.DisplayName = FText::FromString(TEXT("All Allies"));
        break;
    case ETargetType::Anyone:
        ConfirmBtn.ButtonID = TEXT("GroupTarget_Everyone");
        ConfirmBtn.DisplayName = FText::FromString(TEXT("Everyone"));
        break;
    default:
        break;
    }
    Buttons.Add(ConfirmBtn);
    GreyTargetsShortOfEP(Buttons);

    AppendInfusionControls(Buttons);

    Buttons.Add(FPieMenuButtonData::MakeBackButton());
    return Buttons;
}

#define LOCTEXT_NAMESPACE "CombatCommandMenu"

void UCombatCommandMenuSubsystem::AppendInfusionControls(TArray<FPieMenuButtonData> &Buttons) const
{
    // D-061
    if (CanInfusePendingAction())
    {
        if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent())
        {
            const EPieMenuCategory SourceLookup =
                (PendingActionCategory == EPieMenuCategory::Spell)
                    ? ActiveSubmenuSource
                    : PendingActionCategory;

            FText SourceLabel;
            switch (SourceLookup)
            {
            case EPieMenuCategory::Refractions:
                SourceLabel = LOCTEXT("InfusionSourceInnate", "Innate");
                break;
            case EPieMenuCategory::ResonateWeapon:
                SourceLabel = LOCTEXT("InfusionSourceWeaponCrystal", "Weapon crystal");
                break;
            case EPieMenuCategory::ResonateRing:
                SourceLabel = WoRGameNames::GetAdapterWord();  // D-107
                break;
            case EPieMenuCategory::Attack:
            case EPieMenuCategory::Ability:
            case EPieMenuCategory::Breakthrough:
            default:
                SourceLabel = FText::FromString(VFX->GetCurrentSourceName()); // TODO: FText at the source (D-061)
                break;
            }

            FPieMenuButtonData CycleLvl;
            CycleLvl.ButtonID = TEXT("CycleLevel");
            CycleLvl.DisplayName = FText::Format(LOCTEXT("InfusionCycleLevel", "{0} Lv {1}"), SourceLabel, FText::AsNumber(PendingInfusionLevel));
            CycleLvl.Category = EPieMenuCategory::CycleLevel;
            CycleLvl.bEnabled = true;
            Buttons.Add(CycleLvl);

            if (CanChooseInfusionElement())
            {
                FPieMenuButtonData CycleSrc;
                CycleSrc.ButtonID = TEXT("CycleSource");
                CycleSrc.DisplayName = LOCTEXT("InfusionCycleSource", "Source");
                CycleSrc.Category = EPieMenuCategory::CycleSource;
                CycleSrc.bEnabled = true;
                Buttons.Add(CycleSrc);
            }
        }
    }

    // D-268
    if (!UCombatHUD::WantsNewHUD() || CurrentDepth != ECombatMenuDepth::TargetSelection)
    {
        return;
    }
    if (PendingActionCategory == EPieMenuCategory::Attack && CurrentCapabilities.bCanSwitchWeapon)
    {
        FPieMenuButtonData Weapon;
        Weapon.ButtonID = TEXT("TargetPanelWeapon");
        Weapon.DisplayName = OpenTargetPanelLine == ETargetPanelLine::Weapon ? LOCTEXT("PanelNextWeapon", "Next weapon")
                                                                             : LOCTEXT("PanelWeapon", "Weapon");
        Weapon.Category = EPieMenuCategory::TargetPanelWeapon;
        if (OpenTargetPanelLine == ETargetPanelLine::Weapon)
        {
            GreyIfTurnSwitchUsed(Weapon);
        }
        Buttons.Add(Weapon);
    }
    if (CanInfusePendingAction())
    {
        FPieMenuButtonData Infusion;
        Infusion.ButtonID = TEXT("TargetPanelInfusion");
        Infusion.DisplayName = OpenTargetPanelLine == ETargetPanelLine::Infusion
                                   ? LOCTEXT("PanelClose", "Close")
                                   : MakeInfusionButtonName(GetCurrentInfusionSourceName(), CanChooseInfusionElement());
        Infusion.Category = EPieMenuCategory::TargetPanelInfusion;
        Buttons.Add(Infusion);
    }
}

FText UCombatCommandMenuSubsystem::GetTargetDisplayName(const AActor *Target)
{
    if (!Target)
    {
        return FText::GetEmpty();
    }
    const UCharacterDataComponent *CDC = Target->FindComponentByClass<UCharacterDataComponent>();
    if (CDC && CDC->CharacterData && !CDC->CharacterData->Name.IsEmpty())
    {
        return WoRPlayerBuild::GetCardName(CDC->CharacterData, CDC->PartyMemberId, Target->GetWorld());
    }
    return FText::FromString(Target->GetName());
}

FText UCombatCommandMenuSubsystem::MakeInfusedActionName(const FText &Action, const FText &Source)
{
    return Source.IsEmpty() ? Action : FText::Format(LOCTEXT("InfusedActionName", "{0} ({1})"), Action, Source);
}

FText UCombatCommandMenuSubsystem::MakeInfusionButtonName(const FText &Source, bool bChooseElement)
{
    if (Source.IsEmpty())
    {
        return bChooseElement ? LOCTEXT("PanelInfusion", "Infusion") : LOCTEXT("PanelInfusionLevel", "Infusion level");
    }
    return bChooseElement ? FText::Format(LOCTEXT("PanelSourceInfusion", "{0} infusion"), Source)
                          : FText::Format(LOCTEXT("PanelSourceInfusionLevel", "{0} infusion level"), Source);
}

FText UCombatCommandMenuSubsystem::GetInfusionSourceName(int32 SourceIndex) const
{
    const UInfusionVFXComponent *VFX = GetInfusionVFXComponent();
    if (!VFX || !VFX->GetCachedSources().IsValidIndex(SourceIndex))
    {
        return FText::GetEmpty();
    }
    if (VFX->IsSourceIce(SourceIndex))
    {
        return WoRGameNames::GetIceName();
    }
    const EInfusionSourceOption Source = VFX->GetCachedSources()[SourceIndex];
    const FText SourceWord = WoRGameNames::GetInfusionSourceWord(Source);
    const UActionExecutor *Exec = WoRFight::Get<UActionExecutor>(this);
    if (Source == EInfusionSourceOption::None || Source == EInfusionSourceOption::Raw || !Exec)
    {
        return SourceWord;
    }
    return WoRGameNames::GetElementName(Exec->GetElementForSourceOption(CurrentActor.Get(), Source));
}

TArray<TArray<int32>> UCombatCommandMenuSubsystem::GetInfusionElementGroups() const
{
    TArray<TArray<int32>> Groups;
    const UInfusionVFXComponent *VFX = GetInfusionVFXComponent();
    const UActionExecutor *Exec = WoRFight::Get<UActionExecutor>(this);
    if (!VFX)
    {
        return Groups;
    }
    const TArray<EInfusionSourceOption> &Sources = VFX->GetCachedSources();
    // ED-51
    const auto ElementOf = [&](int32 Index)
    {
        const EInfusionSourceOption Source = Sources[Index];
        return Exec && Source != EInfusionSourceOption::None && Source != EInfusionSourceOption::Raw
                   ? Exec->GetElementForSourceOption(CurrentActor.Get(), Source)
                   : ESpellElement::None;
    };
    for (int32 Index = 0; Index < Sources.Num(); ++Index)
    {
        const ESpellElement Element = ElementOf(Index);
        TArray<int32> *Same = Element == ESpellElement::None ? nullptr
                                                              : Groups.FindByPredicate([&](const TArray<int32> &Group)
                                                                                       { return ElementOf(Group[0]) == Element && VFX->IsSourceIce(Group[0]) == VFX->IsSourceIce(Index); });
        if (Same)
        {
            Same->Add(Index);
        }
        else
        {
            Groups.Add({Index});
        }
    }
    return Groups;
}

int32 UCombatCommandMenuSubsystem::FindInfusionElementGroup(const TArray<TArray<int32>> &Groups, int32 SourceIndex)
{
    return Groups.IndexOfByPredicate([SourceIndex](const TArray<int32> &Group) { return Group.Contains(SourceIndex); });
}

FText UCombatCommandMenuSubsystem::GetInfusionElementGroupName(const TArray<int32> &Group) const
{
    if (Group.IsEmpty())
    {
        return FText::GetEmpty();
    }
    const FText Name = GetInfusionSourceName(Group[0]);
    return Group.Num() > 1 ? FText::Format(LOCTEXT("PanelElementStacked", "{0} ×{1}"), Name, FText::AsNumber(Group.Num())) : Name;
}

FText UCombatCommandMenuSubsystem::GetCurrentInfusionSourceName() const
{
    const UInfusionVFXComponent *VFX = GetInfusionVFXComponent();
    const int32 Index = VFX ? VFX->GetCurrentSourceIndex() : INDEX_NONE;
    if (!VFX || !VFX->GetCachedSources().IsValidIndex(Index) || VFX->GetCachedSources()[Index] == EInfusionSourceOption::None)
    {
        return FText::GetEmpty();
    }
    return GetInfusionSourceName(Index);
}

bool UCombatCommandMenuSubsystem::CanInfusePendingAction() const
{
    return PendingActionCategory != EPieMenuCategory::Item && !IsInfusionLockedForPendingAction() && GetInfusionVFXComponent();
}

bool UCombatCommandMenuSubsystem::CanChooseInfusionElement() const
{
    const UInfusionVFXComponent *VFX = GetInfusionVFXComponent();
    // D-271
    const bool bChoosableKind = PendingActionCategory == EPieMenuCategory::Attack || PendingActionCategory == EPieMenuCategory::Ability ||
                                (PendingActionCategory == EPieMenuCategory::Spell &&
                                 (ActiveSubmenuSource == EPieMenuCategory::Breakthrough || (VFX && VFX->HasIceEntry())));
    return CanInfusePendingAction() && bChoosableKind && VFX && GetInfusionElementGroups().Num() > 1;
}

FInfusionCostPreview UCombatCommandMenuSubsystem::GetTargetStepCostPreview() const
{
    const UActionExecutor *Exec = WoRFight::Get<UActionExecutor>(this);
    if (!bIsOpen || CurrentDepth != ECombatMenuDepth::TargetSelection || !CurrentActor.IsValid() || !Exec)
    {
        return FInfusionCostPreview();
    }
    FPieMenuButtonData Pending;
    Pending.Category = EPieMenuCategory::Target;
    return Exec->PreviewActionCost(CurrentActor.Get(), BuildActionFromButton(Pending));
}

FTargetPanelView UCombatCommandMenuSubsystem::GetTargetPanel() const
{
    FTargetPanelView View;
    if (!bIsOpen || CurrentDepth != ECombatMenuDepth::TargetSelection)
    {
        return View;
    }
    View.bShown = true;
    View.Open = OpenTargetPanelLine;

    TArray<FText> Parts;
    const ULoadoutComponent *LC = GetLoadoutComponent();
    const bool bWeaponLine = PendingActionCategory == EPieMenuCategory::Attack;
    if (bWeaponLine && !CurrentCapabilities.ActiveWeaponName.IsEmpty())
    {
        Parts.Add(FText::FromString(CurrentCapabilities.ActiveWeaponName));
    }
    if (bWeaponLine && LC && CurrentCapabilities.bCanSwitchWeapon && OpenTargetPanelLine == ETargetPanelLine::Weapon)
    {
        const FCombatLoadout &Loadout = LC->GetActiveLoadout();
        for (const FWeaponLoadoutEntry *Entry : {&Loadout.PrimaryWeapon, &Loadout.SecondaryWeapon})
        {
            View.Weapons.Add(Entry->WeaponEntry.Weapon ? FText::FromString(Entry->WeaponEntry.Weapon->Name) : FText::GetEmpty());
        }
        View.ActiveWeapon = Loadout.bShowPrimary ? 0 : 1;
    }

    const UInfusionVFXComponent *VFX = GetInfusionVFXComponent();
    if (CanInfusePendingAction() && VFX)
    {
        static const FText LevelNames[] = {LOCTEXT("PanelLevel0", "—"), LOCTEXT("PanelLevel1", "I"), LOCTEXT("PanelLevel2", "II")};
        const auto LevelName = [](int32 Level) { return Level >= 0 && Level < static_cast<int32>(UE_ARRAY_COUNT(LevelNames)) ? LevelNames[Level] : FText::AsNumber(Level); };
        const bool bElement = CanChooseInfusionElement();
        const TArray<EInfusionSourceOption> &Sources = VFX->GetCachedSources();
        const TArray<TArray<int32>> Groups = GetInfusionElementGroups();
        const int32 ActiveGroup = FindInfusionElementGroup(Groups, VFX->GetCurrentSourceIndex());
        if (PendingInfusionLevel <= 0 && bStickyInfusionDropped)
        {
            Parts.Add(LOCTEXT("PanelInfusionDropped", "Infusion off: not enough EP"));
        }
        else if (PendingInfusionLevel > 0)
        {
            if (bElement && Groups.IsValidIndex(ActiveGroup))
            {
                Parts.Add(GetInfusionElementGroupName(Groups[ActiveGroup]));
            }
            Parts.Add(FText::Format(LOCTEXT("PanelLevel", "Lv {0}"), LevelName(PendingInfusionLevel)));
        }
        if (OpenTargetPanelLine == ETargetPanelLine::Infusion)
        {
            for (int32 Index = 0; bElement && Index < Groups.Num(); ++Index)
            {
                View.Elements.Add(GetInfusionElementGroupName(Groups[Index]));
            }
            View.ActiveElement = bElement ? ActiveGroup : INDEX_NONE;
            if (bElement && Groups.IsValidIndex(ActiveGroup))
            {
                TArray<FText> Pieces;
                for (const int32 Source : Groups[ActiveGroup])
                {
                    Pieces.Add(WoRGameNames::GetInfusionSourceWord(Sources[Source]));
                }
                View.ElementSources = FText::Format(LOCTEXT("PanelElementSources", "{0}: {1}"), GetInfusionSourceName(Groups[ActiveGroup][0]),
                                                    FText::Join(LOCTEXT("PanelElementSourcesSeparator", " + "), Pieces));
            }
            for (int32 Level = 0; Level <= InfusionConstants::MAX_INFUSION_LEVEL; ++Level)
            {
                View.Levels.Add(LevelName(Level));
            }
            View.ActiveLevel = PendingInfusionLevel;
        }
    }
    View.Summary = FText::Join(LOCTEXT("PanelSummarySeparator", " · "), Parts);
    return View;
}

void UCombatCommandMenuSubsystem::PickTargetPanelChoice(ETargetPanelChoice Line, int32 Index)
{
    if (!bIsOpen || CurrentDepth != ECombatMenuDepth::TargetSelection)
    {
        return;
    }
    const FTargetPanelView View = GetTargetPanel();
    switch (Line)
    {
    case ETargetPanelChoice::Weapon:
        if (View.Weapons.IsValidIndex(Index) && Index != View.ActiveWeapon)
        {
            ExecuteSwitchWeapon();
        }
        return;
    case ETargetPanelChoice::Element:
        if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent(); VFX && View.Elements.IsValidIndex(Index))
        {
            const TArray<TArray<int32>> Groups = GetInfusionElementGroups();
            VFX->SetSourceIndex(Groups.IsValidIndex(Index) ? Groups[Index][0] : Index);
            if (PendingInfusionLevel > 0)
            {
                VFX->ActivateCurrentSource();
            }
        }
        break;
    case ETargetPanelChoice::Level:
        if (View.Levels.IsValidIndex(Index))
        {
            SetPendingInfusionLevel(Index);
        }
        break;
    }
    OnCommandMenuReady.Broadcast(RebuildCurrentPicker());
}

void UCombatCommandMenuSubsystem::BroadcastAfterWeaponSwitch()
{
    if (CurrentDepth != ECombatMenuDepth::TargetSelection)
    {
        OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
        return;
    }
    if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent())
    {
        VFX->CacheAvailableSources();
        if (PendingInfusionLevel > 0)
        {
            VFX->ActivateCurrentSource();
        }
    }
    OnCommandMenuReady.Broadcast(RebuildCurrentPicker());
}

#undef LOCTEXT_NAMESPACE

TArray<FPieMenuButtonData> UCombatCommandMenuSubsystem::RebuildCurrentPicker() const
{
    const TArray<AActor *> Targets = ResolveTargets(ResolvedTargetType);
    if (ResolvedTargetType == ETargetType::Self || ResolvedTargetCount == ETargetCount::All)
    {
        return BuildGroupTargetButtons(ResolvedTargetType, Targets);
    }
    return BuildTargetButtons(Targets);
}

bool UCombatCommandMenuSubsystem::IsPendingItemRevive() const
{
    if (PendingActionCategory != EPieMenuCategory::Item)
    {
        return false;
    }
    const ULoadoutComponent *LC = GetLoadoutComponent();
    const TArray<FItemLoadoutSlot> Items = LC ? LC->GetUsableItems() : TArray<FItemLoadoutSlot>();
    return Items.IsValidIndex(PendingActionDataIndex) &&
           ItemIdentity::GetItemEffectType(Items[PendingActionDataIndex].CrystalId) == EItemEffectType::DefyDeath;
}

TArray<AActor *> UCombatCommandMenuSubsystem::ResolveTargets(ETargetType TargetType) const
{
    TArray<AActor *> Result;

    AActor *User = CurrentActor.Get();
    if (!User)
        return Result;

    UGameInstance *GI = GetGameInstance();
    if (!GI)
        return Result;

    UTurnManager *TM = WoRFight::Get<UTurnManager>(GI);
    const UTurnStateComponent *TurnState = UTurnStateComponent::Find(GI);
    if (!TM && !TurnState)
        return Result;

    int32 UserTeam = TeamOf(TurnState, TM, User);
    if (UserTeam < 0)
        return Result;

    auto IsAlive = [](AActor *Actor) -> bool
    {
        if (!Actor)
            return false;
        UCharacterDataComponent *CDC = Actor->FindComponentByClass<UCharacterDataComponent>();
        return CDC && CDC->bIsAlive;
    };
    // D-253
    const bool bDeadAlliesToo = IsPendingItemRevive();
    auto IsAllyTarget = [&IsAlive, bDeadAlliesToo](AActor *Actor) -> bool
    {
        return Actor && (bDeadAlliesToo || IsAlive(Actor));
    };

    switch (TargetType)
    {
    case ETargetType::Self:
        Result.Add(User);
        break;

    case ETargetType::Enemy:
    {
        int32 EnemyTeam = (UserTeam == 0) ? 1 : 0;
        for (AActor *Member : MembersOf(TurnState, TM, EnemyTeam))
        {
            if (IsAlive(Member))
            {
                Result.Add(Member);
            }
        }
        break;
    }

    case ETargetType::Ally:
        for (AActor *Member : MembersOf(TurnState, TM, UserTeam))
        {
            if (IsAllyTarget(Member))
            {
                Result.Add(Member);
            }
        }
        break;

    case ETargetType::Anyone:
        for (const int32 Team : {0, 1})
        {
            for (AActor *Member : MembersOf(TurnState, TM, Team))
            {
                if (Team == UserTeam ? IsAllyTarget(Member) : IsAlive(Member))
                {
                    Result.Add(Member);
                }
            }
        }
        break;
    }

    return Result;
}

void UCombatCommandMenuSubsystem::ConfirmActionWithTarget(AActor *SelectedTarget)
{
    FPieMenuButtonData ActionButton;
    ActionButton.ButtonID = PendingActionID;
    ActionButton.Category = PendingActionCategory;
    ActionButton.DataReference = PendingActionData.Get();
    ActionButton.DataIndex = PendingActionDataIndex;
    ActionButton.TargetActor = SelectedTarget;

    FString TargetName = TEXT("(no target)");
    if (SelectedTarget)
    {
        if (UCharacterDataComponent *CDC = SelectedTarget->FindComponentByClass<UCharacterDataComponent>())
        {
            if (CDC->CharacterData && !CDC->CharacterData->Name.IsEmpty())
            {
                TargetName = CDC->CharacterData->Name;
            }
            else
            {
                TargetName = SelectedTarget->GetName();
            }
        }
        else
        {
            TargetName = SelectedTarget->GetName();
        }
    }

    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Action confirmed: %s on %s"),
           *PendingActionID,
           *TargetName);
    if (PendingActionCategory == EPieMenuCategory::Attack && SelectedTarget && CurrentActor.IsValid())
    {
        LastAttackTargets.Add(CurrentActor.Get(), SelectedTarget);  // D-266
    }
    RememberStickyInfusion();

    PendingActionCategory = EPieMenuCategory::None;
    PendingActionID.Empty();
    PendingActionData.Reset();
    PendingActionDataIndex = -1;
    ResolvedTargetType = PendingTargetType;

    SubmitConfirmedAction(ActionButton);
}

void UCombatCommandMenuSubsystem::ConfirmActionWithTargets(const TArray<AActor *> &SelectedTargets)
{
    FPieMenuButtonData ActionButton;
    ActionButton.ButtonID = PendingActionID;
    ActionButton.Category = PendingActionCategory;
    ActionButton.DataReference = PendingActionData.Get();
    ActionButton.DataIndex = PendingActionDataIndex;
    ActionButton.Targets = SelectedTargets;

    UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Action confirmed: %s on %d targets"),
           *PendingActionID, SelectedTargets.Num());
    RememberStickyInfusion();

    PendingActionCategory = EPieMenuCategory::None;
    PendingActionID.Empty();
    PendingActionData.Reset();
    PendingActionDataIndex = -1;
    ResolvedTargetType = PendingTargetType;

    SubmitConfirmedAction(ActionButton);
}

ESpellSource UCombatCommandMenuSubsystem::MapCategoryToSpellSource(
    EPieMenuCategory SubmenuCategory) const
{
    switch (SubmenuCategory)
    {
    case EPieMenuCategory::Refractions:
        return ESpellSource::Innate;
    case EPieMenuCategory::ResonateRing:
        return ESpellSource::RingCrystal;
    case EPieMenuCategory::ResonateWeapon:
        return ESpellSource::WeaponCrystal;
    case EPieMenuCategory::Breakthrough:
        return ESpellSource::Evolution;
    default:
        return ESpellSource::Innate;
    }
}

FAction UCombatCommandMenuSubsystem::BuildActionFromButton(
    const FPieMenuButtonData &ButtonData) const
{
    FAction Action;

    const EPieMenuCategory ResolvedCategory =
        (ButtonData.Category == EPieMenuCategory::Target)
            ? PendingActionCategory
            : ButtonData.Category;

    UObject *DataRef = (ButtonData.Category == EPieMenuCategory::Target)
                           ? PendingActionData.Get()
                           : ButtonData.DataReference;
    // A target-step button (the EP previews) stands for the pending action, its item index too.
    const int32 DataIndex = (ButtonData.Category == EPieMenuCategory::Target) ? PendingActionDataIndex : ButtonData.DataIndex;

    switch (ResolvedCategory)
    {
    case EPieMenuCategory::Attack:
        Action.ActionType = EActionType::Ability;
        Action.SkillData = Cast<USkillDataBase>(DataRef);
        if (!Action.SkillData)
        {
            if (ULoadoutComponent *LC = GetLoadoutComponent())
            {
                Action.SkillData = LC->GetCurrentAttack();
            }
        }
        break;
    case EPieMenuCategory::Ability:
        Action.ActionType = EActionType::Ability;
        Action.SkillData = Cast<UAbilityData>(DataRef);
        break;
    case EPieMenuCategory::Spell:
        Action.ActionType = EActionType::Spell;
        Action.SpellData = Cast<USpellData>(DataRef);
        Action.SpellSource = MapCategoryToSpellSource(ActiveSubmenuSource);
        Action.BDCastPool = ActiveSubmenuSource == EPieMenuCategory::Refractions ? ActiveBDPool : ESpellElement::None;  // D-301
        break;
    case EPieMenuCategory::Item:
    {
        Action.ActionType = EActionType::Item;
        if (ULoadoutComponent *LC = GetLoadoutComponent())
        {
            const TArray<FItemLoadoutSlot> Items = LC->GetUsableItems();
            if (Items.IsValidIndex(DataIndex))
            {
                Action.ItemData = Items[DataIndex].CrystalId;
            }
            else
            {
                UE_LOG(LogTemp, Warning,
                       TEXT("[CombatCommandMenu] Item action has invalid DataIndex=%d (usable items=%d) — ItemData left empty"),
                       DataIndex, Items.Num());
            }
        }
        break;
    }
    case EPieMenuCategory::Defend:
        Action.ActionType = EActionType::Defend;
        break;
    case EPieMenuCategory::EndTurn:
        Action.ActionType = EActionType::EndTurn;
        break;
    case EPieMenuCategory::Flee:
        Action.ActionType = EActionType::Flee;
        break;
    default:
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandMenu] BuildActionFromButton: unhandled category %d"),
               static_cast<int32>(ResolvedCategory));
        break;
    }

    if (ButtonData.Targets.Num() > 0)
    {
        Action.Targets = ButtonData.Targets;
    }
    else if (ButtonData.TargetActor)
    {
        Action.Targets.Add(ButtonData.TargetActor);
    }
    else if (AActor *Single = Cast<AActor>(ButtonData.DataReference))
    {
        Action.Targets.Add(Single);
    }

    // D-023
    if ((Action.ActionType == EActionType::Spell || Action.ActionType == EActionType::Ability) &&
        !IsCurrentActorStunned())
    {
        if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent())
        {
            const int32 Level = PendingInfusionLevel;
            if (Level > 0)
            {
                const TArray<EInfusionSourceOption> &Sources = VFX->GetCachedSources();
                const int32 Idx = VFX->GetCurrentSourceIndex();
                Action.SelectedSource = Sources.IsValidIndex(Idx)
                                            ? Sources[Idx]
                                            : EInfusionSourceOption::None;
                Action.bIceInfusion = VFX->IsSourceIce(Idx);  // D-271

                if (Action.ActionType == EActionType::Spell)
                {
                    Action.SpellInfusionLevel = Level;
                }
                else if (Action.ActionType == EActionType::Ability)
                {
                    Action.AbilityInfusionLevel = Level;
                }
            }
        }
    }

    return Action;
}

void UCombatCommandMenuSubsystem::SubmitConfirmedAction(
    const FPieMenuButtonData &ButtonData)
{
    FAction Action = BuildActionFromButton(ButtonData);

    UE_LOG(LogTemp, Verbose,
           TEXT("[CombatCommandMenu] Submitting action: type=%d targets=%d level(spell/ab)=%d/%d source=%d spellSource=%d"),
           static_cast<int32>(Action.ActionType),
           Action.Targets.Num(),
           Action.SpellInfusionLevel,
           Action.AbilityInfusionLevel,
           static_cast<int32>(Action.SelectedSource),
           static_cast<int32>(Action.SpellSource));

    ACombatPlayerController *LocalController = ACombatPlayerController::FindLocal(GetGameInstance());
    if (LocalController && !WoRAuthority::HasAuthority(LocalController))
    {
        if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent())
        {
            VFX->SetImmuneToInfusion(false);
        }
        LocalController->RequestMenuPick(FCombatPickRequest::FromAction(CurrentActor.Get(), Action));
        Close();
        return;
    }

    ACombatOrchestrator *Orchestrator = CurrentOrchestrator.Get();
    if (!Orchestrator)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandMenu] SubmitConfirmedAction: no orchestrator bound"));
        return;
    }

    if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent())
    {
        VFX->SetImmuneToInfusion(false);
    }

    if (LocalController)
    {
        LocalController->RequestMenuPick(FCombatPickRequest::FromAction(CurrentActor.Get(), Action));
    }
    else
    {
        Orchestrator->SubmitActionAsync(Action);
    }

    if (bIsOpen && (Orchestrator->IsWaitingForAsyncAction() || !Orchestrator->IsActorsTurn(CurrentActor.Get())))
    {
        Close();
    }
}

ULoadoutComponent *UCombatCommandMenuSubsystem::GetLoadoutComponent() const
{
    if (!CurrentActor.IsValid())
        return nullptr;
    return CurrentActor->FindComponentByClass<ULoadoutComponent>();
}

UInfusionVFXComponent *UCombatCommandMenuSubsystem::GetInfusionVFXComponent() const
{
    if (!CurrentActor.IsValid())
        return nullptr;
    return CurrentActor->FindComponentByClass<UInfusionVFXComponent>();
}

bool UCombatCommandMenuSubsystem::IsCurrentActorStunned() const
{
    const USkillEffectManager *EffectManager =
        WoRFight::Get<USkillEffectManager>(this);
    return EffectManager && CurrentActor.IsValid() && EffectManager->IsStunned(CurrentActor.Get());
}

bool UCombatCommandMenuSubsystem::IsInfusionLockedForPendingAction() const
{
    UObject *ActionData = PendingActionData.Get();
    if (!ActionData && PendingActionCategory == EPieMenuCategory::Attack)
    {
        if (const ULoadoutComponent *LC = GetLoadoutComponent())
        {
            ActionData = LC->GetCurrentAttack();
        }
    }
    return IsCurrentActorStunned() || ResolveImmuneFlag(ActionData, CurrentActor.Get());
}

void UCombatCommandMenuSubsystem::SetPendingInfusionLevel(int32 Level)
{
    bStickyInfusionDropped = false;
    PendingInfusionLevel = IsInfusionLockedForPendingAction()
                               ? 0
                               : FMath::Clamp(Level, 0, InfusionConstants::MAX_INFUSION_LEVEL);
    if (UInfusionVFXComponent *VFX = GetInfusionVFXComponent())
    {
        VFX->SetInfusionLevel(PendingInfusionLevel);
    }
}

FLinearColor UCombatCommandMenuSubsystem::GetElementColor(int32 ElementIndex) const
{
    return ElementColors::GetColorForElement(static_cast<ESpellElement>(ElementIndex));
}

void UCombatCommandMenuSubsystem::DebugLogCapabilities() const
{
    UE_LOG(LogTemp, Log, TEXT("=== CombatCommandMenu Capabilities ==="));
    UE_LOG(LogTemp, Log, TEXT("Class:          %s"), *UEnum::GetValueAsString(CurrentCapabilities.CharacterClass));
    UE_LOG(LogTemp, Log, TEXT("Attack:         %s"), CurrentCapabilities.bCanAttack ? TEXT("YES") : TEXT("NO"));
    UE_LOG(LogTemp, Log, TEXT("Abilities:      %s (%d)"), CurrentCapabilities.bCanUseAbilities ? TEXT("YES") : TEXT("NO"), CurrentCapabilities.WeaponAbilities.Num());
    UE_LOG(LogTemp, Log, TEXT("WeaponCrystal:  %s (%d spells)"), CurrentCapabilities.bHasWeaponCrystal ? TEXT("YES") : TEXT("NO"), CurrentCapabilities.WeaponCrystalSpells.Num());
    UE_LOG(LogTemp, Log, TEXT("Refractions:    %s (%d spells)"), CurrentCapabilities.bHasRefractions ? TEXT("YES") : TEXT("NO"), CurrentCapabilities.RefractionSpells.Num());
    UE_LOG(LogTemp, Log, TEXT("Breakthrough:   %s (%d spells)"), CurrentCapabilities.bHasBreakthrough ? TEXT("YES") : TEXT("NO"), CurrentCapabilities.BreakthroughSpells.Num());
    UE_LOG(LogTemp, Log, TEXT("PrimaryRing:    %s"), CurrentCapabilities.bHasPrimaryRing ? TEXT("YES") : TEXT("NO"));
    UE_LOG(LogTemp, Log, TEXT("RingLoadout:    %s (%d spells)"), CurrentCapabilities.bHasRingLoadout ? TEXT("YES") : TEXT("NO"), CurrentCapabilities.RingSpells.Num());
    UE_LOG(LogTemp, Log, TEXT("SwitchWeapon:   %s"), CurrentCapabilities.bCanSwitchWeapon ? TEXT("YES") : TEXT("NO"));
    UE_LOG(LogTemp, Log, TEXT("SwitchRing:     %s"), CurrentCapabilities.bCanSwitchRing ? TEXT("YES") : TEXT("NO"));
    UE_LOG(LogTemp, Log, TEXT("StickyInfusion: Lv %d%s"), GetStickyInfusionLevel(CurrentActor.Get()), bStickyInfusionDropped ? TEXT(" (off for this action: EP)") : TEXT(""));
    if (const ULoadoutComponent *SwitchLC = GetLoadoutComponent())
    {
        UE_LOG(LogTemp, Log, TEXT("Turn switch:    %s"), SwitchLC->GetTurnSwitchRefusedReason().IsEmpty() ? TEXT("free") : TEXT("used"));
    }
    for (const TPair<TObjectPtr<USpellData>, FText> &Blocked : CurrentCapabilities.BlockedSpellReasons)
    {
        UE_LOG(LogTemp, Log, TEXT("Greyed spell:   %s - %s"), *GetNameSafe(Blocked.Key), *Blocked.Value.ToString());
    }
    UE_LOG(LogTemp, Log, TEXT("ActiveWeapon:   %s"), *CurrentCapabilities.ActiveWeaponName);
    UE_LOG(LogTemp, Log, TEXT("ActiveRing:     %s"), *CurrentCapabilities.ActiveRingName);
    UE_LOG(LogTemp, Log, TEXT("BreakChance:    %s"), CurrentCapabilities.bRingHasBreakChance ? TEXT("YES") : TEXT("NO"));
    UE_LOG(LogTemp, Log, TEXT("LastAttackOn:   %s"), *GetNameSafe(GetLastAttackTarget(CurrentActor.Get())));
    const FTargetPanelView Panel = GetTargetPanel();
    UE_LOG(LogTemp, Log, TEXT("TargetPanel:    %s line=%d \"%s\" weapons=%d elements=%d levels=%d"), Panel.bShown ? TEXT("shown") : TEXT("none"),
           static_cast<int32>(Panel.Open), *Panel.Summary.ToString(), Panel.Weapons.Num(), Panel.Elements.Num(), Panel.Levels.Num());
}

bool UCombatCommandMenuSubsystem::PressMenuKey(EPieMenuCategory Category)
{
    if (!bIsOpen)
    {
        return false;
    }
    if (Category == EPieMenuCategory::Back)
    {
        // D-258
        if (CurrentDepth == ECombatMenuDepth::Main)
        {
            return false;
        }
        HandleBack();
        return true;
    }
    if (Category == EPieMenuCategory::Attack && PendingActionCategory == EPieMenuCategory::Attack && IsSingleTargetPickerOpen())
    {
        // D-266
        return ConfirmHighlightedTarget();
    }
    if (Category == EPieMenuCategory::Target)
    {
        return ConfirmHighlightedTarget();  // D-267
    }
    TArray<FPieMenuButtonData> View;
    const bool bInfusionKey = Category == EPieMenuCategory::CycleSource || Category == EPieMenuCategory::CycleLevel;
    // D-268
    const EPieMenuCategory PanelButton = CommandMenuRules::TargetPanelButtonForKey(Category);
    if (PanelButton != EPieMenuCategory::None && CurrentDepth == ECombatMenuDepth::TargetSelection)
    {
        Category = PanelButton;
        View = RebuildCurrentPicker();
    }
    else if (bInfusionKey && CurrentDepth == ECombatMenuDepth::TargetSelection)
    {
        View = RebuildCurrentPicker();
    }
    else if (CommandMenuRules::IsMainMenuKey(Category) && CurrentDepth == ECombatMenuDepth::Main)
    {
        View = BuildMainMenuButtons();
    }
    else if (const int32 Slot = CommandMenuRules::PositionPickerRowForKey(Category); Slot != INDEX_NONE && IsPositionPickerOpen())
    {
        TArray<FPieMenuButtonData> Rows = BuildPositionButtons();
        Rows.RemoveAll([](const FPieMenuButtonData &Row) { return Row.Category != EPieMenuCategory::MoveRow; });
        if (Rows.IsValidIndex(Slot) && Rows[Slot].bEnabled)
        {
            HandleSelection(Rows[Slot]);
            return true;
        }
        return false;
    }
    const FPieMenuButtonData *Button = View.FindByPredicate([Category](const FPieMenuButtonData &Candidate)
                                                            { return CommandMenuRules::KeyPressesButton(Category, Candidate.Category) && Candidate.bEnabled; });
    if (!Button)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[CombatCommandMenu] Key for %s: no such button here"), *UEnum::GetValueAsString(Category));
        return false;
    }
    const FPieMenuButtonData Pressed = *Button;
    HandleSelection(Pressed);
    return true;
}

void UCombatCommandMenuSubsystem::RefreshMenu()
{
    if (!bIsOpen)
        return;
    OnCommandMenuReady.Broadcast(BuildMainMenuButtons());
}
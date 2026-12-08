
#pragma once

#include "CoreMinimal.h"
#include "Combat/WoRFightSubsystem.h"
#include "UI/Combat/FCombatCapabilities.h"
#include "UI/Combat/PieMenuButtonData.h"
#include "Character/ECharacterClass.h"
#include "Infusion/ElementColors.h"
#include "Combat/TargetType.h"
#include "Combat/Actions/ActionStructs.h"
#include "Skills/Definitions/ESpellSource.h"
#include "Skills/Definitions/ESpellElement.h"
#include "CombatCommandMenuSubsystem.generated.h"

class ULoadoutComponent;
struct FInfusionCostPreview;
enum class ECombatFreeCommand : uint8;
enum class ECombatRow : uint8;
enum class EItemEffectType : uint8;
class UCharacterData;
class USpellData;
class UAbilityData;
class UBrokenDarknessManager;
class UInfusionVFXComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCommandMenuReady,
                                            const TArray<FPieMenuButtonData> &, Buttons);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCommandMenuClosed);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCommandMenuDepthChanged, AActor *, Actor, int32, MenuDepth);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCommandMenuTargetHighlighted, AActor *, Actor, AActor *, Target, int32, TargetCount);

enum class ECombatMenuDepth : uint8
{
    Closed,
    Main,
    Submenu,
    TargetCategory,
    TargetSelection
};

namespace CommandMenuRules
{
	// Q-232, D-150
	inline bool OpensHere(bool bAIControlled, bool bHasRunState, bool bCommandedHere)
	{
		return !bAIControlled && (!bHasRunState || bCommandedHere);
	}

	// Q-391, D-258c
	inline bool IsMainMenuKey(EPieMenuCategory Key)
	{
		switch (Key)
		{
		case EPieMenuCategory::Attack:
		case EPieMenuCategory::Skills:
		case EPieMenuCategory::Items:
		case EPieMenuCategory::Defend:
		case EPieMenuCategory::Flee:
		case EPieMenuCategory::SwitchWeapon:
		case EPieMenuCategory::ChangeRing:
		case EPieMenuCategory::EndTurn:
		case EPieMenuCategory::MoveRow:
			return true;
		default:
			return false;
		}
	}

	// D-263
	inline int32 PositionPickerRowForKey(EPieMenuCategory Key)
	{
		switch (Key)
		{
		case EPieMenuCategory::Attack:
			return 0;
		case EPieMenuCategory::Skills:
			return 1;
		case EPieMenuCategory::Items:
			return 2;
		default:
			return INDEX_NONE;
		}
	}

	// Q-391
	// OBSOLETE (B-436g, D-258a) past its first line: the main menu has one Skills button, so only Key == Button can match there.
	inline bool KeyPressesButton(EPieMenuCategory Key, EPieMenuCategory Button)
	{
		if (Key == Button)
		{
			return true;
		}
		if (Key == EPieMenuCategory::Abilities)
		{
			return Button == EPieMenuCategory::ResonateWeapon;
		}
		if (Key == EPieMenuCategory::Refractions)
		{
			return Button == EPieMenuCategory::Breakthrough || Button == EPieMenuCategory::ResonateRing;
		}
		return false;
	}
	constexpr int32 MAIN_MENU_DEPTH = 0;
	constexpr int32 SUBMENU_DEPTH = 1;

	// S-13: a heal opens on the lowest HP %, an EP restore on the lowest EP % (Octopath, Dragon Quest); null for any other action
	enum class ERestoreNeed : uint8
	{
		None,
		Health,
		Energy
	};
	WORLD_OF_REFRACTION_API ERestoreNeed GetRestoreNeed(const UObject *Skill);
	// S-13b: potions the same way
	WORLD_OF_REFRACTION_API ERestoreNeed GetRestoreNeed(EItemEffectType ItemEffect);
	WORLD_OF_REFRACTION_API AActor *PickMostInNeed(ERestoreNeed Need, const TArray<TWeakObjectPtr<AActor>> &Targets);
	/** S-149: orders a pick's targets left to right as seen along ViewRight (the view's right), so A / D step the mark the way the screen shows. */
	WORLD_OF_REFRACTION_API void SortLeftToRight(TArray<TWeakObjectPtr<AActor>> &Targets, const FVector &ViewRight);

	// Q-399
	inline int32 CameraDepthFor(ECombatMenuDepth Depth, ECombatMenuDepth DepthBeforeTargets)
	{
		switch (Depth)
		{
		case ECombatMenuDepth::Submenu:
			return SUBMENU_DEPTH;
		case ECombatMenuDepth::TargetCategory:
		case ECombatMenuDepth::TargetSelection:
			return DepthBeforeTargets == ECombatMenuDepth::Submenu ? SUBMENU_DEPTH : MAIN_MENU_DEPTH;
		default:
			return MAIN_MENU_DEPTH;
		}
	}

	inline int32 CycleIndex(int32 Current, int32 Direction, int32 Count)
	{
		if (Count <= 0)
		{
			return INDEX_NONE;
		}
		if (Current < 0 || Current >= Count)
		{
			return 0;
		}
		const int32 Step = FMath::Sign(Direction);
		return (Current + Step + Count) % Count;
	}

	// Q-436d; a restore (a health potion, Q-S13 / S-13b) opens on the allies so it starts on the one most in need (S-83)
	inline ETargetType DefaultAnyoneSide(bool bEnemiesToPick, bool bAlliesToPick, bool bRestore = false)
	{
		if (bAlliesToPick && (bRestore || !bEnemiesToPick))
		{
			return ETargetType::Ally;
		}
		return ETargetType::Enemy;
	}

	// Q-436d
	inline ETargetType FlippedAnyoneSide(ETargetType Side, bool bOtherSideHasTargets)
	{
		if (!bOtherSideHasTargets)
		{
			return Side;
		}
		return Side == ETargetType::Enemy ? ETargetType::Ally : ETargetType::Enemy;
	}

	// D-268
	inline EPieMenuCategory TargetPanelButtonForKey(EPieMenuCategory Key)
	{
		switch (Key)
		{
		case EPieMenuCategory::Skills:
			return EPieMenuCategory::TargetPanelWeapon;
		case EPieMenuCategory::Items:
			return EPieMenuCategory::TargetPanelInfusion;
		default:
			return EPieMenuCategory::None;
		}
	}
}

// D-268
enum class ETargetPanelLine : uint8
{
	None,
	Weapon,
	Infusion,
};

// D-268
enum class ETargetPanelChoice : uint8
{
	Weapon,
	Element,
	Level,
};

// D-268
struct FTargetPanelView
{
	bool bShown = false;
	ETargetPanelLine Open = ETargetPanelLine::None;
	FText Summary;
	TArray<FText> Weapons;
	int32 ActiveWeapon = INDEX_NONE;
	// ED-51, D-174
	TArray<FText> Elements;
	int32 ActiveElement = INDEX_NONE;
	FText ElementSources;
	TArray<FText> Levels;
	int32 ActiveLevel = INDEX_NONE;
};

UCLASS()
class WORLD_OF_REFRACTION_API UCombatCommandMenuSubsystem : public UWoRFightSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase &Collection) override;

    /** Set the active combat orchestrator. Binds turn lifecycle events. */
    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu")
    void SetCombatOrchestrator(class ACombatOrchestrator *Orchestrator);

    /** Clear combat orchestrator. Unbinds events and closes menu. */
    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu")
    void ClearCombatOrchestrator();

    virtual void Deinitialize() override;

    /** Call when a player turn starts. Builds capabilities and broadcasts OnCommandMenuReady. */
    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu")
    void OpenForActor(AActor *Actor);

    /** Call when the player clicks a button. */
    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu")
    void HandleSelection(const FPieMenuButtonData &ButtonData);

    /** Call when the player clicks Back. */
    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu")
    void HandleBack();

    // D-258c
    bool PressMenuKey(EPieMenuCategory Category);

    // D-266, D-267; S-130: on a group pick (Self / All), its one confirm row
    bool ConfirmHighlightedTarget();

    // Q-436d
    bool CanFlipTargetSide() const;
    bool FlipTargetSide();

    /** Call when the turn ends or combat closes the menu. */
    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu")
    void Close();

    UPROPERTY(BlueprintAssignable, Category = "Combat Command Menu|Events")
    FOnCommandMenuReady OnCommandMenuReady;

    UPROPERTY(BlueprintAssignable, Category = "Combat Command Menu|Events")
    FOnCommandMenuClosed OnCommandMenuClosed;

    /** Once per menu-depth change (CommandMenuRules::CameraDepthFor), never for a redraw or a scroll. The combat camera listens (whichever HUD draws the menu). */
    UPROPERTY(BlueprintAssignable, Category = "Combat Command Menu|Events")
    FOnCommandMenuDepthChanged OnMenuDepthChanged;

    int32 GetCameraMenuDepth() const { return BroadcastMenuDepth; }

    /** Once per change of the single-target picker's highlighted target (the first valid target when it opens; null when it closes). The combat camera listens; a world marker can too. */
    UPROPERTY(BlueprintAssignable, Category = "Combat Command Menu|Events")
    FOnCommandMenuTargetHighlighted OnTargetHighlighted;

    /** Highlight Target in the open single-target picker (a target button's hover or focus). */
    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu")
    void HighlightTarget(AActor *Target);

    /** Highlight the next (Direction > 0) or previous (< 0) target, wrapping (wor.Camera.TargetCycle). */
    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu")
    void CycleHighlightedTarget(int32 Direction);

    /** The highlighted target, or null when no single-target picker is open. */
    UFUNCTION(BlueprintPure, Category = "Combat Command Menu")
    AActor *GetHighlightedTarget() const { return HighlightedTarget.Get(); }

    int32 GetHighlightTargetCount() const { return HighlightTargets.Num(); }
    const TArray<TWeakObjectPtr<AActor>> &GetHighlightTargets() const { return HighlightTargets; }

    // D-266
    AActor *GetLastAttackTarget(const AActor *Fighter) const;

    // Q-613
    int32 GetStickyInfusionLevel(const AActor *Fighter) const;
    bool IsStickyInfusionDropped() const { return bStickyInfusionDropped; }

    UFUNCTION(BlueprintPure, Category = "Combat Command Menu")
    bool IsOpen() const { return bIsOpen; }

    UFUNCTION(BlueprintPure, Category = "Combat Command Menu")
    bool IsAtMainMenu() const { return CurrentDepth == ECombatMenuDepth::Main; }

    // D-263
    bool IsPositionPickerOpen() const { return CurrentDepth == ECombatMenuDepth::Submenu && ActiveSubmenuType == EPieMenuCategory::MoveRow; }
    // S-89: a Skills, Items or weapon list (not the Position picker)
    bool IsListOpen() const { return CurrentDepth == ECombatMenuDepth::Submenu && ActiveSubmenuType != EPieMenuCategory::MoveRow; }
    // D-270
    bool IsSingleTargetPickerOpen() const;

    // S-70 (D-302): the list's equipment tabs (Abilities: each weapon; spells: the schools or Broken Darkness pools); empty below two
    TArray<FText> GetViewTabs() const;
    int32 GetActiveTab() const { return ActiveTab; }
    /** LB / RB in a list: the previous / next tab, wrapping; false where the list has no tabs. */
    bool SwitchTab(int32 Direction);

    // D-263
    TArray<FPieMenuButtonData> BuildPositionButtons() const;

    UFUNCTION(BlueprintPure, Category = "Combat Command Menu")
    const FCombatCapabilities &GetCurrentCapabilities() const { return CurrentCapabilities; }

    /** Get the actor whose menu is currently open (or null if closed). */
    UFUNCTION(BlueprintPure, Category = "Combat Command Menu")
    AActor *GetCurrentActor() const { return CurrentActor.Get(); }

    /** The infusion level the open target picker will stamp on the action (0..2). The menu owns it; the actor's InfusionVFXComponent only shows it. */
    UFUNCTION(BlueprintPure, Category = "Combat Command Menu")
    int32 GetPendingInfusionLevel() const { return PendingInfusionLevel; }

    // D-260
    FText GetViewTitle() const;

    // D-229
    static FText GetTargetDisplayName(const AActor *Target);

    static FText MakeInfusedActionName(const FText &Action, const FText &Source);
    static FText MakeInfusionButtonName(const FText &Source, bool bChooseElement);

    // D-268
    FTargetPanelView GetTargetPanel() const;

    // D-268
    void PickTargetPanelChoice(ETargetPanelChoice Line, int32 Index);

    FInfusionCostPreview GetTargetStepCostPreview() const;

    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu|Debug",
              meta = (DevelopmentOnly))
    void DebugLogCapabilities() const;

    /** Call this to re-broadcast the current main menu buttons — use when a widget binds late */
    UFUNCTION(BlueprintCallable, Category = "Combat Command Menu")
    void RefreshMenu();

    // D-163
    static TArray<FPieMenuButtonData> BuildSchoolButtons(const TArray<USpellData *> &Spells);

    void HandleFreeCommandApplied(AActor *Actor, ECombatFreeCommand Command);

private:
    bool SendFreeCommandToServer(ECombatFreeCommand Command);

    UPROPERTY()
    TWeakObjectPtr<class ACombatOrchestrator> CurrentOrchestrator;

    UFUNCTION()
    void HandlePlayerActionRequested(AActor *Actor);

    UFUNCTION()
    void HandleActionExecuted(AActor *Actor, const struct FActionResult &Result);

    FCombatCapabilities CurrentCapabilities;
    ECombatMenuDepth CurrentDepth = ECombatMenuDepth::Closed;
    bool bIsOpen = false;
    EPieMenuCategory ActiveSubmenuSource = EPieMenuCategory::None;
    /** D-301: the Broken Darkness pool tab open (None on a school), carried into the cast as FAction::BDCastPool. */
    ESpellElement ActiveBDPool = ESpellElement::None;

    EPieMenuCategory ActiveSubmenuType = EPieMenuCategory::None;
    EPieMenuCategory PendingActionCategory = EPieMenuCategory::None;
    FText PendingActionLabel;
    FString PendingActionID;
    TWeakObjectPtr<UObject> PendingActionData;
    int32 PendingActionDataIndex = -1;
    CommandMenuRules::ERestoreNeed PendingRestoreNeed = CommandMenuRules::ERestoreNeed::None;
    ETargetType PendingTargetType = ETargetType::Enemy;
    ETargetType ResolvedTargetType = ETargetType::Enemy;
    ETargetCount PendingTargetCount = ETargetCount::Single;
    ETargetCount ResolvedTargetCount = ETargetCount::Single;
    int32 PendingInfusionLevel = 0;
    // D-268
    ETargetPanelLine OpenTargetPanelLine = ETargetPanelLine::None;
    bool CanChooseInfusionElement() const;
    bool CanInfusePendingAction() const;
    void BroadcastAfterWeaponSwitch();
    ECombatMenuDepth DepthBeforeTargetSelection = ECombatMenuDepth::Main;
    TWeakObjectPtr<AActor> CurrentActor;

    void BroadcastMenuDepthIfChanged();
    int32 BroadcastMenuDepth = CommandMenuRules::MAIN_MENU_DEPTH;

    void RefreshTargetHighlight();
    void SetHighlightedTarget(AActor *Target);
    int32 IndexOfHighlightTarget(const AActor *Target) const;
    TArray<TWeakObjectPtr<AActor>> HighlightTargets;
    TWeakObjectPtr<AActor> HighlightedTarget;
    // D-266
    TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<AActor>> LastAttackTargets;
    // Q-613
    struct FStickyInfusion
    {
        bool bHasSource = false;
        EInfusionSourceOption Source = EInfusionSourceOption::None;
        bool bIce = false;
        int32 Level = 0;
    };
    TMap<TWeakObjectPtr<const AActor>, FStickyInfusion> StickyInfusions;
    bool bStickyInfusionDropped = false;
    void ApplyStickyInfusion(UInfusionVFXComponent &VFX);
    void RememberStickyInfusion();

    TWeakObjectPtr<UBrokenDarknessManager> BoundBDManager;

    TArray<FPieMenuButtonData> BuildMainMenuButtons() const;
    // D-258a, D-260
    TArray<FPieMenuButtonData> BuildSkillKindButtons() const;
    void OpenSkills();
    void OpenSkillKinds();
    bool BroadcastCurrentSubmenu();

    FPieMenuButtonData CreateAttackButton() const;
    FPieMenuButtonData CreateAbilitiesButton() const;
    FPieMenuButtonData CreateResonateWeaponButton() const;
    FPieMenuButtonData CreateRefractionsButton() const;
    FPieMenuButtonData CreateBreakthroughButton() const;
    FPieMenuButtonData CreateResonateRingButton() const;
    FPieMenuButtonData CreateItemsButton() const;
    FPieMenuButtonData CreateSwitchWeaponButton() const;
    // D-091
    FPieMenuButtonData CreateFleeButton() const;
    // D-026
    // OBSOLETE (B-346): the main menu no longer adds this button; seats are fixed for the fight (Q-21-audit, PA-13).
    FPieMenuButtonData CreateHandToAIButton() const;
    bool CanHandToAI() const;
    // D-190
    void NoteTurnActivity() const;
    // D-096
    // OBSOLETE (B-588): the main menu shows Position (CreatePositionButton) instead; kept until PIE.
    FPieMenuButtonData CreateMoveRowButton(bool bForward) const;
    // D-263
    FPieMenuButtonData CreatePositionButton() const;
    // ET-19
    void GreyIfTurnSwitchUsed(FPieMenuButtonData &Button) const;
    FPieMenuButtonData CreateSwitchRingButton() const;
    FPieMenuButtonData CreateDefendButton() const;
    FPieMenuButtonData CreateEndTurnButton() const;
    void ShowActionCost(FPieMenuButtonData &Button) const;
    FText GetNotEnoughEPReason(const FAction &Action) const;
    void GreyTargetsShortOfEP(TArray<FPieMenuButtonData> &Buttons) const;

    TArray<FPieMenuButtonData> BuildSpellSubmenu(EPieMenuCategory Source) const;
    TArray<FPieMenuButtonData> BuildAbilitySubmenu() const;
    TArray<FPieMenuButtonData> BuildAbilityButtonsFrom(const TArray<UAbilityData *> &Abilities) const;
    TArray<FPieMenuButtonData> BuildSpellButtons(const TArray<USpellData *> &Spells,
                                                 EPieMenuSpellSchool School, ESpellElement BDPool = ESpellElement::None) const;
    /** The school buttons, or a Broken Darkness caster's pool tabs on Refractions (D-301 point 3). */
    TArray<FPieMenuButtonData> BuildSpellGroupButtons(EPieMenuCategory Source) const;
    TArray<FPieMenuButtonData> BuildBDPoolButtons() const;
    TArray<FPieMenuButtonData> BuildItemsSubmenu() const;

    void OpenAbilitySubmenu();
    void OpenSpellSubmenu(EPieMenuCategory Source);
    // S-70
    int32 ActiveTab = 0;
    TArray<FText> GetAbilityTabs() const;
    /** The open spell kind's school or pool buttons, the tabs' sources (no Back, no "No spells"). */
    TArray<FPieMenuButtonData> GetSpellTabs() const;
    void OpenSpellTab(const FPieMenuButtonData &Tab);
    void ExecuteSwitchWeapon();
    void ExecuteMoveRow(bool bForward); // OBSOLETE (B-588): ExecuteMoveToRow; kept until PIE
    void OpenPositionPicker();
    void ExecuteMoveToRow(ECombatRow Row);
    void ExecuteSwitchRing();
    void OpenItemsSubmenu();

    void OpenTargetSelection(EPieMenuCategory ActionCategory, const FPieMenuButtonData &ActionButton, ETargetType TargetType, ETargetCount TargetCount);
    TArray<FPieMenuButtonData> BuildTargetCategoryButtons() const;
    void ExitTargetSelectionToActionMenu();
    TArray<FPieMenuButtonData> BuildTargetButtons(const TArray<AActor *> &Targets) const;
    TArray<FPieMenuButtonData> BuildGroupTargetButtons(ETargetType TargetType, const TArray<AActor *> &Targets) const;

    void AppendInfusionControls(TArray<FPieMenuButtonData> &Buttons) const;
    TArray<FPieMenuButtonData> RebuildCurrentPicker() const;
    TArray<AActor *> ResolveTargets(ETargetType TargetType) const;

    // D-253
    bool IsPendingItemRevive() const;
    void ConfirmActionWithTarget(AActor *SelectedTarget);
    void ConfirmActionWithTargets(const TArray<AActor *> &SelectedTargets);

    FAction BuildActionFromButton(const FPieMenuButtonData &ButtonData) const;
    friend class FCommandMenuKeysSpec;
    ESpellSource MapCategoryToSpellSource(EPieMenuCategory SubmenuCategory) const;
    void SubmitConfirmedAction(const FPieMenuButtonData &ButtonData);

    ULoadoutComponent *GetLoadoutComponent() const;
    FLinearColor GetElementColor(int32 ElementIndex) const;
    class UInfusionVFXComponent *GetInfusionVFXComponent() const;
    FText GetInfusionSourceName(int32 SourceIndex) const;
    // ED-51, D-174
    TArray<TArray<int32>> GetInfusionElementGroups() const;
    static int32 FindInfusionElementGroup(const TArray<TArray<int32>> &Groups, int32 SourceIndex);
    FText GetInfusionElementGroupName(const TArray<int32> &Group) const;
    FText GetCurrentInfusionSourceName() const;
    // D-001, D-023
    bool IsCurrentActorStunned() const;
    bool IsInfusionLockedForPendingAction() const;
    void SetPendingInfusionLevel(int32 Level);

    void RebuildCapabilities();

    void RebroadcastCurrentView();

    void BindBDAbsorptionDelegate();
    void UnbindBDAbsorptionDelegate();

    /** OnAlignmentChanged handler — rebuilds capabilities and re-broadcasts. */
    UFUNCTION()
    void HandleBDAlignmentChanged(AActor *Actor, ESpellElement OldElement, ESpellElement NewElement);
};

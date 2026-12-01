// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Styling/SlateBrush.h"
#include "CharacterPanelWidget.generated.h"

class AActor;
class UCharacterData;
class UCharacterDataComponent;
class ULoadoutComponent;
class UWeaponData;
class UImage;
class USkillEffectManager;
class UStatusBuildupManager;
class UProgressBar;
class UTextBlock;
class UVerticalBox;
class UBrokenDarknessManager;
struct FActiveSkillEffect;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPanelHovered, bool, bIsHovered);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPanelClicked);

/** What a panel instance is currently showing (Arc 1.5b unification). */
UENUM(BlueprintType)
enum class EPanelDisplayMode : uint8
{
	/** Ghost slot — no character. */
	Vacant,
	/** Static template data from a UCharacterData asset — no actor, no delegates. */
	Roster,
	/** Full live combat panel bound to a spawned actor (InitialiseForActor). */
	Live
};

/**
 * UCharacterPanelWidget
 *
 * Native C++ base for WBP_CharacterPanel. One panel per character.
 *
 * Displays: HP/EP/Status bars (with text), name/class/element, world stats,
 *           buff/debuff text list.
 *
 * State sources:
 *   - HP/EP            -> UCharacterDataComponent::OnHPChanged / OnEPChanged
 *   - Status buildup   -> UStatusBuildupManager::OnStatusBuildupChanged
 *   - Buffs/debuffs    -> USkillEffectManager::OnEffectApplied / Removed / DurationChanged
 *   - Death            -> UCharacterDataComponent::OnDied
 *
 * Lifecycle: Spawned by UCombatHUD as a standalone viewport widget
 * (or by debug spawn), given an actor via InitialiseForActor.
 */
UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UCharacterPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UCharacterPanelWidget(const FObjectInitializer &ObjectInitializer);

	/** Bind to actor's CharacterDataComponent and SkillEffectManager. */
	UFUNCTION(BlueprintCallable, Category = "Character Panel")
	void InitialiseForActor(AActor *InActor);

	/** Roster mode: static template text from the asset alone — no actor, no delegate binds, bBound stays false. bIsLeader suffixes the name with " (You)" — slot 0 is the player per the design lock.
	 *  S-24: InMaxHP / InMaxEP are the member's shown max (WoRLevelDrops::GetShownPools); 0 reads the asset's formula. */
	UFUNCTION(BlueprintCallable, Category = "Character Panel")
	void InitialiseForData(UCharacterData *Data, bool bIsLeader, int32 InCurrentHP = -1, int32 InCurrentEP = -1, bool bInBrokenDarkness = false,
						   int32 InMaxHP = 0, int32 InMaxEP = 0);

	/** Ghost slot: "Empty" name, everything else blank/collapsed, portrait
	 *  placeholder dimmed to GhostAlpha. */
	UFUNCTION(BlueprintCallable, Category = "Character Panel")
	void SetVacant();

	/** What this panel is currently showing. */
	UFUNCTION(BlueprintPure, Category = "Character Panel")
	EPanelDisplayMode GetDisplayMode() const { return DisplayMode; }

	/** Unbind delegates. Called by HUD root or on destruct. */
	UFUNCTION(BlueprintCallable, Category = "Character Panel")
	void TeardownPanel();

	/** Returns the actor this panel represents. Null if torn down. */
	UFUNCTION(BlueprintPure, Category = "Character Panel")
	AActor *GetBoundActor() const { return BoundActor.Get(); }

	UPROPERTY(BlueprintAssignable, Category = "Character Panel|Events")
	FOnPanelHovered OnPanelHovered;

	UPROPERTY(BlueprintAssignable, Category = "Character Panel|Events")
	FOnPanelClicked OnPanelClicked;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void BeginDestroy() override;

	virtual void NativeOnMouseEnter(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UProgressBar *HPBar;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UTextBlock *HPText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UProgressBar *EPBar;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UTextBlock *EPText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UProgressBar *StatusBar;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UTextBlock *StatusText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UTextBlock *NameText;

	/** Roster/hub portrait. Combat WBPs may omit it — the ref no-ops null. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UImage> PortraitImage;

	/** PortraitImage opacity in the Vacant ghost state. WBP-tunable; default
	 *  from PanelGhostConstants (ported from the deleted PartyMemberCardWidget). */
	UPROPERTY(EditDefaultsOnly, Category = "Character Panel", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float GhostAlpha;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UTextBlock *ClassElementText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UTextBlock *WorldStatsText;

	/** Container for active skill-effect rows. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UVerticalBox *EffectsList;

	UFUNCTION()
	void HandleHPChanged(int32 CurrentHP, int32 MaxHP);
	/** The Combat Tier on the class line follows gear and skill changes. */
	UFUNCTION()
	void HandleLoadoutChanged(int32 NewLoadoutIndex);
	UFUNCTION()
	void HandleActiveWeaponChanged(UWeaponData *NewWeapon);
	UFUNCTION()
	void HandleEPChanged(int32 CurrentEP, int32 MaxEP);
	UFUNCTION()
	void HandleStatusBuildupChanged(AActor *Target, float Current, float Max, ESpellElement PendingElement, AActor *Source);
	UFUNCTION()
	void HandleEffectApplied(AActor *Target, const FActiveSkillEffect &Effect);
	UFUNCTION()
	void HandleEffectRemoved(AActor *Target, const FActiveSkillEffect &Effect);
	UFUNCTION()
	void HandleEffectDurationChanged(AActor *Target, const FActiveSkillEffect &Effect, int32 RemainingTurns);
	/** On a co-op guest, the server's held-effects snapshot arrived for the bound actor. */
	UFUNCTION()
	void HandleHeldSnapshotChanged(AActor *Holder);
	UFUNCTION()
	void HandleDied(AActor *DeadActor);

	/** Called when BD absorption energy changes */
	UFUNCTION()
	void HandleBDEnergyAbsorbed(AActor *Actor, float AmountAbsorbed, ESpellElement AbsorbedElement);

	/** Called when BD enters/exits overload state */
	UFUNCTION()
	void HandleBDOverloadStateChanged(AActor *Actor, bool bIsOverloaded);

	/** Called when a BD's absorption stack count changes (same alignment). */
	UFUNCTION()
	void HandleBDStacksChanged(AActor *Actor, ESpellElement Element, int32 NewStackCount);

	/** Called when a BD's alignment switches (different element absorbed). */
	UFUNCTION()
	void HandleBDAlignmentChanged(AActor *Actor, ESpellElement OldElement, ESpellElement NewElement);

	/** Called when a Darkness character transforms into Broken Darkness. */
	UFUNCTION()
	void HandleBDTransformed(AActor *Actor);

	/** Fills EffectsList each time the effect set changes. */
	UFUNCTION(BlueprintNativeEvent, Category = "Character Panel")
	void RebuildEffectsList(const TArray<FActiveSkillEffect> &ActiveEffects);
	virtual void RebuildEffectsList_Implementation(const TArray<FActiveSkillEffect> &ActiveEffects);

	/**
	 * Called once during InitialiseForActor to populate name/class/element/world stats.
	 * Native default fills NameText, ClassElementText and WorldStatsText; BP may override.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Character Panel")
	void ApplyStaticText();
	virtual void ApplyStaticText_Implementation();

private:
	TWeakObjectPtr<AActor> BoundActor;

	TWeakObjectPtr<UCharacterDataComponent> BoundCharData;
	TWeakObjectPtr<ULoadoutComponent> BoundLoadout;

	TWeakObjectPtr<USkillEffectManager> BoundStatusManager;

	TWeakObjectPtr<UStatusBuildupManager> BoundBuildupManager;

	TWeakObjectPtr<UBrokenDarknessManager> BoundBDManager;
	TWeakObjectPtr<class UWoREffectMirrorComponent> BoundEffectMirror;

	TWeakObjectPtr<class UStatusBarStateComponent> BoundStatusBarState;

	bool bBound = false;

	static constexpr int32 MaxEffectRows = 8;

	/** Native effect rows, spawned once into EffectsList (only when no BP override). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> EffectRowPool;

	void SpawnEffectRowPool();

	EPanelDisplayMode DisplayMode = EPanelDisplayMode::Vacant;

	/** Roster-mode data source — HARD ref, pins the asset like FPartyMember does. */
	UPROPERTY()
	TObjectPtr<UCharacterData> RosterData;

	bool bRosterLeader = false;

	FSlateBrush DefaultPortraitBrush;
	bool bPortraitBrushCached = false;

	void CachePortraitBrushOnce();

	void UpdatePortrait(UCharacterData *Data);

	UCharacterData *GetDisplayData() const;

	void SetRuntimeRowsVisible(bool bVisible);

	void SetVitalsRowsVisible(bool bVisible);

	void SetStatusRowsVisible(bool bVisible);

	void SetWorldStatsRowVisible(bool bVisible);

	void ApplyRosterVitals(UCharacterData *Data, int32 InCurrentHP, int32 InCurrentEP, bool bInBrokenDarkness, int32 InMaxHP, int32 InMaxEP);

	void RefreshEffectsList();
	void SetBarSafe(UProgressBar *Bar, float Percent);
	void SetTextSafe(UTextBlock *Text, const FString &Value);

	void RefreshEnergyBar();

	void ApplyEnergyBarTint();

	void ApplyStatusBarTint(ESpellElement PendingElement, AActor *Source);

	void RefreshEPBarVisibility();
};
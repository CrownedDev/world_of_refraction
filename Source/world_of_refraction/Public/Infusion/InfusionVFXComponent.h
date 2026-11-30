// InfusionVFXComponent.h
// Manages infusion VFX spawning based on weapon's display location setting

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Infusion/EInfusionSourceOption.h"
#include "Infusion/EInfusionDisplayLocation.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Infusion/EChargeInfusionType.h"
#include "Infusion/InfusionLook.h"
#include "Infusion/InfusionLookData.h"
#include "InfusionVFXComponent.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UCharacterDataComponent;
class UCharacterData;
class UWeaponMeshComponent;
class ULoadoutComponent;
/**
 * Infusion VFX Component
 * Spawns infusion VFX at location specified by weapon's InfusionDisplay asset
 * Tints based on active element from selected infusion source
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UInfusionVFXComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UInfusionVFXComponent();

protected:
    virtual void BeginPlay() override;

public:
    UPROPERTY()
    ULoadoutComponent *LoadoutComponent;

    // ==================== CONFIGURATION ====================

    /** Socket name for weapon VFX attachment */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Infusion VFX|Sockets")
    FName WeaponSocket = FName("hand_r");

    /** Socket name for body VFX attachment */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Infusion VFX|Sockets")
    FName BodySocket = FName("pelvis");

    /** Offset for aura VFX (relative to actor root) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Infusion VFX|Sockets")
    FVector AuraOffset = FVector(0.f, 0.f, -90.f);

    /** Niagara parameter name for element color */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Infusion VFX|Parameters")
    FName ColorParameterName = FName("ElementColor");

    /** Niagara parameter name for weapon mesh (for surface sampling) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Infusion VFX|Parameters")
    FName WeaponMeshParameterName = FName("WeaponMesh");

    /** Niagara parameter name for body mesh (for surface sampling) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Infusion VFX|Parameters")
    FName BodyMeshParameterName = FName("BodyMesh");

    // ==================== Spell/Ability Infusion ====================
    /** Set infusion level - scales VFX size (0 = off, 1 = base, 2 = large) */
    UFUNCTION(BlueprintCallable, Category = "InfusionVFX")
    void SetInfusionLevel(int32 Level);

    /** Current infusion level (0/1/2). Read-only accessor for menu/UI. */
    UFUNCTION(BlueprintPure, Category = "Infusion VFX")
    int32 GetCurrentInfusionLevel() const { return CurrentInfusionLevel; }
    /** Cached available sources (read-only). */
    UFUNCTION(BlueprintPure, Category = "Infusion VFX")
    const TArray<EInfusionSourceOption> &GetCachedSources() const { return CachedSources; }

    /** Current cycled index into CachedSources. */
    UFUNCTION(BlueprintPure, Category = "Infusion VFX")
    int32 GetCurrentSourceIndex() const { return CurrentSourceIndex; }

    /** D-271 (B-593): the cached entry at Index is the Ice infusion from its source (each Water source is followed by
     *  its Ice entry, the same source value). */
    bool IsSourceIce(int32 Index) const { return CachedSourceIsIce.IsValidIndex(Index) && CachedSourceIsIce[Index]; }
    bool IsCurrentSourceIce() const { return IsSourceIce(CurrentSourceIndex); }
    bool HasIceEntry() const { return CachedSourceIsIce.Contains(true); }

    /** B-593b: remove every Ice entry (a Deals Ice spell's Water entry already deals Ice). Resets CurrentSourceIndex to 0. */
    void DropIceEntries();

    /** Set source index directly (used when picker pre-selects a spell's intrinsic source). */
    UFUNCTION(BlueprintCallable, Category = "Infusion VFX")
    void SetSourceIndex(int32 Index) { CurrentSourceIndex = FMath::Clamp(Index, 0, FMath::Max(0, CachedSources.Num() - 1)); }

    /** Restrict the current CachedSources to the intersection with Allowed,
     *  preserving the executor-decided order. Resets CurrentSourceIndex to 0.
     *  Used by the menu subsystem when a submenu (e.g. Breakthrough) should
     *  surface only a context-appropriate subset of sources. */
    UFUNCTION(BlueprintCallable, Category = "Infusion VFX")
    void RestrictCachedSources(const TArray<EInfusionSourceOption> &Allowed);

    /** Current infusion level */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "InfusionVFX")
    int32 CurrentInfusionLevel = 0;

    // ==================== PUBLIC API ====================

    /** Activate infusion VFX with specified source */
    UFUNCTION(BlueprintCallable, Category = "Infusion VFX")
    void ActivateInfusion(EInfusionSourceOption Source);

    /** Deactivate infusion VFX */
    UFUNCTION(BlueprintCallable, Category = "Infusion VFX")
    void DeactivateInfusion();

    /** Check if infusion VFX is active */
    UFUNCTION(BlueprintPure, Category = "Infusion VFX")
    bool IsInfusionActive() const { return bIsInfusionActive; }

    /** Get current infusion source */
    UFUNCTION(BlueprintPure, Category = "Infusion VFX")
    EInfusionSourceOption GetCurrentSource() const { return CurrentSource; }

    /** Force refresh VFX (call when weapon changes) */
    UFUNCTION(BlueprintCallable, Category = "Infusion VFX")
    void RefreshVFX();

    /** Cache available sources from character data */
    UFUNCTION(BlueprintCallable, Category = "Debug")
    void CacheAvailableSources();

    /** Cycle to next available source (logs current) */
    UFUNCTION(BlueprintCallable, Category = "Debug")
    void CycleToNextSource();

    /** Activate infusion with current source index */
    UFUNCTION(BlueprintCallable, Category = "Debug")
    void ActivateCurrentSource();

    /** Get display name of current source */
    UFUNCTION(BlueprintPure, Category = "Debug")
    FString GetCurrentSourceName() const;

    // ==================== Spell Infusion ====================
    // OBSOLETE (B-034): bound to the dead UInfusionChargeManager; removed with it in B-034b.
    // The menu drives the level through SetInfusionLevel.
    UFUNCTION()
    void OnChargeLevelChanged(AActor *Actor, int32 OldLevel, int32 NewLevel);

    UFUNCTION()
    void OnChargeComplete(AActor *Actor, EChargeInfusionType ChargeType, EInfusionSourceOption Source, int32 FinalLevel);

    UFUNCTION()
    void OnChargeCancelled(AActor *Actor, int32 LevelAtCancel);

    // ==================== DEBUG ====================

    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Debug")
    void DebugLogVFXState();

    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Debug")
    void DebugActivateWithElement(ESpellElement TestElement);

    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Debug")
    void DebugDeactivate();

    /** Toggle infusion on/off */
    UFUNCTION(BlueprintCallable, Category = "Debug")
    void ToggleInfusion();

    /** Cycle through infusion levels: 0 → 1 → 2 → 0 */
    UFUNCTION(BlueprintCallable, Category = "InfusionVFX")
    void CycleInfusionLevel();

    /** Suppress all activation paths when the pending action is immune to infusion. */
    UFUNCTION(BlueprintCallable, Category = "InfusionVFX")
    void SetImmuneToInfusion(bool bImmune);

    UFUNCTION(BlueprintPure, Category = "InfusionVFX")
    bool IsImmuneToInfusion() const { return bSuppressForImmuneAction; }

    /** Crown 2026-11-24: an attack's or a weapon skill's infusion. Its glow rides the weapon in hand's own mesh,
     *  whatever the display's DisplayLocation says, and follows swaps; a spell's keeps the display's place. */
    void SetWeaponInfusion(bool bWeapon);
    bool IsWeaponInfusion() const { return bWeaponInfusion; }

    /** Crown 2026-11-24: the infused hit deals Ice (a Water infusion on a Deals Ice skill, or an Ice infusion): a Water
     *  glow plays Ice's default glow and colour. Set per action by the executor; the picker clears it. The picker's own
     *  Ice entry (IsCurrentSourceIce) shows Ice too. */
    void SetDealsIce(bool bIce);
    bool DealsIce() const { return bDealsIce; }

    /** The element of the infusion showing now; None with none (and for Physical or Raw). */
    ESpellElement GetActiveElement() const { return bIsInfusionActive ? CurrentElement : ESpellElement::None; }

    /** B-626 (D-277): the look kinds an infusion from Source at Level shows: Source's first, then each other stacked
     *  source's (B-435), each kind once. A kind with no art yet still counts here (it plays nothing until filled). */
    TArray<EInfusionLookKind> GetLookKindsFor(EInfusionSourceOption Source, int32 Level) const;

protected:
    // ==================== CACHED REFERENCES ====================

    UPROPERTY()
    UCharacterDataComponent *CharacterDataComponent;

    UPROPERTY()
    USkeletalMeshComponent *OwnerMesh;

    UPROPERTY()
    UWeaponMeshComponent *WeaponMeshComponent;

    UPROPERTY()
    UNiagaraComponent *ActiveVFXComponent;

    // ==================== STATE ====================

    UPROPERTY()
    EInfusionSourceOption CurrentSource = EInfusionSourceOption::None;

    UPROPERTY()
    ESpellElement CurrentElement = ESpellElement::None;

    UPROPERTY()
    bool bIsInfusionActive = false;

    UPROPERTY()
    TArray<EInfusionSourceOption> CachedSources;

    /** Parallel to CachedSources: true for a Water source's Ice entry (B-593). */
    UPROPERTY()
    TArray<bool> CachedSourceIsIce;

    UPROPERTY()
    int32 CurrentSourceIndex = 0;

    UPROPERTY()
    bool bSuppressForImmuneAction = false;

    bool bWeaponInfusion = false;

    bool bDealsIce = false;

    /** B-626: the other stacked sources' looks (a ring flame, an aura, a weapon glow), beside ActiveVFXComponent. */
    UPROPERTY()
    TArray<TObjectPtr<UNiagaraComponent>> StackLookComponents;

    /** B-626c: a look showing from look data, and what it plays. */
    struct FPlacedLook
    {
        FInfusionLookPlace Place;
        ESpellElement Element = ESpellElement::None;
        bool bIce = false;
    };

    /** B-626c: the looks from look data (held by ActiveVFXComponent / StackLookComponents); they play their own level
     *  and colours (InfusionLook::ApplyPlace), not the glow's. */
    TMap<UNiagaraComponent *, FPlacedLook> PlacedLooks;

    // ==================== INTERNAL ====================

    /** B-626: an infusion's stack, Source first (UActionExecutor::GetSameElementInfusionSources). */
    TArray<EInfusionSourceOption> ResolveShownStack(EInfusionSourceOption Source, int32 Level) const;

    /** B-626c: Kind's look for this character: its picked look's place (UPoolSubsystem), else the default look's
     *  (UImpactVisualDefaults::DefaultInfusionLooks); unset for none or no element. B-654 bRaw: the Raw default's
     *  (DefaultRawInfusionLook), unset while none is set. */
    FInfusionLookPlace ResolveLookPlace(EInfusionLookKind Kind, ESpellElement Element, bool bIce, bool bRaw = false) const;

    /** B-626c: Place's effect at Kind's place (the weapon in hand, the hand bone, the body), world-up when it asks.
     *  Null when there's nowhere to attach it. */
    UNiagaraComponent *SpawnPlace(EInfusionLookKind Kind, const FInfusionLookPlace &Place) const;

    /** B-626: Kind's look where that kind shows: its look data (B-626c), else the default look set
     *  (UImpactVisualDefaults::GetInfusionLookVFX) at the weapon in hand, the adapter's finger, the body. Null when the
     *  kind has no art or no place to attach. */
    UNiagaraComponent *SpawnLook(EInfusionLookKind Kind, ESpellElement Element, bool bRaw, bool bIce);

    /** Every look showing (the picked source's and the stack's). */
    void ForEachLook(TFunctionRef<void(UNiagaraComponent &)> Visit) const;

    /** The weapon meshes were rebuilt (a swap): a weapon glow moves onto the new piece. */
    void HandleWeaponMeshRebuilt();

    /** Re-spawn the glow where it belongs now, keeping its level's scale. */
    void RespawnKeepingLevel();

    /** Spawn VFX at location specified by weapon's display data */
    void SpawnVFX(UNiagaraSystem *VFXSystem, EInfusionDisplayLocation Location);

    /** Destroy active VFX */
    void ClearVFX();

    /** Apply element color to active VFX */
    void ApplyColorToVFX(FLinearColor Color);

    /** Pass mesh reference to Niagara for surface sampling */
    void SetMeshParameterForLocation(EInfusionDisplayLocation Location);

    /** Get current weapon's VFX data */
    UCharacterData *GetActiveCharacterData() const;

    /** Get element from ActionExecutor based on source */
    ESpellElement GetElementForSource(EInfusionSourceOption Source) const;

    /** Get color for element */
    FLinearColor GetElementColor(ESpellElement Element) const;

    /** The level's size, brightness and InfusionLevel parameter on the active glow (DA_ImpactVisualDefaults' level table). */
    void ApplyLevelToVFX();

    /** The glow's tint before the level brightens it. */
    FLinearColor CurrentGlowColor = FLinearColor::White;

    /** Niagara parameter name for scale (the level's Size) */
    FName ScaleParameterName = TEXT("Scale_All");

    /** Niagara int user parameter carrying the infusion level (0/1/2) */
    FName InfusionLevelParameterName = TEXT("InfusionLevel");
};
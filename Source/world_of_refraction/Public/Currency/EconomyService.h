// EconomyService.h
// Cross-system orchestrator for the dismantle / purchase economy. A GameInstanceSubsystem
// (matches the DamageCalculator / ActionExecutor pattern per CLAUDE.md) so it can be reached
// globally and coordinate an owner's inventory <-> wallet WITHOUT coupling those components to
// each other — it resolves both off the owner actor via FindComponentByClass and drives them.
//
// Yield math + essence-type resolution live in the stateless EconomyYield helper; this service
// owns the orchestration (authority gate, availability check, remove-then-grant ordering).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Merchant/MerchantData.h"
#include "Currency/CurrencyTypes.h"
#include "Character/EWorldPillar.h"
#include "EconomyService.generated.h"

class AActor;
class UCrystalInventoryComponent;
class UCurrencyComponent;
class UInventoryComponent;
class UEvolutionInventoryComponent;
class ULoadoutComponent;
class USpellData;
class UAbilityData;
class USkillDataBase;
class UWeaponData;

struct FCrystalMergePlan
{
    static constexpr int32 TIER_COUNT = static_cast<int32>(EItemTier::S_Tier) + 1;
    int32 Uses[TIER_COUNT] = {};
    // ER-28
    TArray<EItemTier> Change;
    int32 Price = 0;
    ECurrencyType Pays = ECurrencyType::Prisms;
};

namespace PurchaseCostBalances
{
    inline constexpr ECurrencyType CHARGED[] = {ECurrencyType::Prisms, ECurrencyType::GearEssence,
                                                ECurrencyType::ElementalEssence, ECurrencyType::PillarEssence};

    inline ECurrencyType PaidFrom(ECurrencyType Listed, ECurrencyType Place)
    {
        return Listed == ECurrencyType::Prisms ? Place : Listed;
    }
}

/** Per-currency cost of a Purchase cart. B-333 (D-125): Prisms + Skill / Elemental / Pillar Essence,
 *  all scalar balances; Typed is OBSOLETE (B-333) and stays empty. Returned by PreviewCartCost so the
 *  shop UI displays exactly what Purchase will charge — one cost source. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FPurchaseCost
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Economy")
    int32 Prisms = 0;

    /** B-550 (D-235): the Dormant Essence line (charged from GearEssence); the name stays for Blueprints. */
    UPROPERTY(BlueprintReadOnly, Category = "Economy")
    int32 SkillEssence = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Economy")
    int32 ElementalEssence = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Economy")
    int32 PillarEssence = 0;

    /** OBSOLETE (B-333): nothing fills it now (D-125). Delete in the sweep (D-124). */
    UPROPERTY(BlueprintReadOnly, Category = "Economy")
    TMap<EEssenceType, int32> Typed;

    // OBSOLETE (B-333).
    void AddTyped(EEssenceType Type, int32 Amount) { Typed.FindOrAdd(Type) += Amount; }

    int32 Get(ECurrencyType Currency) const
    {
        switch (Currency)
        {
        case ECurrencyType::Prisms: return Prisms;
        case ECurrencyType::GearEssence:
        case ECurrencyType::SkillEssence: return SkillEssence;
        case ECurrencyType::ElementalEssence: return ElementalEssence;
        case ECurrencyType::PillarEssence: return PillarEssence;
        default: return 0;
        }
    }

    void AddEssence(ECurrencyType Currency, int32 Amount)
    {
        switch (Currency)
        {
        case ECurrencyType::GearEssence:
        case ECurrencyType::SkillEssence: SkillEssence += Amount; break;
        case ECurrencyType::ElementalEssence: ElementalEssence += Amount; break;
        case ECurrencyType::PillarEssence: PillarEssence += Amount; break;
        default: break;
        }
    }
};

UCLASS()
class WORLD_OF_REFRACTION_API UEconomyService : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // Q-252
    static bool IsOutOfCombat(const AActor *Owner, const TCHAR *Op);

    /** Dismantle Count crystals/stones of Id from Owner's inventory, granting its essence (B-333: gem Elemental, stone Pillar) per EconomyYield. */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DismantleCrystal(AActor *Owner, const FCrystalId &Id, int32 Count = 1);

    /** Merge crystals/stones UP to a TARGET tier (§4.5, value-based): produce 1 of {Type, TargetTier} by consuming same-Type crystals from BELOW it, lowest-first, until their summed F-unit value (GetCrystalValue) meets-or-exceeds the target's value. (ER-28, Q-177) */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool MergeCrystals(AActor *Owner, ECrystalType Type, EItemTier TargetTier);

    static FText GetMergeRefusal(AActor *Owner, ECrystalType Type, EItemTier TargetTier, FCrystalMergePlan *OutPlan = nullptr);

    /** Dismantle the owned WEAPON instance identified by PersistentID, granting GEAR essence (weapons/rings → Gear, per category routing). */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DismantleWeapon(AActor *Owner, FGuid PersistentID);

    /** Dismantle the owned RING instance by PersistentID → GEAR essence. See DismantleWeapon. */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DismantleRing(AActor *Owner, FGuid PersistentID);

    /** D-016: the confirm text to show before dismantling an EQUIPPED weapon or ring: which loadouts hold it, that its upgrades are lost, and (non-Caster) that the character can't fight when the active loadout is left with no gear. */
    UFUNCTION(BlueprintPure, Category = "Economy")
    static FText GetDismantleWarning(const AActor *Owner, FGuid PersistentID);

    /** The owner keeps one copy of a weapon or ring. (D-115, Q-319, Q-366) */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool ResolveDuplicate(AActor *Owner, FGuid WeakerID, bool bConvertToGold);

    /** B-319 (Q-319): Gold for converting a duplicate of this tier (half its buy price). */
    UFUNCTION(BlueprintPure, Category = "Economy")
    static int32 GetDuplicateGoldForTier(EItemTier Tier);

    // D-177, Q-445

    /** What a vendor pays for one item of this tier: half its buy price, the duplicate convert's rule (Q-319). */
    UFUNCTION(BlueprintPure, Category = "Economy")
    static int32 GetSellPriceForTier(EItemTier Tier) { return GetDuplicateGoldForTier(Tier); }

    /** A vendor buys the owned weapon or adapter PersistentID: it leaves every loadout and the owned list, then the place's currency is paid (GetPlaceCurrency). */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool SellGear(AActor *Owner, FGuid PersistentID);

    bool SellCrystal(AActor *Owner, const FCrystalId &Id, int32 Count = 1);

    // Q-366, ER-21, D-159
    static ECurrencyType GetPlaceCurrency(const UObject *WorldContext);

    /** Dismantle the owned EVOLUTION instance by InstanceID (NOT PersistentID — evolution identity). (D-125) */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DismantleEvolution(AActor *Owner, FGuid InstanceID);

    /** Player-initiated "remove primary evolution → destroy + dust" (the Spiritualist action; NPC gating is the UI layer). */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool RemovePrimaryEvolution(AActor *Owner);

    /** Dismantle a known SPELL, granting SKILL essence (abilities/spells → Skill, per category routing — NOT Gear). */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DismantleSpell(AActor *Owner, USpellData *Spell);

    /** Dismantle a known ABILITY → SKILL essence. See DismantleSpell. */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DismantleAbility(AActor *Owner, UAbilityData *Ability);

    /**
     * Buy a CART of merchant stock into Owner's inventory in ONE atomic, all-or-nothing
     * transaction — the single spend-side entry point for every sellable type (weapon, ring,
     * spell, ability, evolution, crystal). Replaces the old per-type PurchaseWeapon/PurchaseSpell.
     *
     * Flow: resolve components (authority-gated) → VALIDATE up-front (per-entry cost +
     * cumulative-per-type grant capacity) → CanAfford EVERY currency once → Spend once → grant
     * loop. Capacity + affordability are fully pre-validated, so the grant loop cannot fail on
     * valid stock; a defensive grant failure rolls back every grant and refunds every currency.
     *
     * Per-type cost (symmetric with the dismantle yield):
     *   - Weapon / Ring : (Prisms base by tier + attached-item surcharge) × Count. Attachment:
     *                     crystal/stone → its tier base; evolution → 2× its tier base; fusion →
     *                     1.5× summed half bases. Gear carries no skills, so none are priced
     *                     (B-518, D-224). WeaponAttack is never priced (weapon identity).
     *                     [quality is the C placeholder until shop-roll]
     *   B-333 (D-125, Q-333): essence @ tier is the TYPED_ESSENCE_BUY row.
     *   - Spell         : Prisms base + 50×Σ scaling-grade + Skill @ tier + Elemental @ tier (any
     *                     element but None; Generic counts — Quartz folded into Elemental).
     *   - Ability       : Prisms base + Skill @ tier (abilities carry no element).
     *   - Evolution     : 2× Prisms base (premium item class) + Elemental @ tier + ½ that again.
     *   - Crystal       : (Prisms base + its essence @ tier) × Count — a gem Elemental, a
     *                     stone Pillar (EconomyYield::GetCrystalEssence).
     *
     * Count is honoured for weapons / rings / crystals; clamped to 1 for spells / abilities /
     * evolutions (spells/abilities can't be owned twice; evolution is per-instance). Buying a
     * spell/ability already owned — or duplicated within the cart — fails the whole purchase.
     *
     * Server-authoritative. Returns false (spending nothing) if: Owner null / no authority; Items
     * empty; a required component is missing; an entry is empty / not a sellable type / already
     * owned; cumulative capacity is exceeded for any type; or any currency is short.
     */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool Purchase(AActor *Owner, const TArray<FMerchantStockEntry> &Items);

    // D-111, D-117, Q-316, D-115, D-097, Q-323, Q-321, Q-316b
    bool PurchaseFor(AActor *Payer, FName ForKey, const TArray<FMerchantStockEntry> &Items);

    FText GetPurchaseRefusal(AActor *Payer, FName ForKey, const TArray<FMerchantStockEntry> &Items);

    static FText GetAffordRefusal(AActor *Owner, const FPurchaseCost &Cost);

    /** Price a cart WITHOUT purchasing — the exact per-currency totals Purchase would charge (same shared builder, so shop-UI display and the charge can never drift). */
    UFUNCTION(BlueprintPure, Category = "Economy")
    FPurchaseCost PreviewCartCost(const TArray<FMerchantStockEntry> &Items) const;

    /** Buy +1 World Stat point in Pillar for Owner (§7 C4). */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool BuyWorldStat(AActor *Owner, EWorldPillar Pillar);

    /** Tier-up the owned WEAPON instance identified by PersistentID by ONE step, writing its INSTANCE tier (Entry.Tier) — the first thing that WRITES the per-instance tier, so the leveled weapon immediately dismantles for more, gets bigger loadout budgets, and hits harder / wears differently in combat (all downstream reads already use instance tier). (Q-333) */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool LevelUpWeapon(AActor *Owner, FGuid PersistentID);

    /** Tier-up the owned RING instance by PersistentID by one step → writes Entry.Tier. See LevelUpWeapon. */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool LevelUpRing(AActor *Owner, FGuid PersistentID);

    /** Tier-up an owned EVOLUTION instance by one step → writes the FEvolutionInventoryEntry.Tier on UEvolutionInventoryComponent (identity is InstanceID, not PersistentID). (Q-333) */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool LevelUpEvolution(AActor *Owner, FGuid InstanceID);

    /** Tier-up an owned SPELL by one step → writes the caster's FSpellInstance.Tier. (Q-333) */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool LevelUpSpell(AActor *Owner, const USpellData *Spell);

    /** Tier-up an owned ABILITY by one step → writes the owned FAbilityInstance.Tier. Skill-essence
     *  twin of LevelUpSpell (asset-keyed; basic attacks aren't owned, so they reject). */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool LevelUpAbility(AActor *Owner, const UAbilityData *Ability);

    bool LevelUpPoolSkill(AActor *Owner, FName CharacterKey, const USkillDataBase *Skill);

    /** Tier-DOWN the owned WEAPON instance by ONE step (the inverse of LevelUpWeapon — Face C respec). */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DowngradeWeapon(AActor *Owner, FGuid PersistentID);

    /** Tier-down the owned RING instance by one step (Gear refund). See DowngradeWeapon. */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DowngradeRing(AActor *Owner, FGuid PersistentID);

    /** Tier-down the owned EVOLUTION instance by one step (Gear refund; identity is InstanceID). */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DowngradeEvolution(AActor *Owner, FGuid InstanceID);

    /** Tier-down an owned SPELL by one step (Skill refund; asset-keyed). See DowngradeWeapon. */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DowngradeSpell(AActor *Owner, const USpellData *Spell);

    /** Tier-down an owned ABILITY by one step (Skill refund; asset-keyed). */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool DowngradeAbility(AActor *Owner, const UAbilityData *Ability);

    /** Read-only economy snapshot for Owner: authority, the economy-relevant component checklist (Currency / CrystalInventory / Inventory / EvolutionInventory / Loadout — a missing one is the usual reason a Dismantle / Level / Downgrade returns false), and the full wallet (via UCurrencyComponentDebug::GetWalletString). */
    UFUNCTION(BlueprintPure, Category = "Economy|Debug")
    FString GetEconomyString(AActor *Owner) const;

    /** Log + on-screen GetEconomyString(Owner). */
    UFUNCTION(BlueprintCallable, Category = "Economy|Debug")
    void PrintEconomy(AActor *Owner) const;

private:
    bool PurchaseImpl(AActor *Owner, const TArray<FMerchantStockEntry> &Items, FName SkillReceiver, FText *OutRefusal = nullptr, bool bCheckOnly = false);

    bool PurchaseForImpl(AActor *Payer, FName ForKey, const TArray<FMerchantStockEntry> &Items, FText *OutRefusal, bool bCheckOnly);

    template <class TEntry>
    bool DismantleOwnedGear(AActor *Owner, FGuid PersistentID, const TCHAR *Verb);
    template <class TEntry>
    bool LevelUpOwnedGear(AActor *Owner, FGuid PersistentID, const TCHAR *Verb);
    template <class TEntry>
    bool DowngradeOwnedGear(AActor *Owner, FGuid PersistentID, const TCHAR *Verb);

    FPurchaseCost BuildCartCost(const TArray<FMerchantStockEntry> &Items) const;

    // Q-333
    bool TryLevelUpEntry(UCurrencyComponent *Currency, EItemTier &InOutTier,
                         ECurrencyType LevelingEssence = ECurrencyType::GearEssence, bool bHasElement = false) const;

    bool TryDowngradeEntry(UCurrencyComponent *Currency, EItemTier &InOutTier, EItemTier FloorTier,
                           ECurrencyType LevelingEssence = ECurrencyType::GearEssence) const;
};

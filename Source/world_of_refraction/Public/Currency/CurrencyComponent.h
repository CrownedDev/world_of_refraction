// CurrencyComponent.h
// Per-character wallet for the resource economy (Resources_Design.md §1, §15,
// §16). B-333 (D-125): seven scalar balances (Gold, Prisms, Diamond, Gear / Skill / Elemental /
// Pillar Essence) plus the OBSOLETE typed wallet. Was: six currencies (ECurrencyType selectors: Gold, Prisms, Diamond,
// GearEssence, SkillEssence scalars + the typed EssenceTyped FastArray); World
// Stat Points are NOT here (they live on the
// character component — separate build).
//
// Replication-aware from line one (§16.2): SetIsReplicatedByDefault(true) in the
// ctor (the CharacterDataComponent reference omits this — a latent gap; here it
// is set so the component is genuinely network-ready, not just PIE-correct).
// Every Add/Spend is gated by HasServerAuthority() (no-op-safe in PIE-standalone);
// reads are const and ungated. Persistent balances are dual-tagged
// banked by FSavedWallet (D-059) + Replicated; Gold is Replicated only (run-volatile, never banked).
//
// SCOPE SEAM (account-vs-character routing is a LATER step): this component is
// deliberately NOT hard-bound to the pawn. It is a BlueprintSpawnableComponent
// attached in the owner Blueprint, so it can later be owned by APlayerState
// (account scope) or the pawn (character scope) without changing this class.
// Per-currency scope today:
//   - Gold / GearEssence / SkillEssence / EssenceTyped : per-character (run / persistent)
//   - Prisms                   : per-character + account-shareable  (TODO: routing)
//   - Diamond                  : account-wide premium               (TODO: routing)
// TODO(scope-routing): when the PlayerState wiring lands, route Prisms/Diamond
// reads+writes to the account-scoped wallet; leave character-scoped balances here.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Currency/CurrencyTypes.h"
#include "CurrencyComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCurrencyChanged, ECurrencyType, Currency, uint8, SubKey, int32, NewBalance);

UCLASS(ClassGroup = (Economy), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UCurrencyComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCurrencyComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;

    /** Add Amount of Currency. Server-gated; no-op false on client or Amount<=0.
     *  SubKey selects the typed Essence wallet entry (cast EEssenceType);
     *  ignored for scalar currencies. */
    UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
    bool Add(ECurrencyType Currency, int32 Amount, uint8 SubKey = 0);

    /** Spend Amount of Currency. Server-gated; all-or-nothing (returns false and
     *  debits nothing if the balance is insufficient or Amount<=0). */
    UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
    bool Spend(ECurrencyType Currency, int32 Amount, uint8 SubKey = 0);

    /** True iff GetBalance(Currency, SubKey) >= Amount (and Amount>0). */
    UFUNCTION(BlueprintPure, Category = "Economy|Currency")
    bool CanAfford(ECurrencyType Currency, int32 Amount, uint8 SubKey = 0) const;

    /** Current balance. 0 for an absent Dust/Essence key. */
    UFUNCTION(BlueprintPure, Category = "Economy|Currency")
    int32 GetBalance(ECurrencyType Currency, uint8 SubKey = 0) const;

    // D-124
    // OBSOLETE (B-333): the typed-essence helpers below retire with EEssenceType (D-125); nothing in the economy calls them now.

    UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
    bool AddEssenceType(EEssenceType Type, int32 Amount) { return Add(ECurrencyType::EssenceTyped, Amount, static_cast<uint8>(Type)); }

    UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
    bool SpendEssenceType(EEssenceType Type, int32 Amount) { return Spend(ECurrencyType::EssenceTyped, Amount, static_cast<uint8>(Type)); }

    UFUNCTION(BlueprintPure, Category = "Economy|Currency")
    int32 GetEssenceType(EEssenceType Type) const { return GetBalance(ECurrencyType::EssenceTyped, static_cast<uint8>(Type)); }

    /** Single gear-leveling essence (scalar, no sub-key). */
    UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
    bool AddGearEssence(int32 Amount) { return Add(ECurrencyType::GearEssence, Amount); }

    UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
    bool SpendGearEssence(int32 Amount) { return Spend(ECurrencyType::GearEssence, Amount); }

    UFUNCTION(BlueprintPure, Category = "Economy|Currency")
    int32 GetGearEssence() const { return GetBalance(ECurrencyType::GearEssence); }

    /** Single skill-leveling essence (scalar, no sub-key) — mirrors GearEssence; levels
     *  abilities + spells. A later deconstruct faucet will call AddSkillEssence(...). */
    UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
    bool AddSkillEssence(int32 Amount) { return Add(ECurrencyType::SkillEssence, Amount); }

    UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
    bool SpendSkillEssence(int32 Amount) { return Spend(ECurrencyType::SkillEssence, Amount); }

    UFUNCTION(BlueprintPure, Category = "Economy|Currency")
    int32 GetSkillEssence() const { return GetBalance(ECurrencyType::SkillEssence); }

    /** B-333 (D-125): pays for anything with an element (gems, evolutions, elemental spells). */
    UFUNCTION(BlueprintPure, Category = "Economy|Currency")
    int32 GetElementalEssence() const { return GetBalance(ECurrencyType::ElementalEssence); }

    /** B-333 (D-125): pays for stat stones. */
    UFUNCTION(BlueprintPure, Category = "Economy|Currency")
    int32 GetPillarEssence() const { return GetBalance(ECurrencyType::PillarEssence); }

    UPROPERTY(BlueprintAssignable, Category = "Economy|Currency")
    FOnCurrencyChanged OnCurrencyChanged;

    void NotifyChanged(ECurrencyType Currency, uint8 SubKey, int32 NewBalance);

    void CopyBalancesFrom(const UCurrencyComponent &Other);

    /** Log + on-screen dump of the full wallet. */
    UFUNCTION(BlueprintCallable, Category = "Debug", meta = (CallInEditor = "true"))
    void PrintWallet();

protected:
    // D-059

    /** Run currency — temp buffs / consumables only. Never persisted. */
    UPROPERTY(ReplicatedUsing = OnRep_Gold, BlueprintReadOnly, Category = "Economy|Currency")
    int32 Gold = 0;

    /** Hub spend-currency (spells/equipment floors). Account-shareable (TODO routing). */
    UPROPERTY(ReplicatedUsing = OnRep_Prisms, BlueprintReadOnly, Category = "Economy|Currency")
    int32 Prisms = 0;

    /** Account-wide premium currency (TODO routing). */
    UPROPERTY(ReplicatedUsing = OnRep_Diamond, BlueprintReadOnly, Category = "Economy|Currency")
    int32 Diamond = 0;

    /** Single gear-leveling essence (per-character) — scalar, like Prisms/Diamond. Levels weapons + rings. */
    UPROPERTY(ReplicatedUsing = OnRep_GearEssence, BlueprintReadOnly, Category = "Economy|Currency")
    int32 GearEssence = 0;

    /** OBSOLETE (B-550, D-235): stays 0; ECurrencyType::SkillEssence reads and writes GearEssence (Dormant Essence).
     *  Delete with its OnRep in the D-124 sweep. */
    UPROPERTY(ReplicatedUsing = OnRep_SkillEssence, BlueprintReadOnly, Category = "Economy|Currency")
    int32 SkillEssence = 0;

    /** B-333 (D-125): Elemental Essence (per-character scalar). */
    UPROPERTY(ReplicatedUsing = OnRep_ElementalEssence, BlueprintReadOnly, Category = "Economy|Currency")
    int32 ElementalEssence = 0;

    /** B-333 (D-125): Pillar Essence (per-character scalar). */
    UPROPERTY(ReplicatedUsing = OnRep_PillarEssence, BlueprintReadOnly, Category = "Economy|Currency")
    int32 PillarEssence = 0;

    /** B-361b (D-154, Q-361b): Mentor Tokens (the player's own scalar; on the player's wallet). */
    UPROPERTY(ReplicatedUsing = OnRep_MentorTokens, BlueprintReadOnly, Category = "Economy|Currency")
    int32 MentorTokens = 0;

    /** OBSOLETE (B-333). 14 typed-essence wallets (per-character). Not BlueprintReadOnly — FCurrencyArray
     *  is not a BlueprintType; BP access is via GetEssenceType/AddEssenceType/SpendEssenceType. */
    UPROPERTY(Replicated)
    FCurrencyArray EssenceWallet;

    UFUNCTION()
    void OnRep_Gold();

    UFUNCTION()
    void OnRep_Prisms();

    UFUNCTION()
    void OnRep_Diamond();

    UFUNCTION()
    void OnRep_GearEssence();

    UFUNCTION()
    void OnRep_SkillEssence();

    UFUNCTION()
    void OnRep_ElementalEssence();

    UFUNCTION()
    void OnRep_PillarEssence();

    UFUNCTION()
    void OnRep_MentorTokens();

private:
    // obsolete keyed wallet).
    int32 *FindScalar(ECurrencyType Currency);
    const int32 *FindScalar(ECurrencyType Currency) const;

    bool HasServerAuthority() const;

    // Never returns null.
    FCurrencyEntry &FindOrAddEntry(FCurrencyArray &Wallet, uint8 Key);

    int32 GetWalletAmount(const FCurrencyArray &Wallet, uint8 Key) const;
};

// D-125
// OBSOLETE (B-333), kept until the sweep.

#pragma once

#include "CoreMinimal.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "CurrencyTypes.generated.h"

class UCurrencyComponent;

/** Top-level currency selector for the unified Add/Spend/CanAfford/GetBalance API. (D-159, D-058) */
UENUM(BlueprintType)
enum class ECurrencyType : uint8
{
    Gold,      // run-volatile, never banked (Replicated, NOT SaveGame)
    Prisms,       // persistent; account-shareable (routing wired later)
    Diamond,      // persistent; account-wide premium (routing wired later)
    EssenceTyped, // OBSOLETE (B-333): the 14 typed essences retire (D-125). Nothing earns or spends it now; delete in the sweep (D-124).
    GearEssence,  // persistent; per-character; single scalar. B-550 (D-235): Dormant Essence, gear and skills alike
    SkillEssence, // OBSOLETE (B-550, D-235): folded into GearEssence (Dormant Essence); the wallet keeps it there (KeptIn)
    ElementalEssence, // B-333 (D-125): persistent scalar; pays for anything with an element (Quartz folds in) — appended
    PillarEssence,    // B-333 (D-125): persistent scalar; pays for stat stones — appended
    MentorTokens      // B-361b (D-154): persistent scalar, the player's own; earned playing together, spent teaching — appended
};

namespace CurrencyBalances
{
    // D-125, D-235
    inline constexpr ECurrencyType SEVEN[] = {
        ECurrencyType::Gold, ECurrencyType::Prisms, ECurrencyType::Diamond, ECurrencyType::GearEssence,
        ECurrencyType::ElementalEssence, ECurrencyType::PillarEssence};
    // D-154, D-125
    inline constexpr ECurrencyType ALL[] = {
        ECurrencyType::Gold, ECurrencyType::Prisms, ECurrencyType::Diamond, ECurrencyType::GearEssence,
        ECurrencyType::ElementalEssence, ECurrencyType::PillarEssence, ECurrencyType::MentorTokens};

    // D-235
    inline ECurrencyType KeptIn(ECurrencyType Currency)
    {
        return Currency == ECurrencyType::SkillEssence ? ECurrencyType::GearEssence : Currency;
    }
}

/** OBSOLETE (B-333): the 14 typed-essence keys (10 element, 3 pillar, 1 ability) retire (D-125);
 *  Elemental / Pillar / Skill Essence replace them. Kept, unrenumbered, until the sweep (D-124). */
UENUM(BlueprintType)
enum class EEssenceType : uint8
{
    // Element (10)
    Fire, Water, Lightning, Wind, Earth, Light, Darkness, Void, Reality, Generic,
    // Pillar (3)
    Mind, Body, Spirit,
    // Ability (1)
    Ability
};

/** One keyed balance inside a FastArray wallet. Key is a uint8-cast EEssenceType,
 *  disambiguated by the owning FCurrencyArray's WalletType. */
USTRUCT()
struct FCurrencyEntry : public FFastArraySerializerItem
{
    GENERATED_BODY()

    UPROPERTY()
    uint8 Key = 0;

    UPROPERTY()
    int32 Amount = 0;

    void PostReplicatedAdd(const struct FCurrencyArray &InArray);
    void PostReplicatedChange(const struct FCurrencyArray &InArray);
};

/** Replicable wallet: a FastArraySerializer over FCurrencyEntry. Used as the single
 *  typed Essence wallet UPROPERTY on the component. */
USTRUCT()
struct FCurrencyArray : public FFastArraySerializer
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FCurrencyEntry> Items;

    UCurrencyComponent *OwnerComponent = nullptr;
    ECurrencyType WalletType = ECurrencyType::EssenceTyped;

    bool NetDeltaSerialize(FNetDeltaSerializeInfo &DeltaParms)
    {
        return FFastArraySerializer::FastArrayDeltaSerialize<FCurrencyEntry, FCurrencyArray>(Items, DeltaParms, *this);
    }

    void NotifyEntryChanged(uint8 Key, int32 Amount) const;
};

template <>
struct TStructOpsTypeTraits<FCurrencyArray> : public TStructOpsTypeTraitsBase2<FCurrencyArray>
{
    enum
    {
        WithNetDeltaSerializer = true
    };
};

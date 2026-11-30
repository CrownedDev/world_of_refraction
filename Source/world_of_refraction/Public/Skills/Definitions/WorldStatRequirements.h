
#pragma once

#include "CoreMinimal.h"
#include "Character/StatConstants.h"
#include "WorldStatRequirements.generated.h"

class UCharacterData;
class UCharacterDataComponent;

struct WORLD_OF_REFRACTION_API FWorldPillarLevels
{
    int32 Mind = 0;
    int32 Body = 0;
    int32 Spirit = 0;

    static FWorldPillarLevels FromAsset(const UCharacterData &Character);
    static FWorldPillarLevels FromComponent(const UCharacterDataComponent &Component);
};

/**
 * Reusable world stat requirements
 * Embed this in any DataAsset that needs progression gates
 * Eliminates code duplication across Spells, Abilities, Weapons, Items, etc.
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FWorldStatRequirements
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements",
              meta = (ClampMin = "0", ClampMax = "7"))
    int32 RequiredWorldMind = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements",
              meta = (ClampMin = "0", ClampMax = "7"))
    int32 RequiredWorldBody = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements",
              meta = (ClampMin = "0", ClampMax = "7"))
    int32 RequiredWorldSpirit = 0;

    bool MeetsRequirements(const UCharacterData *Character) const;

    bool ExactlyMatchedBy(const UCharacterData *Character) const;

    bool HasRequirements() const
    {
        return RequiredWorldMind > 0 || RequiredWorldBody > 0 || RequiredWorldSpirit > 0;
    }

    FString GetRequirementsSummary(const UCharacterData *Character = nullptr) const;

    int32 GetMinimumRank() const
    {
        return FMath::Max3(RequiredWorldMind, RequiredWorldBody, RequiredWorldSpirit);
    }

    FString GetSimpleString() const;

    int32 GetTotalDeficit(const UCharacterData *Character) const;

    float CalculatePenalty(const UCharacterData *Character) const;

    // D-119
    float GetWeaponRequirementFactor(const UCharacterData *Character) const;

    bool ExactlyMatchedBy(const FWorldPillarLevels &Levels) const;
    // D-119
    bool IsMetBy(const FWorldPillarLevels &Levels) const;
    // D-119
    float GetRequirementFactor(const FWorldPillarLevels &Levels) const;
    int32 GetTotalDeficit(const FWorldPillarLevels &Levels) const;
    float GetWeaponRequirementFactor(const FWorldPillarLevels &Levels) const;

    void GetRequirementGapPillarPercents(const FWorldPillarLevels &Levels, float &OutMindPct, float &OutBodyPct,
                                         float &OutSpiritPct) const;
};

namespace WeaponRequirement
{
    // D-119, Q-293d
    constexpr float REQUIREMENT_UNMET_DAMAGE_FACTOR = 0.6f;
    // OBSOLETE (B-326, D-119): the old ladder's floor; nothing reads it but UCombatTuningData::WeaponReqFactorMin's default.
    constexpr float WEAPON_REQ_FACTOR_MIN = 0.25f;
    constexpr float WEAPON_REQ_FACTOR_MAX = 1.0f;

    inline bool IsUnmetFactor(float RequirementFactor) { return RequirementFactor < WEAPON_REQ_FACTOR_MAX; }
}
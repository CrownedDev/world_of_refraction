// Q-186

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Inventory/ItemTier.h"
#include "EnemyZone.generated.h"

class UBoxComponent;
class UCharacterData;

/** What a zone hands to a fight started inside it. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FEncounterZoneInfo
{
	GENERATED_BODY()

	/** 0 = outside every zone (base strength); up to EnemyZoneConstants::MAX_ZONE_TIER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (ClampMin = 0, ClampMax = 4))
	int32 Tier = 0;

	/** Source tag (Resources_Design §7.9) the zone's drops and chests roll from.
	 *  TODO: read by chests (B-188) and enemy drops (B-073). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	FGameplayTag LootPool;
};

namespace EnemyZoneConstants
{
	constexpr int32 MAX_ZONE_TIER = 4;
}

UCLASS()
class WORLD_OF_REFRACTION_API AEnemyZone : public AActor
{
	GENERATED_BODY()

public:
	AEnemyZone();

	UPROPERTY(VisibleAnywhere, Category = "Zone")
	TObjectPtr<UBoxComponent> Area;

	/** Tier (0-4) and loot pool of the fights started inside. */
	UPROPERTY(EditAnywhere, Category = "Zone", meta = (ShowOnlyInnerProperties))
	FEncounterZoneInfo Zone;

	bool Contains(const FVector &Location) const;

	static FEncounterZoneInfo FindZoneAt(const UWorld *World, const FVector &Location);

	// OBSOLETE (D-120, B-327): a zone scales no stats any more; its tier only says which enemies are placed there.
	static float GetTierStrengthMultiplier(int32 Tier);

	// D-120, Q-328
	static EItemTier GetEnemyTierGuide(int32 Tier);

	// D-120, Q-328
	static FString DescribePlacementBelowGuide(const FString &Label, const FEncounterZoneInfo &Zone, TConstArrayView<UCharacterData *> Roster);

	static TArray<FString> FindEncountersBelowGuide(const UWorld *World);

	FString GetEnemyZoneString() const;
};

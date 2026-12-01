// D-100, D-169

#pragma once

#include "CoreMinimal.h"
#include "Currency/CurrencyTypes.h"
#include "Engine/DataAsset.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Inventory/ItemTier.h"
#include "CurseData.generated.h"

/** The essence a curse's clear is paid in, chosen per curse. (D-169) */
UENUM(BlueprintType)
enum class ECurseClearEssence : uint8
{
	Pillar,
	Elemental
};

/** D-296.1: how long a brand (a curse, on screen) lasts once given. */
UENUM(BlueprintType)
enum class EBrandDuration : uint8
{
	UntilCleansed,
	Battles,
	Runs,
	UntilNextBoss
};

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UCurseData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The id a memory's Curse / RemoveCurse reward names (FMemoryReward::RewardId). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curse")
	FName CurseId;

	/** TODO(Crown): the curse's name and journal text (lore). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curse")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curse", meta = (MultiLine = true))
	FText Description;

	/** Added to each of the holder's own characters' gear stats while held (negative lines weaken; not tier-scaled). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curse")
	FEquipmentStatBonus StatPenalty;

	/** Added to their resistances while held (negative: weaker to that element). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curse")
	FResistanceBonus ResistancePenalty;

	/** D-169: sets the clear price only (the penalty is not tier-scaled). TODO(Crown): each curse's tier (lore). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curse|Clear")
	EItemTier Tier = EItemTier::F_Tier;

	/** D-169: the essence the hub's clear is paid in. TODO(Crown): each curse's essence. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curse|Clear")
	ECurseClearEssence ClearEssence = ECurseClearEssence::Pillar;

	/** D-296.1: won battles and runs count down; the next boss won ends it. TODO(Crown): which brands get which. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curse|Duration")
	EBrandDuration Duration = EBrandDuration::UntilCleansed;

	/** Battles or Runs: how many it lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curse|Duration",
			  meta = (ClampMin = 1, EditCondition = "Duration == EBrandDuration::Battles || Duration == EBrandDuration::Runs"))
	int32 DurationCount = 1;

	bool IsCounted() const { return Duration == EBrandDuration::Battles || Duration == EBrandDuration::Runs; }

	/** The "Lasts" line: "3 more battles", "2 more runs", "until the next boss", "until cleansed". */
	FText GetLastsText(int32 CountLeft) const;

	ECurrencyType GetClearCurrency() const;

	int32 GetClearPrice() const;

	static TArray<UCurseData *> GatherAll();

	FString GetCurseString() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintCurse() const;
};

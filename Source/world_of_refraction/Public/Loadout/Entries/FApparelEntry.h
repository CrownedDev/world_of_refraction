// D-164

#pragma once

#include "CoreMinimal.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/Apparel/ApparelBonusLine.h"
#include "Equipment/FResistanceBonus.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Inventory/ItemQuality.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "FApparelEntry.generated.h"

class UApparelData;
class UEvolutionItemData;
struct FCombatLoadout;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FApparelEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Apparel")
	TObjectPtr<UApparelData> Apparel = nullptr;

	/** The owned instance (B-380b mints it in the owned store); invalid: not an owned piece. */
	UPROPERTY(BlueprintReadOnly, Category = "Identity")
	FGuid PersistentID;

	UPROPERTY(BlueprintReadOnly, Category = "Identity")
	EItemTier Tier = EItemTier::F_Tier;

	UPROPERTY(BlueprintReadOnly, Category = "Identity")
	EItemQuality Quality = EItemQuality::F_Quality;

	/** Its own socket (separate from weapon / adapter crystals): a refined crystal or an evolution. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Apparel")
	FRuntimeAttachedItem AttachedItem;

	/** The instance roll on top of the asset's lines; only HP, Defence and Amp count. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Apparel")
	FEquipmentStatBonus StatBonus;

	/** The one rolled bonus line (a sub-stat or a pillar's percent), rolled when the piece is first owned (UPoolSubsystem::AddApparelToPool). None for an authored, never-owned copy. (D-208) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Apparel")
	FApparelBonusLine BonusLine;

	static FApparelEntry CreateFromApparel(UApparelData *InApparel);

	ESpellElement GetElement() const;

	// D-164
	const UEvolutionItemData *GetEvolution() const;

	FEquipmentStatBonus GetStatLines() const;

	// D-208
	FEquipmentStatBonus GetBonusLineStats() const;

	// D-164
	FResistanceBonus GetResistance() const;
};

namespace ApparelRules
{
	// Q-380
	constexpr int32 MAX_APPAREL_SLOTS = 2;

	// D-164
	constexpr int32 BUDGET_COST = 0;

	// D-164
	// TODO: tune with the resistance pass; a third of the per-column cap for now.
	constexpr float CRYSTAL_ELEMENT_RESISTANCE = 5.0f;

	// D-164
	WORLD_OF_REFRACTION_API bool CanSocket(const FRuntimeAttachedItem &Attachment);

	WORLD_OF_REFRACTION_API bool AddApparel(FCombatLoadout &Loadout, const FApparelEntry &Entry);

	WORLD_OF_REFRACTION_API int32 RefreshFromStore(TArray<FCombatLoadout> &Loadouts, const FApparelEntry &Owned);

	WORLD_OF_REFRACTION_API FString GetApparelString(const FCombatLoadout &Loadout);
}

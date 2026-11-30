// D-168, ED-20, ED-27

#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"
#include "FResistanceBonus.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FResistanceBonus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Fire = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Water = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Earth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Wind = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Light = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Darkness = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Lightning = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Void = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Reality = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Slash = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Pierce = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Impact = 0.0f;

	// D-168

	/** A cut to every hit that is not a spell (attacks and abilities, infused or not), percent. Damage only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float PhysicalDamage = 0.0f;

	/** A cut to every spell hit, percent. Damage only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float SpellDamage = 0.0f;

	// D-029

	/** Ice resistance, percent: resists Ice hits and Water hits too (Q-145b). (Q-064c) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resistance", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float Ice = 0.0f;

	float GetScopeLine(bool bHitIsSpell) const { return bHitIsSpell ? SpellDamage : PhysicalDamage; }

	static int32 GetResistanceBudget(EItemTier Tier);

	int32 RerollResistance(EItemTier Tier); // OBSOLETE (B-335, D-127; delete in the D-124 sweep)

	int32 RerollResistance(int32 Budget); // OBSOLETE (B-335, D-127; delete in the D-124 sweep)

	void Accumulate(const FResistanceBonus &Other);
};

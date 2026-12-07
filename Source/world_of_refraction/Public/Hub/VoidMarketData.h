// D-288: the Void Market's lasting upgrades, bought once with hub Gold and never lost.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VoidMarketData.generated.h"

UENUM(BlueprintType)
enum class EVoidUpgradeKind : uint8
{
	/** Target (a weapon, ring, ability or spell) joins the Gate's starter list. */
	UnlockStarter UMETA(DisplayName = "Unlock a starter piece"),
	/** Target (a starter weapon or ring; empty: every starter weapon) starts Amount tiers up. */
	StarterTier UMETA(DisplayName = "Raise a starter piece's tier"),
	/** +Amount % on the run-end payout (ER-09, shares its cap). */
	RunPayoutPercent UMETA(DisplayName = "Run-end payout %"),
	/** +Amount % on the Gold each won fight adds to the run's tally. */
	FightGoldPercent UMETA(DisplayName = "Gold from fights %"),
	/** +Amount of each starter item kind (Q-S6d's run supply). */
	StarterItemSupply UMETA(DisplayName = "Starter item supply"),
	/** S-32: +Amount run Prisms (Gold underneath, D-159) at a run's start, for the entrance Portal shop (Q-S31.1). */
	StartingRunPrisms UMETA(DisplayName = "Starting run Prisms"),
	/** S-33f: +Amount cells for the Gate's starting gear, on top of the class's budget (D-293.1, VoidMarketUpgrades.md Cells). */
	StartingCells UMETA(DisplayName = "Starting cells"),
	/** S-100 (Q-S99): a Broken Darkness member starts a run with Amount % of its Max EP (no EP refill after that). */
	BrokenDarknessStartEP UMETA(DisplayName = "Broken Darkness starting EP %")
};

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FVoidMarketUpgrade
{
	GENERATED_BODY()

	/** The save key: never rename one that has shipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	EVoidUpgradeKind Kind = EVoidUpgradeKind::UnlockStarter;

	/** Hub Gold (ECurrencyType::Prisms, shown as Gold, D-159). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = 0))
	int32 Cost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	TObjectPtr<UObject> Target = nullptr;

	/** Tier ranks, a percent, or extra supply, by Kind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = 0))
	int32 Amount = 0;

	/** Optional: an upgrade that must be bought first (rank 2 after rank 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	FName Requires;
};

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UVoidMarketData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Void Market")
	TArray<FVoidMarketUpgrade> Upgrades;

	const FVoidMarketUpgrade *Find(FName Id) const { return Upgrades.FindByPredicate([Id](const FVoidMarketUpgrade &U) { return U.Id == Id; }); }
};

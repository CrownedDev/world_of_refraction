// D-288: the Void Market, the hub's lasting-upgrades service. What is bought is the player's own and kept for good.

#pragma once

#include "CoreMinimal.h"
#include "Hub/VoidMarketData.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VoidMarketSubsystem.generated.h"

class UCurrencyComponent;
struct FClassStarterList;

enum class EVoidBuyResult : uint8
{
	Ok,
	Unknown,
	AlreadyBought,
	NeedsFirst,
	InRun,
	NotEnough
};

UCLASS(Config = Game)
class WORLD_OF_REFRACTION_API UVoidMarketSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UVoidMarketSubsystem *Get(const UObject *WorldContext);

	const UVoidMarketData *GetData() const;
	/** Tests: use this asset instead of the configured one. */
	void SetDataForTest(UVoidMarketData *Data) { DataOverride = Data; }

	EVoidBuyResult CanBuy(FName Id, const UCurrencyComponent *Wallet) const;
	/** All or nothing (ER-02): pays the cost from Wallet and keeps the upgrade, or takes nothing. */
	EVoidBuyResult Buy(FName Id, UCurrencyComponent *Wallet);
	bool IsBought(FName Id) const { return Bought.Contains(Id); }
	FText GetRefusalText(EVoidBuyResult Result, FName Id) const;

	void AddUnlocks(FClassStarterList &List) const;
	int32 GetStarterTierBonus(const UObject *Piece) const;
	float GetRunPayoutPercent() const;
	float GetFightGoldPercent() const;
	/** A won fight's Gold for the run's tally, with the gold upgrades. */
	int32 ApplyFightGold(int32 Gold) const;
	/** ER-09's run-end multiplier with the payout upgrades added, under the same cap. */
	float ApplyRunPayout(float Multiplier) const;
	int32 GetExtraItemSupply() const;
	/** S-32: the run Prisms each player starts a run with. */
	int32 GetStartingRunPrisms() const;
	/** S-33f (D-293.1): the extra cells every member's Gate starting gear may spend. */
	int32 GetExtraStartCells() const;
	/** S-100 (Q-S99): the share of Max EP (0-1) a Broken Darkness member starts a run with. */
	float GetBrokenDarknessStartEPShare() const;

	TArray<FName> Capture() const;
	void Restore(const TArray<FName> &Saved);
	void ResetForDebug() { Bought.Reset(); }
	/** Debug: keeps an upgrade without paying. */
	bool GrantForDebug(FName Id);

private:
	int32 SumAmount(EVoidUpgradeKind Kind) const;

	/** The market's upgrades, authored in DefaultGame.ini. */
	UPROPERTY(Config)
	TSoftObjectPtr<UVoidMarketData> MarketData;

	UPROPERTY(Transient)
	TObjectPtr<UVoidMarketData> DataOverride;

	UPROPERTY(Transient)
	mutable TObjectPtr<UVoidMarketData> LoadedData;

	mutable bool bTriedLoad = false;

	TSet<FName> Bought;
};

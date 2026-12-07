#include "Hub/VoidMarketSubsystem.h"

#include "Currency/CurrencyComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Hub/VoidMarketData.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Misc/PackageName.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/RunRewards.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "VoidMarket"

namespace VoidMarket
{
	// D-159: the hub Gold the player brings home from a run (the run-end payout).
	constexpr ECurrencyType PRICE_CURRENCY = ECurrencyType::Prisms;
	constexpr float PERCENT = 100.0f;
}

UVoidMarketSubsystem *UVoidMarketSubsystem::Get(const UObject *WorldContext)
{
	const UWorld *World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UVoidMarketSubsystem>() : nullptr;
}

const UVoidMarketData *UVoidMarketSubsystem::GetData() const
{
	if (DataOverride)
	{
		return DataOverride;
	}
	if (!bTriedLoad)
	{
		// Checked first so a run before the editor makes the asset reads "no market" quietly, not a load error per fight.
		bTriedLoad = true;
		LoadedData = !MarketData.IsNull() && FPackageName::DoesPackageExist(MarketData.GetLongPackageName()) ? MarketData.LoadSynchronous() : nullptr;
		UE_CLOG(!LoadedData, LogWoR, Log, TEXT("[VoidMarket] no market asset at '%s': nothing is sold or applied"), *MarketData.ToString());
	}
	return LoadedData;
}

EVoidBuyResult UVoidMarketSubsystem::CanBuy(FName Id, const UCurrencyComponent *Wallet) const
{
	const UVoidMarketData *Data = GetData();
	const FVoidMarketUpgrade *Upgrade = Data ? Data->Find(Id) : nullptr;
	if (!Upgrade || !Wallet)
	{
		return EVoidBuyResult::Unknown;
	}
	if (IsBought(Id))
	{
		return EVoidBuyResult::AlreadyBought;
	}
	if (!Upgrade->Requires.IsNone() && !IsBought(Upgrade->Requires))
	{
		return EVoidBuyResult::NeedsFirst;
	}
	const UTrialRunSubsystem *Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	if (Run && Run->IsRunActive())
	{
		return EVoidBuyResult::InRun;
	}
	const bool bAffords = Upgrade->Cost <= 0 || Wallet->CanAfford(VoidMarket::PRICE_CURRENCY, Upgrade->Cost);  // CanAfford refuses 0
	return bAffords ? EVoidBuyResult::Ok : EVoidBuyResult::NotEnough;
}

EVoidBuyResult UVoidMarketSubsystem::Buy(FName Id, UCurrencyComponent *Wallet)
{
	const EVoidBuyResult Result = CanBuy(Id, Wallet);
	if (Result != EVoidBuyResult::Ok)
	{
		UE_LOG(LogWoR, Log, TEXT("[VoidMarket] %s refused (%d)"), *Id.ToString(), static_cast<int32>(Result));
		return Result;
	}
	const int32 Cost = GetData()->Find(Id)->Cost;
	if (Cost > 0 && !Wallet->Spend(VoidMarket::PRICE_CURRENCY, Cost))
	{
		return EVoidBuyResult::NotEnough;
	}
	Bought.Add(Id);
	UE_LOG(LogWoR, Log, TEXT("[VoidMarket] Bought %s for %d"), *Id.ToString(), Cost);
	return EVoidBuyResult::Ok;
}

FText UVoidMarketSubsystem::GetRefusalText(EVoidBuyResult Result, FName Id) const
{
	const UVoidMarketData *Data = GetData();
	const FVoidMarketUpgrade *Upgrade = Data ? Data->Find(Id) : nullptr;
	const FVoidMarketUpgrade *First = Upgrade && Data ? Data->Find(Upgrade->Requires) : nullptr;
	switch (Result)
	{
	case EVoidBuyResult::AlreadyBought:
		return LOCTEXT("Bought", "Bought");
	case EVoidBuyResult::NeedsFirst:
		return FText::Format(LOCTEXT("NeedsFirst", "Needs {0} first"), First ? First->Name : FText::GetEmpty());
	case EVoidBuyResult::InRun:
		return LOCTEXT("InRun", "Only in the hub");
	case EVoidBuyResult::NotEnough:
		return FText::Format(LOCTEXT("NotEnough", "Not enough {0}"), WoRGameNames::GetCurrencyName(VoidMarket::PRICE_CURRENCY));
	case EVoidBuyResult::Unknown:
		return LOCTEXT("Unknown", "Not sold here");
	default:
		return FText::GetEmpty();
	}
}

int32 UVoidMarketSubsystem::SumAmount(EVoidUpgradeKind Kind) const
{
	const UVoidMarketData *Data = GetData();
	int32 Total = 0;
	for (const FVoidMarketUpgrade &Upgrade : Data ? Data->Upgrades : TArray<FVoidMarketUpgrade>())
	{
		if (Upgrade.Kind == Kind && IsBought(Upgrade.Id))
		{
			Total += Upgrade.Amount;
		}
	}
	return Total;
}

void UVoidMarketSubsystem::AddUnlocks(FClassStarterList &List) const
{
	const UVoidMarketData *Data = GetData();
	for (const FVoidMarketUpgrade &Upgrade : Data ? Data->Upgrades : TArray<FVoidMarketUpgrade>())
	{
		if (Upgrade.Kind != EVoidUpgradeKind::UnlockStarter || !IsBought(Upgrade.Id))
		{
			continue;
		}
		if (UWeaponData *Weapon = Cast<UWeaponData>(Upgrade.Target))
		{
			List.Weapons.AddUnique(Weapon);
		}
		else if (URingData *Ring = Cast<URingData>(Upgrade.Target))
		{
			List.Adapters.AddUnique(Ring);
		}
		else if (UAbilityData *Ability = Cast<UAbilityData>(Upgrade.Target))
		{
			List.Abilities.AddUnique(Ability);
		}
		else if (USpellData *Spell = Cast<USpellData>(Upgrade.Target))
		{
			List.Spells.AddUnique(Spell);
		}
	}
}

int32 UVoidMarketSubsystem::GetStarterTierBonus(const UObject *Piece) const
{
	const UVoidMarketData *Data = GetData();
	int32 Ranks = 0;
	for (const FVoidMarketUpgrade &Upgrade : Data && Piece ? Data->Upgrades : TArray<FVoidMarketUpgrade>())
	{
		const bool bApplies = Upgrade.Target ? Upgrade.Target == Piece : Piece->IsA<UWeaponData>();
		if (Upgrade.Kind == EVoidUpgradeKind::StarterTier && bApplies && IsBought(Upgrade.Id))
		{
			Ranks += Upgrade.Amount;
		}
	}
	return Ranks;
}

float UVoidMarketSubsystem::GetRunPayoutPercent() const
{
	return SumAmount(EVoidUpgradeKind::RunPayoutPercent);
}

float UVoidMarketSubsystem::GetFightGoldPercent() const
{
	return SumAmount(EVoidUpgradeKind::FightGoldPercent);
}

int32 UVoidMarketSubsystem::ApplyFightGold(int32 Gold) const
{
	return FMath::FloorToInt(Gold * (1.0f + GetFightGoldPercent() / VoidMarket::PERCENT));
}

float UVoidMarketSubsystem::ApplyRunPayout(float Multiplier) const
{
	return FMath::Min(Multiplier + GetRunPayoutPercent() / VoidMarket::PERCENT, FMath::Max(Multiplier, RunRewards::MAX_PAYOUT_MULTIPLIER));
}

int32 UVoidMarketSubsystem::GetExtraItemSupply() const
{
	return SumAmount(EVoidUpgradeKind::StarterItemSupply);
}

int32 UVoidMarketSubsystem::GetStartingRunPrisms() const
{
	return SumAmount(EVoidUpgradeKind::StartingRunPrisms);
}

int32 UVoidMarketSubsystem::GetExtraStartCells() const
{
	return SumAmount(EVoidUpgradeKind::StartingCells);
}

float UVoidMarketSubsystem::GetBrokenDarknessStartEPShare() const
{
	constexpr float WHOLE_POOL = 1.0f;
	return FMath::Min(SumAmount(EVoidUpgradeKind::BrokenDarknessStartEP) / VoidMarket::PERCENT, WHOLE_POOL);
}

TArray<FName> UVoidMarketSubsystem::Capture() const
{
	TArray<FName> Saved = Bought.Array();
	Saved.Sort(FNameLexicalLess());
	return Saved;
}

void UVoidMarketSubsystem::Restore(const TArray<FName> &Saved)
{
	// An Id the asset no longer has is kept, so a renamed row doesn't erase a purchase.
	Bought = TSet<FName>(Saved);
}

bool UVoidMarketSubsystem::GrantForDebug(FName Id)
{
	const UVoidMarketData *Data = GetData();
	if (!Data || !Data->Find(Id))
	{
		return false;
	}
	Bought.Add(Id);
	return true;
}

#undef LOCTEXT_NAMESPACE

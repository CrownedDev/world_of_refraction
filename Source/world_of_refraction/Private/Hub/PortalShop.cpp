// D-289

#include "Hub/PortalShop.h"

#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Currency/CurrencyComponent.h"
#include "Equipment/EquipmentDataBase.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Party/Party.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/LevelDropPlacement.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRPortalShop"

namespace
{
	static_assert(RunStartRules::PILLAR_LEVEL + WorldStatConstants::HEAD_START_BUDGET + PortalShopRules::POINTS_PER_HERO <= WorldStatConstants::LIVE_MAX,
				  "a portal point must never take a run start past the cap (CL-37)");

	/** The refusal shared by both buys, or empty when the shop may sell. */
	FText CheckCanSell(const UTrialRunSubsystem &Run, const FPartyMember &Member)
	{
		if (Run.IsRunActive())
		{
			return LOCTEXT("InRun", "The portal shop sells before a run, not during one.");
		}
		if (!Member.CharacterData || Member.bRunOnly)
		{
			return LOCTEXT("NoMember", "Only a party member can buy here.");
		}
		return FText::GetEmpty();
	}

	bool Pay(UCurrencyComponent *Wallet, int32 Price)
	{
		return Wallet && Wallet->Spend(PortalShopRules::PRICE_CURRENCY, Price);
	}

	FText NotEnough()
	{
		return FText::Format(LOCTEXT("NotEnough", "Not enough {0}."), WoRGameNames::GetCurrencyName(PortalShopRules::PRICE_CURRENCY));
	}
}

int32 WoRPortalShop::GetPointPrice(const UTrialRunSubsystem &Run, FName CharacterKey)
{
	const FPortalBuys *Buys = Run.GetPortalBuys(CharacterKey);
	return WoRLevelDrops::GetPointPriceAfter(Buys ? Buys->GetPoints() : 0);
}

FText WoRPortalShop::TryBuyPoint(UTrialRunSubsystem &Run, const FPartyMember &Member, EWorldPillar Pillar, UCurrencyComponent *Wallet)
{
	const FText Refusal = CheckCanSell(Run, Member);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	const FName Key = UPoolSubsystem::GetCharacterKey(Member);
	const FPortalBuys *Bought = Run.GetPortalBuys(Key);
	if (Bought && Bought->GetPoints() >= PortalShopRules::POINTS_PER_HERO)
	{
		return FText::Format(LOCTEXT("OnePoint", "{0} already has the next run's point."), FText::FromString(Member.CharacterData->Name));
	}
	const int32 Price = GetPointPrice(Run, Key);
	if (!Pay(Wallet, Price))
	{
		return NotEnough();
	}
	++Run.EditPortalBuys(Key).For(Pillar);
	UE_LOG(LogWoR, Log, TEXT("[PortalShop] %s +1 %s for the next run, for %d (next: %d)"), *Key.ToString(), *WoRLevelDrops::GetPillarName(Pillar).ToString(),
		   Price, GetPointPrice(Run, Key));
	return FText::GetEmpty();
}

FText WoRPortalShop::TryBuyGear(UTrialRunSubsystem &Run, const FPartyMember &Member, UEquipmentDataBase *Piece, UCurrencyComponent *Wallet)
{
	const FText Refusal = CheckCanSell(Run, Member);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	if (!Piece || !GetGearForSale(Run).Contains(Piece))
	{
		return LOCTEXT("NotSold", "That isn't sold here.");
	}
	if (!Pay(Wallet, PortalShopRules::GEAR_PRICE))
	{
		return NotEnough();
	}
	const FName Key = UPoolSubsystem::GetCharacterKey(Member);
	Run.EditPortalBuys(Key).Gear.Add(Piece);
	UE_LOG(LogWoR, Log, TEXT("[PortalShop] %s takes %s into the next run, for %d"), *Key.ToString(), *Piece->GetName(), PortalShopRules::GEAR_PRICE);
	return FText::GetEmpty();
}

TArray<UEquipmentDataBase *> WoRPortalShop::GetGearForSale(const UTrialRunSubsystem &Run)
{
	TArray<UEquipmentDataBase *> Gear;
	const UClassDefaultLoadoutData *Table = Run.GetClassDefaultLoadouts().IsNull() ? nullptr : Run.GetClassDefaultLoadouts().LoadSynchronous();
	if (Table)
	{
		Gear.Append(Table->StarterList.Weapons);
		Gear.Append(Table->StarterList.Adapters);
	}
	Gear.Remove(nullptr);
	return Gear;
}

TArray<FMerchantStockEntry> WoRPortalShop::GetRunStock(const UTrialRunSubsystem &Run)
{
	TArray<FMerchantStockEntry> Stock;
	for (UEquipmentDataBase *Piece : GetGearForSale(Run))
	{
		Stock.AddDefaulted_GetRef().Asset = Piece;
	}
	const UClassDefaultLoadoutData *Table = Run.GetClassDefaultLoadouts().IsNull() ? nullptr : Run.GetClassDefaultLoadouts().LoadSynchronous();
	for (const FCrystalId &Item : Table ? Table->StarterList.Items : TArray<FCrystalId>())
	{
		if (Item.Type != ECrystalType::None)
		{
			Stock.AddDefaulted_GetRef().Crystal = Item;
		}
	}
	// TODO: apparel once the economy can sell it (no apparel buy path yet; Q-S31).
	return Stock;
}

FText WoRPortalShop::GetRunRefusal(const UTrialRunSubsystem *Run)
{
	return Run && Run->IsRunActive() ? FText::GetEmpty() : LOCTEXT("OnlyInRun", "The portal shop sells during a run, at its entrance.");
}

FString WoRPortalShop::GetPortalShopString(const UTrialRunSubsystem &Run)
{
	TArray<FString> Lines;
	for (const TPair<FName, FPortalBuys> &Buys : Run.GetAllPortalBuys())
	{
		TArray<FString> Gear;
		for (const UEquipmentDataBase *Piece : Buys.Value.Gear)
		{
			Gear.Add(GetNameSafe(Piece));
		}
		Lines.Add(FString::Printf(TEXT("%s: +%d/+%d/+%d, gear [%s], next point %d"), *Buys.Key.ToString(), Buys.Value.Mind, Buys.Value.Body,
								  Buys.Value.Spirit, *FString::Join(Gear, TEXT(", ")), GetPointPrice(Run, Buys.Key)));
	}
	return FString::Printf(TEXT("[PortalShop] %d gear for sale at %d; bought for the next run: %s"), GetGearForSale(Run).Num(), PortalShopRules::GEAR_PRICE,
						   Lines.IsEmpty() ? TEXT("nothing") : *FString::Join(Lines, TEXT(" | ")));
}

#undef LOCTEXT_NAMESPACE

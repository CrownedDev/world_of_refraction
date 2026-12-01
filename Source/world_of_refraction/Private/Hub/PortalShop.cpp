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
	int32 HeadStartOf(const FPartyMember &Member, EWorldPillar Pillar)
	{
		return Pillar == EWorldPillar::Body ? Member.HeadStartBody : Pillar == EWorldPillar::Spirit ? Member.HeadStartSpirit : Member.HeadStartMind;
	}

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
	// CL-37: the run start (1, the head start and what was bought) stays within the cap
	if (Run.GetRunStartLevel(Key, Pillar) + HeadStartOf(Member, Pillar) >= WorldStatConstants::LIVE_MAX)
	{
		return FText::Format(LOCTEXT("AtCap", "{0}'s {1} already starts the run at {2}."), FText::FromString(Member.CharacterData->Name),
							 WoRLevelDrops::GetPillarName(Pillar), FText::AsNumber(WorldStatConstants::LIVE_MAX));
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

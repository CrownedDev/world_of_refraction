
#include "Memory/CurseData.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Currency/EconomyYield.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

namespace
{
	constexpr int32 MIN_CLEAR_PRICE = 1;
}

ECurrencyType UCurseData::GetClearCurrency() const
{
	return ClearEssence == ECurseClearEssence::Elemental ? ECurrencyType::ElementalEssence : ECurrencyType::PillarEssence;
}

int32 UCurseData::GetClearPrice() const
{
	// D-169
	return FMath::Max(MIN_CLEAR_PRICE, EconomyYield::GetTypedEssencePurchaseCostForTier(Tier));
}

#define LOCTEXT_NAMESPACE "CurseData"

FText UCurseData::GetLastsText(int32 CountLeft) const
{
	switch (Duration)
	{
	case EBrandDuration::Battles:
		return FText::Format(LOCTEXT("LastsBattles", "{0} more {0}|plural(one=battle,other=battles)"), CountLeft);
	case EBrandDuration::Runs:
		return FText::Format(LOCTEXT("LastsRuns", "{0} more {0}|plural(one=run,other=runs)"), CountLeft);
	case EBrandDuration::UntilNextBoss:
		return LOCTEXT("LastsBoss", "until the next boss");
	case EBrandDuration::UntilCleansed:
	default:
		return LOCTEXT("LastsCleansed", "until cleansed");
	}
}

#undef LOCTEXT_NAMESPACE

TArray<UCurseData *> UCurseData::GatherAll()
{
	const IAssetRegistry &Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	TArray<FAssetData> Assets;
	Registry.GetAssetsByClass(UCurseData::StaticClass()->GetClassPathName(), Assets, /*bSearchSubClasses=*/true);
	Assets.Sort([](const FAssetData &A, const FAssetData &B) { return A.GetSoftObjectPath().ToString() < B.GetSoftObjectPath().ToString(); });
	TArray<UCurseData *> Curses;
	for (const FAssetData &Asset : Assets)
	{
		if (UCurseData *Curse = Cast<UCurseData>(Asset.GetAsset()))
		{
			Curses.Add(Curse);
		}
	}
	return Curses;
}

FString UCurseData::GetCurseString() const
{
	const FEquipmentStatBonus &P = StatPenalty;
	return FString::Printf(TEXT("%s (%s, %s): HP %+d, Defence %+d, raw damage %+d, spell damage %+d, luck %+d; Fire resist %+.0f; clear costs %d %s; lasts %s"),
						   *CurseId.ToString(), *Title.ToString(), *TierHelpers::GetTierDisplayString(Tier), P.BonusMaxHP, P.BonusDefense,
						   P.BonusRawDamage, P.BonusSpellDamage, P.BonusLuck, ResistancePenalty.Fire, GetClearPrice(),
						   *WoRGameNames::GetCurrencyName(GetClearCurrency()).ToString(), *GetLastsText(DurationCount).ToString());
}

void UCurseData::PrintCurse() const
{
	UE_LOG(LogWoR, Display, TEXT("[Curse] %s"), *GetCurseString());
}


#include "Trial/LevelDropPlacement.h"

#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "HAL/IConsoleManager.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRGameNames.h"
#include "Player/WoRPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "Currency/EconomyYield.h"
#include "Currency/CurrencyComponent.h"
#include "Character/OverCapRules.h"

#define LOCTEXT_NAMESPACE "LevelDrops"

namespace
{
	UTrialRunSubsystem *LevelDropRun(const UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	}

	int32 AssetLevel(const UCharacterData &Member, EWorldPillar Pillar)
	{
		switch (Pillar)
		{
		case EWorldPillar::Body:   return Member.WorldBodyLevel;
		case EWorldPillar::Spirit: return Member.WorldSpiritLevel;
		case EWorldPillar::Mind:
		default:                   return Member.WorldMindLevel;
		}
	}
}

FText WoRLevelDrops::GetPillarName(EWorldPillar Pillar)
{
	switch (Pillar)
	{
	case EWorldPillar::Body:   return LOCTEXT("Body", "Body");
	case EWorldPillar::Spirit: return LOCTEXT("Spirit", "Spirit");
	case EWorldPillar::Mind:
	default:                   return LOCTEXT("Mind", "Mind");
	}
}

UCharacterDataComponent *WoRLevelDrops::FindSpawnedMember(const UWorld *World, const FPartyMember &Member)
{
	const FName MemberKey = UPoolSubsystem::GetCharacterKey(Member);
	if (!World || MemberKey.IsNone())
	{
		return nullptr;
	}
	// S-24: walks the character components only, not every actor: the hub strip asks for each member every refresh
	// S-64: the member's own body (a party member id) first, as WoRGive::FindMemberInventory (S-63); a hub recruit is only a look-alike
	UCharacterDataComponent *LookAlike = nullptr;
	for (TObjectIterator<UCharacterDataComponent> It; It; ++It)
	{
		UCharacterDataComponent *Comp = *It;
		if (IsValid(Comp) && IsValid(Comp->GetOwner()) && Comp->GetWorld() == World && UPoolSubsystem::GetCharacterKey(Comp) == MemberKey)
		{
			if (Comp->PartyMemberId.IsValid())
			{
				return Comp;
			}
			LookAlike = LookAlike ? LookAlike : Comp;
		}
	}
	return LookAlike;
}

WoRLevelDrops::FShownPools WoRLevelDrops::GetShownPools(const UWorld *World, const FPartyMember &Member)
{
	FShownPools Pools;
	const UCharacterDataComponent *Live = FindSpawnedMember(World, Member);
	if (Live && Live->MaxHP > 0)
	{
		Pools.MaxHP = Live->MaxHP;
		Pools.MaxEP = Live->MaxEP;
	}
	else if (Member.CharacterData)
	{
		// S-25: no body here, so the run's levels (as the fight's stat portion); gear and stones need a body.
		Pools.MaxHP = Member.CharacterData->CalculateMaxHealthForLevel(GetLiveLevel(World, Member, EWorldPillar::Body));
		Pools.MaxEP = Member.CharacterData->CalculateMaxEnergyForLevel(GetLiveLevel(World, Member, EWorldPillar::Spirit));
	}
	Pools.HP = Member.CurrentHP == PartyConstants::NO_CARRIED_VITALS ? Pools.MaxHP : FMath::Clamp(Member.CurrentHP, 0, Pools.MaxHP);
	Pools.EP = Member.GetShownEP(Pools.MaxEP);
	return Pools;
}

int32 WoRLevelDrops::GetLiveLevel(const UWorld *World, const FPartyMember &Member, EWorldPillar Pillar)
{
	if (!Member.CharacterData)
	{
		return 0;
	}
	if (const UCharacterDataComponent *Comp = FindSpawnedMember(World, Member))
	{
		return Comp->GetWorldStat(Pillar);
	}
	const UTrialRunSubsystem *Run = LevelDropRun(World);
	const FName MemberKey = UPoolSubsystem::GetCharacterKey(Member);
	const int32 Earned = Run ? Run->GetRunEarnedLevels(MemberKey, Pillar) : 0;
	const int32 HeadStart = Pillar == EWorldPillar::Mind ? Member.HeadStartMind : Pillar == EWorldPillar::Body ? Member.HeadStartBody : Member.HeadStartSpirit;
	const bool bInRun = Run && Run->IsRunActive();
	// D-237
	const int32 Kept = bInRun ? 0 : Member.GetKept(Pillar);
	// D-289
	const int32 Base = bInRun ? Run->GetRunStartLevel(MemberKey, Pillar) : AssetLevel(*Member.CharacterData, Pillar);
	return FMath::Min(Base + HeadStart + Earned + Kept, WorldStatConstants::LIVE_MAX);
}

int32 WoRLevelDrops::GetOverCap(const UWorld *World, const FPartyMember &Member, EWorldPillar Pillar)
{
	const UTrialRunSubsystem *Run = LevelDropRun(World);
	return Run ? Run->GetRunOverCap(UPoolSubsystem::GetCharacterKey(Member), Pillar) : 0;
}

bool WoRLevelDrops::IsPillarFull(const UWorld *World, const FPartyMember &Member, EWorldPillar Pillar)
{
	return GetLiveLevel(World, Member, Pillar) >= WorldStatConstants::LIVE_MAX && GetOverCap(World, Member, Pillar) >= OverCapRules::MAX_PER_PILLAR;
}

int32 WoRLevelDrops::GetPointPriceAfter(int32 Bought)
{
	return EconomyYield::Constants::WORLDSTAT_BUY_BASE_COST + FMath::Max(0, Bought) * EconomyYield::Constants::WORLDSTAT_BUY_COST_STEP;
}

int32 WoRLevelDrops::GetPointPrice(const UWorld *World, const FPartyMember &Member, int32 PriceScale)
{
	const UTrialRunSubsystem *Run = LevelDropRun(World);
	const int32 Bought = Run ? Run->GetRunLevelPurchases(UPoolSubsystem::GetCharacterKey(Member)) : 0;
	return GetPointPriceAfter(Bought) * FMath::Max(1, PriceScale);
}

FText WoRLevelDrops::TryBuyPoint(UWorld *World, const FPartyMember &Member, UCurrencyComponent *Wallet, int32 PriceScale, int32 FixedPrice)
{
	UTrialRunSubsystem *Run = LevelDropRun(World);
	if (!Run || !Run->IsRunActive() || !Member.CharacterData)
	{
		return LOCTEXT("BuyNoRun", "No run to buy a point in");
	}
	// D-214
	const FText Name = FText::FromString(Member.CharacterData->Name);
	const bool bAllFull = IsPillarFull(World, Member, EWorldPillar::Mind) && IsPillarFull(World, Member, EWorldPillar::Body)
						  && IsPillarFull(World, Member, EWorldPillar::Spirit);
	if (bAllFull)
	{
		return FText::Format(LOCTEXT("BuyAllFull", "{0}'s pillars are all at {1} with {2} extra points"), Name,
							 FText::AsNumber(WorldStatConstants::LIVE_MAX), FText::AsNumber(OverCapRules::MAX_PER_PILLAR));
	}
	if (!Wallet)
	{
		// TODO: co-op (D-103): the buying player's own wallet, not the first local player's.
		const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
		const AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
		Wallet = Player ? Player->GetWallet() : nullptr;
	}
	const int32 Price = FixedPrice > 0 ? FixedPrice : GetPointPrice(World, Member, PriceScale);
	if (!Wallet || !Wallet->Spend(ECurrencyType::Gold, Price))  // D-159
	{
		return FText::Format(LOCTEXT("BuyTooFew", "Not enough {1}."), FText::AsNumber(Price), WoRGameNames::GetCurrencyName(ECurrencyType::Gold));
	}
	const FName MemberKey = UPoolSubsystem::GetCharacterKey(Member);
	Run->AddUnspentLevels(MemberKey, 1);
	Run->AddRunLevelPurchase(MemberKey);
	UE_LOG(LogTemp, Log, TEXT("[LevelDrops] %s bought a point for %d (next: %d)"), *MemberKey.ToString(), Price, GetPointPrice(World, Member, PriceScale));
	return FText::GetEmpty();
}

FText WoRLevelDrops::TryPlaceLevel(UWorld *World, const FPartyMember &Member, EWorldPillar Pillar)
{
	UTrialRunSubsystem *Run = LevelDropRun(World);
	if (!Run || !Run->IsRunActive() || !Member.CharacterData)
	{
		return LOCTEXT("NoRun", "No run to place a level in");
	}
	// D-156
	if (!Run->IsAtRestSpot())
	{
		return LOCTEXT("NotAtRest", "Pillar levels are placed at a rest spot");
	}
	const FName MemberKey = UPoolSubsystem::GetCharacterKey(Member);
	const FText Name = FText::FromString(Member.CharacterData->Name);
	if (Run->GetUnspentLevels(MemberKey) <= 0)
	{
		return FText::Format(LOCTEXT("NoneWaiting", "{0} has no pillar levels to place"), Name);
	}
	// D-157
	if (GetLiveLevel(World, Member, Pillar) >= WorldStatConstants::LIVE_MAX)
	{
		if (!Run->AddRunOverCap(MemberKey, Pillar))
		{
			return FText::Format(LOCTEXT("OverCapFull", "{0}'s {1} already has {2} extra points"), Name, GetPillarName(Pillar),
								 FText::AsNumber(OverCapRules::MAX_PER_PILLAR));
		}
		Run->TakeUnspentLevel(MemberKey);
		if (UCharacterDataComponent *Comp = FindSpawnedMember(World, Member))
		{
			Comp->RecomputeMaxPools();
		}
		UE_LOG(LogTemp, Log, TEXT("[LevelDrops] %s +1 over-cap %s (now %d; %d left to place)"), *MemberKey.ToString(),
			   *GetPillarName(Pillar).ToString(), GetOverCap(World, Member, Pillar), Run->GetUnspentLevels(MemberKey));
		return FText::GetEmpty();
	}
	if (UCharacterDataComponent *Comp = FindSpawnedMember(World, Member))
	{
		Comp->AddEarnedWorldStat(Pillar, 1);
	}
	else
	{
		Run->AddRunEarnedLevels(MemberKey, Pillar, 1);
	}
	Run->TakeUnspentLevel(MemberKey);
	UE_LOG(LogTemp, Log, TEXT("[LevelDrops] %s +1 %s (now %d; %d left to place)"), *MemberKey.ToString(), *GetPillarName(Pillar).ToString(),
		   GetLiveLevel(World, Member, Pillar), Run->GetUnspentLevels(MemberKey));
	return FText::GetEmpty();
}

FString WoRLevelDrops::GetLevelDropString(const UWorld *World)
{
	const UTrialRunSubsystem *Run = LevelDropRun(World);
	FString Out = Run ? Run->GetRunLevelsString() : TEXT("[TrialRun] no run subsystem");
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
	if (!Party)
	{
		return Out;
	}
	for (const FPartyMember &Member : Party->Members)
	{
		if (Member.CharacterData)
		{
			// S-65: which body the levels come from, and the asset levels the hub starts from (Q-S59)
			const UCharacterDataComponent *Body = FindSpawnedMember(World, Member);
			const FString From = !Body ? FString(TEXT(" (not spawned: no head-start)"))
									   : FString::Printf(TEXT(" (from %s%s)"), *GetNameSafe(Body->GetOwner()), Body->PartyMemberId.IsValid() ? TEXT("") : TEXT(", a look-alike"));
			Out += FString::Printf(TEXT("\n  live %s: Mind %d (+%d over), Body %d (+%d over), Spirit %d (+%d over); asset %d/%d/%d, head start %d/%d/%d%s"),
								   *Member.CharacterData->Name, GetLiveLevel(World, Member, EWorldPillar::Mind), GetOverCap(World, Member, EWorldPillar::Mind),
								   GetLiveLevel(World, Member, EWorldPillar::Body), GetOverCap(World, Member, EWorldPillar::Body),
								   GetLiveLevel(World, Member, EWorldPillar::Spirit), GetOverCap(World, Member, EWorldPillar::Spirit),
								   AssetLevel(*Member.CharacterData, EWorldPillar::Mind), AssetLevel(*Member.CharacterData, EWorldPillar::Body),
								   AssetLevel(*Member.CharacterData, EWorldPillar::Spirit), Member.HeadStartMind, Member.HeadStartBody, Member.HeadStartSpirit, *From);
		}
	}
	return Out;
}

static FAutoConsoleCommandWithWorld GWorldStatPrintCommand(
	TEXT("wor.WorldStat.Print"),
	TEXT("B-223: the run's pillar levels (earned, bought, waiting to be placed) and each party member's live pillars."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World) { UE_LOG(LogTemp, Display, TEXT("%s"), *WoRLevelDrops::GetLevelDropString(World)); }));

#undef LOCTEXT_NAMESPACE

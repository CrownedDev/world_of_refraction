
#include "Trial/RunRewards.h"
#include "Currency/CurrencyComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/EvolutionPlacement.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Player/WoRPlayerState.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRLog.h"

namespace
{
	// TODO: tune (B-073 first guesses).
	constexpr int32 WIN_RUN_PRISMS[] = {20, 60, 120, 35};
	constexpr int32 TALLY_HUB_GOLD[] = {10, 40, 100, 15};
	constexpr int32 TALLY_GEAR_ESSENCE[] = {1, 4, 8, 2};
	constexpr int32 TALLY_SKILL_ESSENCE[] = {1, 4, 8, 2};
	constexpr int32 CHEST_HUB_GOLD = 15;
	constexpr int32 CHEST_GEAR_ESSENCE = 2;
	constexpr int32 CHEST_SKILL_ESSENCE = 2;
	constexpr float DIFFICULTY_SCALE[] = {0.75f, 1.0f, 1.5f};
	// D-006
	constexpr float BOSS_BEATEN_BONUS = 0.25f;

	constexpr int32 RANK_COUNT = static_cast<int32>(EEncounterRank::Elite) + 1;
	static_assert(UE_ARRAY_COUNT(WIN_RUN_PRISMS) == RANK_COUNT && UE_ARRAY_COUNT(TALLY_HUB_GOLD) == RANK_COUNT
					  && UE_ARRAY_COUNT(TALLY_GEAR_ESSENCE) == RANK_COUNT && UE_ARRAY_COUNT(TALLY_SKILL_ESSENCE) == RANK_COUNT,
				  "RunRewards: one row per EEncounterRank (Normal, MiniBoss, Boss, Elite)");
	static_assert(UE_ARRAY_COUNT(DIFFICULTY_SCALE) == static_cast<int32>(ETrialDifficulty::Hard) + 1,
				  "RunRewards: one row per ETrialDifficulty (Easy, Medium, Hard)");

	int32 RankIndex(EEncounterRank Rank)
	{
		const int32 Index = static_cast<int32>(Rank);
		return Index >= 0 && Index < UE_ARRAY_COUNT(WIN_RUN_PRISMS) ? Index : 0;
	}

	float DifficultyScale(ETrialDifficulty Difficulty)
	{
		const int32 Index = static_cast<int32>(Difficulty);
		return Index >= 0 && Index < UE_ARRAY_COUNT(DIFFICULTY_SCALE) ? DIFFICULTY_SCALE[Index] : 1.0f;
	}

	template <typename TPay>
	int32 ForEachPlayerWallet(UWorld *World, TPay &&Pay)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			return 0;
		}
		int32 Paid = 0;
		const AGameStateBase *GameState = World->GetGameState();
		if (GameState)
		{
			for (const APlayerState *Player : GameState->PlayerArray)
			{
				const AWoRPlayerState *WoRPlayer = Cast<AWoRPlayerState>(Player);
				if (UCurrencyComponent *Wallet = WoRPlayer ? WoRPlayer->GetWallet() : nullptr)
				{
					Pay(*Wallet);
					++Paid;
				}
			}
		}
		if (Paid == 0)
		{
			const APlayerController *PC = World->GetFirstPlayerController();
			const AWoRPlayerState *Local = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
			if (UCurrencyComponent *Wallet = Local ? Local->GetWallet() : nullptr)
			{
				Pay(*Wallet);
				++Paid;
			}
		}
		return Paid;
	}
}

int32 RunRewards::WinRunPrisms(EEncounterRank Rank, ETrialDifficulty Difficulty)
{
	return FMath::FloorToInt(WIN_RUN_PRISMS[RankIndex(Rank)] * DifficultyScale(Difficulty));
}

FRunPayout RunRewards::FightTally(EEncounterRank Rank)
{
	FRunPayout Tally;
	const int32 Index = RankIndex(Rank);
	Tally.HubGold = TALLY_HUB_GOLD[Index];
	Tally.GearEssence = TALLY_GEAR_ESSENCE[Index];
	Tally.SkillEssence = TALLY_SKILL_ESSENCE[Index];
	return Tally;
}

FRunPayout RunRewards::ChestTally()
{
	FRunPayout Tally;
	Tally.HubGold = CHEST_HUB_GOLD;
	Tally.GearEssence = CHEST_GEAR_ESSENCE;
	Tally.SkillEssence = CHEST_SKILL_ESSENCE;
	return Tally;
}

FRunPayout RunRewards::ScalePayout(const FRunPayout &Tally, ETrialDifficulty Difficulty, bool bBossBeaten, float Multiplier)
{
	const float Scale = DifficultyScale(Difficulty) * (bBossBeaten ? 1.0f + BOSS_BEATEN_BONUS : 1.0f) * FMath::Max(Multiplier, 0.0f);
	FRunPayout Paid;
	Paid.HubGold = FMath::FloorToInt(Tally.HubGold * Scale);
	Paid.SkillEssence = FMath::FloorToInt(Tally.SkillEssence * Scale);
	// S-38: Dormant Essence (Gear + Skill, D-235) is floored once, so half of 7 + 7 is 7, not 3 + 3.
	Paid.GearEssence = FMath::FloorToInt(Tally.GetDormantEssence() * Scale) - Paid.SkillEssence;
	return Paid;
}

int32 RunRewards::PayWinToPlayers(UWorld *World, int32 Amount)
{
	if (Amount <= 0)
	{
		return 0;
	}
	const int32 Paid = ForEachPlayerWallet(World, [Amount](UCurrencyComponent &Wallet) { Wallet.Add(ECurrencyType::Gold, Amount); });
	UE_LOG(LogWoR, Log, TEXT("[RunRewards] A win pays %d run Prism(s) to %d player(s)"), Amount, Paid);
	return Paid;
}

int32 RunRewards::PayRunStartToPlayers(UWorld *World, int32 Amount)
{
	if (Amount <= 0)
	{
		return 0;
	}
	const int32 Paid = ForEachPlayerWallet(World, [Amount](UCurrencyComponent &Wallet) { Wallet.Add(ECurrencyType::Gold, Amount); });
	UE_LOG(LogWoR, Log, TEXT("[RunRewards] The run starts with %d run Prism(s) for %d player(s) (Void Market, S-32)"), Amount, Paid);
	return Paid;
}

int32 RunRewards::PayRunEndToPlayers(UWorld *World, const FRunPayout &Payout)
{
	if (Payout.IsEmpty())
	{
		return 0;
	}
	const int32 Paid = ForEachPlayerWallet(World, [&Payout](UCurrencyComponent &Wallet)
	{
		const TPair<ECurrencyType, int32> Parts[] = {{ECurrencyType::Prisms, Payout.HubGold},  // D-159
													 {ECurrencyType::GearEssence, Payout.GetDormantEssence()}};
		for (const TPair<ECurrencyType, int32> &Part : Parts)
		{
			if (Part.Value > 0)
			{
				Wallet.Add(Part.Key, Part.Value);
			}
		}
	});
	UE_LOG(LogWoR, Log, TEXT("[RunRewards] The run ends: %s to each of %d player(s)"), *GetPayoutString(Payout), Paid);
	return Paid;
}

float RunRewards::SumPayoutBonusPercent(const TArray<FAttachedEvolution> &Attached)
{
	float Total = 0.0f;
	for (const FAttachedEvolution &Evolution : Attached)
	{
		const UEvolutionItemData *Item = Evolution.Attachment.Item;
		if (Item && !Evolution.Attachment.IsBroken())
		{
			Total += FMath::Max(Item->RunPayoutBonusPercent, 0.0f);
		}
	}
	return Total;
}

float RunRewards::PayoutMultiplierForBonus(float BonusPercent)
{
	constexpr float PERCENT = 100.0f;
	return FMath::Clamp(BASE_PAYOUT_MULTIPLIER + FMath::Max(BonusPercent, 0.0f) / PERCENT, BASE_PAYOUT_MULTIPLIER, MAX_PAYOUT_MULTIPLIER);
}

FString RunRewards::GetPayoutString(const FRunPayout &Payout)
{
	return FString::Printf(TEXT("%d Gold, %d Dormant Essence"), Payout.HubGold, Payout.GetDormantEssence());
}

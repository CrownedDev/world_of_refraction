// Q-224c, Q-224d

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/Forms/CharacterFormData.h"
#include "Combat/Encounter/EncounterData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	constexpr int32 RANK_HP_BOSS_TEAM = 0;
	constexpr int32 RANK_HP_NORMAL_TEAM = 1;
	constexpr int32 RANK_HP_NORMAL_TEAM_SIZE = 2;
	constexpr float RANK_HP_BOSS = 3.6f;  // Q-293d, Q-S62, Q-S91
	constexpr float RANK_HP_TIER_C = 2.2f;
	constexpr float RANK_HP_ROUNDING = 1.0f;
	constexpr float NO_STRENGTH_CHANGE = 1.0f;
}

BEGIN_DEFINE_SPEC(FRankHealthPerTeamSpec, "WoR.Trial.RankHealthPerTeam",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;

	UCharacterDataComponent *SpawnEnemy(EItemTier Tier = EItemTier::F_Tier)
	{
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->EnemyTier = Tier;
		AActor *Enemy = TestWorld->SpawnCombatant(Data, true);
		return Enemy ? Enemy->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	}
END_DEFINE_SPEC(FRankHealthPerTeamSpec)

void FRankHealthPerTeamSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
	});

	AfterEach([this]()
	{
		TestWorld.Reset();
	});

	It("tells which caught team each fielded enemy came from, so the boss team's gets Boss and the normal team's Normal", [this]()
	{
		UCharacterData *Boss = FWoRTestWorld::NewCharacterData();
		TArray<UCharacterData *> NormalTeam;
		for (int32 Index = 0; Index < RANK_HP_NORMAL_TEAM_SIZE; ++Index)
		{
			NormalTeam.Add(FWoRTestWorld::NewCharacterData());
		}
		TArray<int32> Teams;
		const TArray<UCharacterData *> Roster = UEncounterData::BuildCaughtRoster({{Boss}, NormalTeam}, Teams);
		if (!TestEqual(TEXT("one from each team"), Roster.Num(), 2) || !TestEqual(TEXT("a team per member"), Teams.Num(), 2)) return;
		TestEqual(TEXT("the boss came from the boss team"), Teams[0], RANK_HP_BOSS_TEAM);
		TestEqual(TEXT("the other from the normal team"), Teams[1], RANK_HP_NORMAL_TEAM);
		const EEncounterRank TeamRanks[] = {EEncounterRank::Boss, EEncounterRank::Normal};
		TestTrue(TEXT("the boss is a Boss"), UEncounterData::GetMemberRank(nullptr, TeamRanks[Teams[0]], Roster[0]) == EEncounterRank::Boss);
		TestTrue(TEXT("the normal enemy stays Normal"), UEncounterData::GetMemberRank(nullptr, TeamRanks[Teams[1]], Roster[1]) == EEncounterRank::Normal);

		TArray<int32> OneTeam;
		const TArray<UCharacterData *> Whole = UEncounterData::BuildCaughtRoster({NormalTeam}, OneTeam);
		TestEqual(TEXT("one team fights whole"), Whole.Num(), RANK_HP_NORMAL_TEAM_SIZE);
		TestEqual(TEXT("every member from team 0"), OneTeam, TArray<int32>{RANK_HP_BOSS_TEAM, RANK_HP_BOSS_TEAM});
	});

	It("makes a mini-boss form alone a mini-boss; its teammates keep the team's rank", [this]()
	{
		UEncounterData *Encounter = NewObject<UEncounterData>(GetTransientPackage());
		UCharacterFormData *Form = NewObject<UCharacterFormData>(GetTransientPackage());
		Form->Character = FWoRTestWorld::NewCharacterData();
		Encounter->MiniBossForm = Form;
		UCharacterData *Teammate = FWoRTestWorld::NewCharacterData();
		TestTrue(TEXT("the form is a mini-boss"), UEncounterData::GetMemberRank(Encounter, EEncounterRank::Normal, Form->Character) == EEncounterRank::MiniBoss);
		TestTrue(TEXT("its teammate stays Normal"), UEncounterData::GetMemberRank(Encounter, EEncounterRank::Normal, Teammate) == EEncounterRank::Normal);
		TestTrue(TEXT("a boss team's form stays Boss"), UEncounterData::GetMemberRank(Encounter, EEncounterRank::Boss, Form->Character) == EEncounterRank::Boss);
	});

	It("S-141: a named mini-boss member alone fights as the mini-boss; its partner is Normal; the fight stays a mini-boss fight", [this]()
	{
		UEncounterData *Encounter = NewObject<UEncounterData>(GetTransientPackage());
		UCharacterData *Warden = FWoRTestWorld::NewCharacterData();
		UCharacterData *Ember = FWoRTestWorld::NewCharacterData();
		TestTrue(TEXT("unset: the whole team takes the rank"), UEncounterData::GetMemberRank(Encounter, EEncounterRank::MiniBoss, Ember) == EEncounterRank::MiniBoss);
		Encounter->MiniBossMember = Warden;
		TestTrue(TEXT("the named member is the mini-boss"), UEncounterData::GetMemberRank(Encounter, EEncounterRank::MiniBoss, Warden) == EEncounterRank::MiniBoss);
		TestTrue(TEXT("its partner is Normal"), UEncounterData::GetMemberRank(Encounter, EEncounterRank::MiniBoss, Ember) == EEncounterRank::Normal);
		TestTrue(TEXT("a Boss team is untouched"), UEncounterData::GetMemberRank(Encounter, EEncounterRank::Boss, Ember) == EEncounterRank::Boss);
		TestTrue(TEXT("a Normal team is untouched"), UEncounterData::GetMemberRank(Encounter, EEncounterRank::Normal, Warden) == EEncounterRank::Normal);
		TestTrue(TEXT("the fight is still a mini-boss fight (rewards)"),
				 UEncounterData::GetFightRank(Encounter, EEncounterRank::MiniBoss, {Warden, Ember}) == EEncounterRank::MiniBoss);
	});

	It("gives only the boss-ranked enemy the boss HP (x3.6, Q-S91)", [this]()
	{
		UCharacterDataComponent *Boss = SpawnEnemy();
		UCharacterDataComponent *Normal = SpawnEnemy();
		if (!TestTrue(TEXT("enemies spawned"), Boss && Normal)) return;
		const int32 BaseMaxHP = Normal->MaxHP;
		TestTrue(TEXT("boss applied"), TrialGate::ApplyEnemyRankHealth(Boss->GetOwner(), NO_STRENGTH_CHANGE, EEncounterRank::Boss));
		TestTrue(TEXT("normal applied"), TrialGate::ApplyEnemyRankHealth(Normal->GetOwner(), NO_STRENGTH_CHANGE, EEncounterRank::Normal));
		TestEqual(TEXT("the boss has x3.6"), static_cast<float>(Boss->MaxHP), BaseMaxHP * RANK_HP_BOSS, RANK_HP_ROUNDING);
		TestEqual(TEXT("the boss starts full"), Boss->CurrentHP, Boss->MaxHP);
		TestEqual(TEXT("the normal enemy keeps its HP"), Normal->MaxHP, BaseMaxHP);
	});

	It("falls back to the fight's rank when no rank list was set for the roster", [this]()
	{
		UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("trial run"), TrialRun)) return;
		TrialRun->SetPendingEnemyRanks({EEncounterRank::Boss});
		TestTrue(TEXT("a mismatched list is ignored"), TrialRun->GetPendingEnemyRank(0) == TrialRun->GetPendingRank());
		TrialRun->SetPendingEnemyRanks({});
		TestTrue(TEXT("no list: the fight's rank"), TrialRun->GetPendingEnemyRank(0) == TrialRun->GetPendingRank());
	});

	It("multiplies an enemy's HP by its tier power; F changes nothing", [this]()
	{
		UCharacterDataComponent *TierC = SpawnEnemy(EItemTier::C_Tier);
		UCharacterDataComponent *TierF = SpawnEnemy(EItemTier::F_Tier);
		if (!TestTrue(TEXT("enemies spawned"), TierC && TierF)) return;
		const int32 BaseMaxHP = TierF->MaxHP;
		TestEqual(TEXT("F is x1"), TrialGate::GetEnemyTierHealthMultiplier(TierF->GetOwner()), 1.0f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("C is x2.2"), TrialGate::GetEnemyTierHealthMultiplier(TierC->GetOwner()), RANK_HP_TIER_C, KINDA_SMALL_NUMBER);
		TrialGate::ApplyEnemyRankHealth(TierC->GetOwner(), NO_STRENGTH_CHANGE, EEncounterRank::Normal);
		TrialGate::ApplyEnemyRankHealth(TierF->GetOwner(), NO_STRENGTH_CHANGE, EEncounterRank::Normal);
		TestEqual(TEXT("a normal C enemy has x2.2"), static_cast<float>(TierC->MaxHP), BaseMaxHP * RANK_HP_TIER_C, RANK_HP_ROUNDING);
		TestEqual(TEXT("a normal F enemy is unchanged"), TierF->MaxHP, BaseMaxHP);
	});
}

#endif

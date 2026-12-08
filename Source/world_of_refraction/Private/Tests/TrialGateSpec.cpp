// Q-183

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"

BEGIN_DEFINE_SPEC(FTrialGateSpec, "WoR.Trial.Gate",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;

	UCharacterDataComponent *SpawnEnemy()
	{
		AActor *Enemy = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData(), true);
		return Enemy ? Enemy->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	}
END_DEFINE_SPEC(FTrialGateSpec)

void FTrialGateSpec::Define()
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

	It("pays more and makes enemies stronger at each harder level, with Medium unchanged", [this]()
	{
		using namespace TrialGate;
		TestEqual(TEXT("Medium strength"), GetEnemyStrengthMultiplier(ETrialDifficulty::Medium), 1.0f);
		TestEqual(TEXT("Medium payout"), GetPayoutMultiplier(ETrialDifficulty::Medium), 1.0f);
		TestTrue(TEXT("Easy enemies are weaker"), GetEnemyStrengthMultiplier(ETrialDifficulty::Easy) < 1.0f);
		TestTrue(TEXT("Hard enemies are stronger"), GetEnemyStrengthMultiplier(ETrialDifficulty::Hard) > 1.0f);
		// Q-293c
		TestEqual(TEXT("Easy damage x0.8"), GetEnemyStrengthMultiplier(ETrialDifficulty::Easy), 0.8f);
		TestEqual(TEXT("Hard damage x1.2"), GetEnemyStrengthMultiplier(ETrialDifficulty::Hard), 1.2f);
		TestEqual(TEXT("Easy HP x1"), GetEnemyHealthMultiplier(ETrialDifficulty::Easy), 1.0f);
		TestEqual(TEXT("Medium HP x1"), GetEnemyHealthMultiplier(ETrialDifficulty::Medium), 1.0f);
		TestEqual(TEXT("Hard HP x1"), GetEnemyHealthMultiplier(ETrialDifficulty::Hard), 1.0f);
		TestTrue(TEXT("Easy pays less"), GetPayoutMultiplier(ETrialDifficulty::Easy) < 1.0f);
		TestTrue(TEXT("Hard pays more"), GetPayoutMultiplier(ETrialDifficulty::Hard) > 1.0f);
		TestEqual(TEXT("Cycling wraps Hard to Easy"), static_cast<int32>(NextDifficulty(ETrialDifficulty::Hard)), static_cast<int32>(ETrialDifficulty::Easy));
		TestEqual(TEXT("Cycling steps Easy to Medium"), static_cast<int32>(NextDifficulty(ETrialDifficulty::Easy)), static_cast<int32>(ETrialDifficulty::Medium));
	});

	It("holds the gate choice for the run", [this]()
	{
		UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("TrialRun"), TrialRun)) return;
		TestEqual(TEXT("Defaults to Medium"), static_cast<int32>(TrialRun->GetTrialDifficulty()), static_cast<int32>(TrialGate::DEFAULT_DIFFICULTY));
		TestEqual(TEXT("No variation chosen"), TrialRun->GetVariationIndex(), static_cast<int32>(INDEX_NONE));

		TrialRun->SetGateChoice(1, ETrialDifficulty::Hard);
		TestEqual(TEXT("Difficulty stored"), static_cast<int32>(TrialRun->GetTrialDifficulty()), static_cast<int32>(ETrialDifficulty::Hard));
		TestEqual(TEXT("Variation stored"), TrialRun->GetVariationIndex(), 1);
		TestEqual(TEXT("Payout follows the level"), TrialRun->GetPayoutMultiplier(),
				  TrialGate::GetPayoutMultiplier(ETrialDifficulty::Hard));
		TestEqual(TEXT("Strength follows the level"), TrialRun->GetEnemyStrengthMultiplier(),
				  TrialGate::GetEnemyStrengthMultiplier(ETrialDifficulty::Hard));
		TestNull(TEXT("No variation without an active trial"), TrialRun->GetChosenVariation());
		TestTrue(TEXT("The debug line shows the level"), TrialRun->GetTrialRunString().Contains(TEXT("difficulty=Hard")));
	});

	It("gives an enemy the level's max HP, full, and leaves Medium untouched", [this]()
	{
		UCharacterDataComponent *Hard = SpawnEnemy();
		UCharacterDataComponent *Medium = SpawnEnemy();
		UCharacterDataComponent *Easy = SpawnEnemy();
		if (!TestTrue(TEXT("Enemies spawned"), Hard && Medium && Easy)) return;
		const int32 BaseMaxHP = Medium->MaxHP;
		if (!TestTrue(TEXT("Enemy has HP"), BaseMaxHP > 0)) return;

		TestTrue(TEXT("Hard applied"), TrialGate::ApplyEnemyStrength(Hard->GetOwner(),
			TrialGate::GetEnemyStrengthMultiplier(ETrialDifficulty::Hard)));
		TestTrue(TEXT("Medium applied"), TrialGate::ApplyEnemyStrength(Medium->GetOwner(),
			TrialGate::GetEnemyStrengthMultiplier(ETrialDifficulty::Medium)));
		TestTrue(TEXT("Easy applied"), TrialGate::ApplyEnemyStrength(Easy->GetOwner(),
			TrialGate::GetEnemyStrengthMultiplier(ETrialDifficulty::Easy)));

		TestTrue(TEXT("Hard raises max HP"), Hard->MaxHP > BaseMaxHP);
		TestEqual(TEXT("Hard starts full"), Hard->CurrentHP, Hard->MaxHP);
		TestEqual(TEXT("Medium unchanged"), Medium->MaxHP, BaseMaxHP);
		TestTrue(TEXT("Easy lowers max HP"), Easy->MaxHP < BaseMaxHP);
		TestEqual(TEXT("Easy starts full"), Easy->CurrentHP, Easy->MaxHP);
		TestFalse(TEXT("No enemy, nothing applied"), TrialGate::ApplyEnemyStrength(nullptr, 2.0f));
	});

	It("B-293c: the difficulty scales an enemy's damage, not its max HP", [this]()
	{
		UCharacterDataComponent *Hard = SpawnEnemy();
		UCharacterDataComponent *Medium = SpawnEnemy();
		USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
		if (!TestTrue(TEXT("Enemies and effect manager"), Hard && Medium && Effects)) return;
		const int32 BaseMaxHP = Medium->MaxHP;
		TestEqual(TEXT("HP is x1 at Hard"), TrialGate::GetEnemyHealthMultiplier(ETrialDifficulty::Hard), 1.0f, KINDA_SMALL_NUMBER);
		TestTrue(TEXT("Applied"), TrialGate::ApplyEnemyStrength(Hard->GetOwner(), TrialGate::GetEnemyHealthMultiplier(ETrialDifficulty::Hard),
																 TrialGate::GetEnemyStrengthMultiplier(ETrialDifficulty::Hard)));
		TestEqual(TEXT("Max HP unchanged"), Hard->MaxHP, BaseMaxHP);
		TestTrue(TEXT("Damage raised"), Effects->GetTotalStatModifier(Hard->GetOwner(), ESkillEffectType::DamageBuff) > 0.0f);
	});

	It("Q-S9: a Tier F enemy deals x0.4 damage, a Tier E one x0.5 (S-143), a Tier D one is unchanged (ER-48)", [this]()
	{
		UCharacterDataComponent *TierF = SpawnEnemy();
		UCharacterDataComponent *TierE = SpawnEnemy();
		UCharacterDataComponent *TierD = SpawnEnemy();
		USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
		if (!TestTrue(TEXT("Enemies and effect manager"), TierF && TierE && TierD && Effects)) return;
		TestEqual(TEXT("F table entry"), TrialGate::GetEnemyTierDamageMultiplier(EItemTier::F_Tier), 0.4f);
		TestEqual(TEXT("E table entry"), TrialGate::GetEnemyTierDamageMultiplier(EItemTier::E_Tier), 0.5f);
		TestEqual(TEXT("D table entry"), TrialGate::GetEnemyTierDamageMultiplier(EItemTier::D_Tier), 1.0f);

		TestTrue(TEXT("F applied"), TrialGate::ApplyEnemyRankHealth(TierF->GetOwner(), 1.0f, EEncounterRank::Normal));
		TestEqual(TEXT("F: 60% damage down"), Effects->GetTotalStatModifier(TierF->GetOwner(), ESkillEffectType::DamageDebuff), 60.0f,
				  KINDA_SMALL_NUMBER);
		TestTrue(TEXT("E applied"), TrialGate::ApplyEnemyRankHealth(TierE->GetOwner(), 1.0f, EEncounterRank::Normal, /*TierSteps=*/1));
		TestEqual(TEXT("E: 50% damage down"), Effects->GetTotalStatModifier(TierE->GetOwner(), ESkillEffectType::DamageDebuff), 50.0f,
				  KINDA_SMALL_NUMBER);
		TestTrue(TEXT("D applied"), TrialGate::ApplyEnemyRankHealth(TierD->GetOwner(), 1.0f, EEncounterRank::Normal, /*TierSteps=*/2));
		TestEqual(TEXT("D: no damage change"), Effects->GetTotalStatModifier(TierD->GetOwner(), ESkillEffectType::DamageDebuff), 0.0f);
	});

	It("can't be cleansed away", [this]()
	{
		UCharacterDataComponent *Hard = SpawnEnemy();
		USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
		if (!TestTrue(TEXT("Enemy and effect manager"), Hard && Effects)) return;
		TrialGate::ApplyEnemyStrength(Hard->GetOwner(), TrialGate::GetEnemyStrengthMultiplier(ETrialDifficulty::Hard));
		const int32 ScaledMaxHP = Hard->MaxHP;
		TestEqual(TEXT("Max HP buff stays"), Effects->CleanseEffectsByType(Hard->GetOwner(), ESkillEffectType::MaxHPBuff), 0);
		TestEqual(TEXT("Damage buff stays"), Effects->CleanseEffectsByType(Hard->GetOwner(), ESkillEffectType::DamageBuff), 0);
		Hard->RecomputeMaxPools();
		TestEqual(TEXT("Scaled max HP kept"), Hard->MaxHP, ScaledMaxHP);
	});
}

#endif

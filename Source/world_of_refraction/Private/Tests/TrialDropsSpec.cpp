// D-225

#if WITH_DEV_AUTOMATION_TESTS

#include "Equipment/Weapons/WeaponData.h"
#include "Misc/AutomationTest.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Trial/EnemyKit.h"
#include "Trial/EnemyKitRoll.h"
#include "Trial/TrialDrops.h"
#include "Trial/TrialPoolLook.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FTrialDropsSpec, "WoR.Trial.Drops", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static constexpr int32 SEED = 569;
	static constexpr int32 DRAWS = 4000;
	static constexpr float SHARE_SLACK = 0.04f;
END_DEFINE_SPEC(FTrialDropsSpec)

void FTrialDropsSpec::Define()
{
	It("weighs what the enemies used 3 to 1, and drops a worn piece at the tier it was worn", [this]()
	{
		UWeaponData *Used = NewObject<UWeaponData>(GetTransientPackage());
		UWeaponData *Other = NewObject<UWeaponData>(GetTransientPackage());
		const TArray<UObject *> Pool = {Used, Other};
		const TArray<FTrialDropUse> Uses = {{Used, EItemTier::D_Tier}};
		TestEqual(TEXT("used: 3"), TrialDrops::GetWeight(Used, Uses), TrialDrops::USED_WEIGHT);
		TestEqual(TEXT("the rest: 1"), TrialDrops::GetWeight(Other, Uses), TrialDrops::UNUSED_WEIGHT);
		const FTrialTierRange NoTiers{EItemTier::C_Tier, EItemTier::F_Tier};
		FRandomStream Roll(SEED);
		int32 UsedCount = 0;
		bool bWornTier = true;
		for (int32 Draw = 0; Draw < DRAWS; ++Draw)
		{
			const FTrialDrop Drop = TrialDrops::Pick(Pool, Uses, ESpellElement::Fire, NoTiers, Roll);
			if (Drop.Item == Used)
			{
				++UsedCount;
				bWornTier &= Drop.Tier == EItemTier::D_Tier && Drop.bUsed;
			}
		}
		const float Share = static_cast<float>(UsedCount) / DRAWS;
		const float Expected = TrialDrops::USED_WEIGHT / (TrialDrops::USED_WEIGHT + TrialDrops::UNUSED_WEIGHT);
		TestTrue(FString::Printf(TEXT("the used piece about 3 in 4 (%.3f)"), Share), FMath::Abs(Share - Expected) < SHARE_SLACK);
		TestTrue(TEXT("always at the tier it was worn"), bWornTier);
	});

	It("draws a crystal from the zone's tiers, a skill at its own tier, and reads the dropped line", [this]()
	{
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Spell->Tier = EItemTier::E_Tier;
		const FTrialTierRange Range{EItemTier::F_Tier, EItemTier::D_Tier};
		const TArray<UObject *> Pool = {Spell};
		const TArray<UObject *> NoPool;
		const TArray<FTrialDropUse> NoUses;
		FRandomStream Roll(SEED);
		bool bCrystal = false;
		bool bSpell = false;
		for (int32 Draw = 0; Draw < DRAWS && !(bCrystal && bSpell); ++Draw)
		{
			const FTrialDrop Drop = TrialDrops::Pick(Pool, NoUses, ESpellElement::Fire, Range, Roll);
			if (!Drop.Item)
			{
				bCrystal |= Drop.Crystal.Type != ECrystalType::None && Range.Contains(Drop.Tier);
			}
			else
			{
				bSpell |= Drop.Item == Spell && Drop.Tier == EItemTier::E_Tier;
			}
		}
		TestTrue(TEXT("a crystal in the zone's tiers"), bCrystal);
		TestTrue(TEXT("the spell at its own tier"), bSpell);
		FTrialDrop Piece;
		Piece.Item = NewObject<UWeaponData>(GetTransientPackage());
		Piece.Tier = EItemTier::D_Tier;
		TestTrue(TEXT("an unbuilt piece: its name and tier, no word (S-92)"), WoRTrialPoolLook::GetDroppedLine(TrialDrops::MakeView(Piece)).ToString().EndsWith(TEXT("(D)")));
		FTrialDrop FoundSpell;
		FoundSpell.Item = NewObject<USpellData>(GetTransientPackage());
		TestTrue(TEXT("a found skill says to slot it (S-11)"), TrialDrops::MakeView(FoundSpell).bIsSkill && !TrialDrops::MakeView(Piece).bIsSkill);
		TestFalse(TEXT("nothing to give: unset"), TrialDrops::Pick(NoPool, NoUses, ESpellElement::Fire, FTrialTierRange{EItemTier::C_Tier, EItemTier::F_Tier}, Roll).IsSet());
	});

	It("gives a boss's first defeat one of its always-has pieces or skills, at its tier (S-88)", [this]()
	{
		UWeaponData *Sword = NewObject<UWeaponData>(GetTransientPackage());
		USpellData *Immolation = NewObject<USpellData>(GetTransientPackage());
		Immolation->Tier = EItemTier::B_Tier;
		FEnemyKit Kit;
		FEnemyKitPiece SwordPiece;
		SwordPiece.Item = Sword;
		SwordPiece.Tier = EItemTier::A_Tier;
		Kit.Pieces = {SwordPiece, FEnemyKitPiece()};
		Kit.Skills = {Immolation, nullptr};
		FRandomStream Roll(SEED);
		bool bSword = false;
		bool bSpell = false;
		bool bRightTiers = true;
		for (int32 Draw = 0; Draw < DRAWS; ++Draw)
		{
			const FTrialDrop Preset = TrialDrops::PickPreset(Kit, Roll);
			bSword |= Preset.Item == Sword;
			bSpell |= Preset.Item == Immolation;
			bRightTiers &= Preset.Item == Sword ? Preset.Tier == EItemTier::A_Tier : Preset.Item == Immolation && Preset.Tier == EItemTier::B_Tier;
		}
		TestTrue(TEXT("both presets come up, empty entries never"), bSword && bSpell && bRightTiers);
		TestFalse(TEXT("no always-has list: nothing"), TrialDrops::PickPreset(FEnemyKit(), Roll).IsSet());
		TestTrue(TEXT("one counter per boss"), TrialDrops::GetBossDefeatCounter(Sword).ToString().StartsWith(TEXT("BossDefeats.")));
		TestTrue(TEXT("no boss: no counter"), TrialDrops::GetBossDefeatCounter(nullptr).IsNone());
	});
}

#endif

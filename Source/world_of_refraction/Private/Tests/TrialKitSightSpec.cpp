// D-225

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/CharacterData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Misc/AutomationTest.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/EnemyKitRoll.h"
#include "Trial/TrialKitSight.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRTestWorld.h"

BEGIN_DEFINE_SPEC(FTrialKitSightSpec, "WoR.Trial.KitSight", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	const FName KNOWER = TEXT("KitSightKnower");

	static USpellData *MakeSpell(EKitSight Sight)
	{
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Spell->KitSight = Sight;
		return Spell;
	}
END_DEFINE_SPEC(FTrialKitSightSpec)

void FTrialKitSightSpec::Define()
{
	It("reads the variation from the skills a character knows: none, the field one, or always on", [this]()
	{
		FWoRTestWorld TestWorld;
		TestTrue(TEXT("test world created"), TestWorld.Create());
		UPoolSubsystem *Pool = TestWorld.GetSubsystem<UPoolSubsystem>();
		if (!TestNotNull(TEXT("pool"), Pool)) return;
		TestEqual(TEXT("never banked: none"), TrialKitSight::GetKnownSight(*Pool, KNOWER), EKitSight::None);
		Pool->BankSkills(KNOWER, {FSpellInstance(MakeSpell(EKitSight::None))}, {});
		TestEqual(TEXT("an ordinary spell: none"), TrialKitSight::GetKnownSight(*Pool, KNOWER), EKitSight::None);
		Pool->SetSkills(KNOWER, {FSpellInstance(MakeSpell(EKitSight::None)), FSpellInstance(MakeSpell(EKitSight::Field))}, {});
		TestEqual(TEXT("the field variation"), TrialKitSight::GetKnownSight(*Pool, KNOWER), EKitSight::Field);
		Pool->SetSkills(KNOWER, {FSpellInstance(MakeSpell(EKitSight::AlwaysOn)), FSpellInstance(MakeSpell(EKitSight::Field))}, {});
		TestEqual(TEXT("both known: always on wins"), TrialKitSight::GetKnownSight(*Pool, KNOWER), EKitSight::AlwaysOn);
	});

	It("shows the whole kit in full, and only the always-has pieces as the type's shared part", [this]()
	{
		UCharacterData *Enemy = NewObject<UCharacterData>(GetTransientPackage());
		Enemy->Name = TEXT("Wandering Duelist");
		UWeaponData *Own = NewObject<UWeaponData>(GetTransientPackage());
		Own->Name = TEXT("Arming Sword");
		UWeaponData *Rolled = NewObject<UWeaponData>(GetTransientPackage());
		Rolled->Name = TEXT("Hand Axe");
		UAbilityData *Skill = NewObject<UAbilityData>(GetTransientPackage());
		Skill->Name = TEXT("Lunge");
		FRolledEnemyKit Kit;
		FRolledKitPiece &Always = Kit.Pieces.AddDefaulted_GetRef();
		Always.Piece = Own;
		Always.Tier = EItemTier::D_Tier;
		Always.bAlwaysHas = true;
		FRolledKitPiece &FromPool = Kit.Pieces.AddDefaulted_GetRef();
		FromPool.Piece = Rolled;
		Kit.Abilities.Add(Skill);

		const FEnemyKitCard Full = TrialKitSight::MakeCard(*Enemy, Kit, /*bFull=*/true);
		TestEqual(TEXT("its name"), Full.Name.ToString(), FString(TEXT("Wandering Duelist")));
		TestEqual(TEXT("both pieces"), Full.Pieces.Num(), 2);
		TestTrue(TEXT("a piece line names the piece and its tier"), Full.Pieces[0].ToString().Contains(TEXT("Arming Sword")) && Full.Pieces[0].ToString().Contains(TEXT("D")));
		TestTrue(TEXT("its skill"), Full.Skills.Num() == 1 && Full.Skills[0].ToString() == TEXT("Lunge"));
		TestFalse(TEXT("no rank word (D-187)"), Full.ClassLine.ToString().Contains(TEXT("Elite")) || Full.ClassLine.ToString().Contains(TEXT("Boss")));

		const FEnemyKitCard Shared = TrialKitSight::MakeCard(*Enemy, Kit, /*bFull=*/false);
		TestTrue(TEXT("the shared part: the always-has piece only"), Shared.Pieces.Num() == 1 && Shared.Pieces[0].ToString().Contains(TEXT("Arming Sword")));
		TestTrue(TEXT("and no skills"), Shared.Skills.IsEmpty());
	});

	It("S-48 (D-225): the Appraise tag lists what this enemy raises the drop chance of, only what the pool can drop, one crystal tile", [this]()
	{
		UCharacterData *Enemy = NewObject<UCharacterData>(GetTransientPackage());
		Enemy->Name = TEXT("Wandering Duelist");
		UWeaponData *InPool = NewObject<UWeaponData>(GetTransientPackage());
		InPool->Name = TEXT("Arming Sword");
		UWeaponData *NotInPool = NewObject<UWeaponData>(GetTransientPackage());
		NotInPool->Name = TEXT("Own Blade");
		UAbilityData *Skill = NewObject<UAbilityData>(GetTransientPackage());
		Skill->Name = TEXT("Lunge");
		Skill->Tier = EItemTier::B_Tier;
		Skill->RequiredWeaponType = EWeaponType::Spear;
		FRolledEnemyKit Kit;
		for (UWeaponData *Weapon : {InPool, NotInPool, InPool})
		{
			FRolledKitPiece &Piece = Kit.Pieces.AddDefaulted_GetRef();
			Piece.Piece = Weapon;
			Piece.Tier = EItemTier::E_Tier;
			Piece.Crystal.Type = ECrystalType::Garnet;
			Piece.Crystal.Tier = EItemTier::D_Tier;
		}
		Kit.Abilities.Add(Skill);
		FEnemyKitRollInput Input;
		Input.Pool = {InPool, Skill};
		Input.TrialElement = ESpellElement::Fire;
		Input.ZoneRange = {EItemTier::D_Tier, EItemTier::C_Tier};

		FAppraiseTag Tag = TrialKitSight::MakeAppraiseTag(*Enemy, {Kit}, Input);
		TestEqual(TEXT("its name"), Tag.Name.ToString(), FString(TEXT("Wandering Duelist")));
		TestFalse(TEXT("a Mind / Body / Spirit line"), Tag.PillarLine.IsEmpty());
		TArray<FString> Names;
		for (const FAppraiseTile &Tile : Tag.Tiles)
		{
			Names.Add(Tile.Name.ToString());
		}
		TestEqual(TEXT("the pool weapon once, one crystal, the skill; not the weapon the pool cannot drop"), FString::Join(Names, TEXT(", ")),
				  FString(TEXT("Arming Sword, A crystal, Lunge")));
		if (!TestEqual(TEXT("three tiles"), Tag.Tiles.Num(), 3)) return;
		TestTrue(TEXT("the weapon at its used tier"), Tag.Tiles[0].Tier == EItemTier::E_Tier && Tag.Tiles[0].Line.ToString().EndsWith(TEXT(" E tier"), ESearchCase::CaseSensitive));
		const FString CrystalLine = Tag.Tiles[1].Line.ToString();
		TestTrue(TEXT("the crystal names the zone's tiers"), CrystalLine.Contains(TEXT("D"), ESearchCase::CaseSensitive) && CrystalLine.EndsWith(TEXT("C tier"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("the skill at its own tier"), Tag.Tiles[2].Tier == EItemTier::B_Tier);
		TestTrue(TEXT("S-52: the skill shows its weapon kind's icon"),
				 Tag.Tiles[2].Icon.Kind == EWoRIconKind::WeaponType && Tag.Tiles[2].Icon.WeaponType == EWeaponType::Spear);

		UAbilityData *TeammateSkill = NewObject<UAbilityData>(GetTransientPackage());
		TeammateSkill->Name = TEXT("Parry");
		FRolledEnemyKit Teammate;
		Teammate.Abilities.Add(TeammateSkill);
		Input.Pool.Add(TeammateSkill);
		Tag = TrialKitSight::MakeAppraiseTag(*Enemy, {Kit, Teammate}, Input);
		TestTrue(TEXT("a teammate's kit counts too, as in the drop roll (BattleGameMode FightUsed)"), Tag.Tiles.Num() == 4 && Tag.Tiles.Last().Name.ToString() == TEXT("Parry"));

		Input.ZoneRange = {EItemTier::C_Tier, EItemTier::D_Tier};
		Tag = TrialKitSight::MakeAppraiseTag(*Enemy, {Kit}, Input);
		TestEqual(TEXT("no zone tiers: no crystal can drop, so no crystal tile"), Tag.Tiles.Num(), 2);
	});

	It("S-49: the Appraise hint shows only with the skill and an enemy in range; no pawn, no target",[this]()
	{
		const float Near = TrialKitSight::FIELD_RANGE * 0.5f;
		TestFalse(TEXT("no skill: no hint"), TrialKitSight::ShouldHintAppraise(EKitSight::None, Near));
		TestFalse(TEXT("too far: no hint"), TrialKitSight::ShouldHintAppraise(EKitSight::Field, TrialKitSight::FIELD_RANGE + 1.0f));
		TestTrue(TEXT("in range at the edge"), TrialKitSight::ShouldHintAppraise(EKitSight::Field, TrialKitSight::FIELD_RANGE));
		TestTrue(TEXT("always on hints too"), TrialKitSight::ShouldHintAppraise(EKitSight::AlwaysOn, Near));
		TestNull(TEXT("no pawn: no target"), TrialKitSight::FindAppraiseHintTarget(nullptr));
	});

	It("refuses the field use without the skill, out of range or short of EP; the run remembers a type until it ends", [this]()
	{
		const float Near = TrialKitSight::FIELD_RANGE * 0.5f;
		const int32 Enough = TrialKitSight::FIELD_EP_COST;
		TestFalse(TEXT("no skill"), TrialKitSight::GetFieldRefusal(EKitSight::None, Enough, Near).IsEmpty());
		TestFalse(TEXT("too far"), TrialKitSight::GetFieldRefusal(EKitSight::Field, Enough, TrialKitSight::FIELD_RANGE + 1.0f).IsEmpty());
		TestFalse(TEXT("short of EP"), TrialKitSight::GetFieldRefusal(EKitSight::Field, Enough - 1, Near).IsEmpty());
		TestTrue(TEXT("allowed"), TrialKitSight::GetFieldRefusal(EKitSight::Field, Enough, Near).IsEmpty());
		TestTrue(TEXT("always on may use it too"), TrialKitSight::GetFieldRefusal(EKitSight::AlwaysOn, Enough, Near).IsEmpty());

		FWoRTestWorld TestWorld;
		TestTrue(TEXT("test world created"), TestWorld.Create());
		UTrialRunSubsystem *TrialRun = TestWorld.GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("trial run"), TrialRun)) return;
		const FName Bandit = TEXT("Bandit");
		TestFalse(TEXT("not seen yet"), TrialRun->IsKitTypeSeen(Bandit));
		TrialRun->MarkKitTypeSeen(Bandit);
		TrialRun->MarkKitTypeSeen(Bandit);
		TestTrue(TEXT("seen once is seen"), TrialRun->IsKitTypeSeen(Bandit) && TrialRun->GetSeenKitTypeCount() == 1);
	});
}

#endif

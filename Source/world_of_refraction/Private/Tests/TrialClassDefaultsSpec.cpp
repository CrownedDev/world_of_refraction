// D-221

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Crystals/StatStone.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/InventoryData.h"
#include "Inventory/ItemTier.h"
#include "Loadout/LoadoutComponent.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Hub/VoidMarketSubsystem.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "UI/Trial/GateKitModel.h"
#include "UI/Trial/GateKitV5Model.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/LoadoutRules.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Loadout/WornGear.h"
#include "Loadout/WeaponSetRules.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	constexpr EItemTier KIT_TEST_RAISED_TIER = EItemTier::C_Tier;
	constexpr int32 KIT_TEST_GEM_DURABILITY = 5;
	constexpr int32 KIT_TEST_PICKED_ATTACK = 2;
	constexpr int32 KIT_TEST_RUN_SEED = 512;
	const FCrystalId KIT_TEST_GEM(ECrystalType::Garnet, EItemTier::F_Tier);

	FRuntimeAttachedItem KitTestGem()
	{
		FRuntimeAttachedItem Attached;
		Attached.Kind = EAttachedItemKind::Crystal;
		Attached.Crystal = FCrystalAttachment(KIT_TEST_GEM, KIT_TEST_GEM_DURABILITY);
		return Attached;
	}
}

BEGIN_DEFINE_SPEC(FTrialClassDefaultsSpec, "WoR.Trial.ClassDefaults", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	UTrialRunSubsystem *TrialRun = nullptr;
	UCharacterData *Member = nullptr;
	UWeaponData *HomeAsset = nullptr;
	UWeaponData *KitAsset = nullptr;
	UAbilityData *KitSkill = nullptr;
	UClassDefaultLoadoutData *Kits = nullptr;
	FGuid HomeSwordID;
	FGuid MemberId;

	FName Key() const { return UPoolSubsystem::GetCharacterKey(Member); }

	void WearHomeSword()
	{
		FWeaponInventoryEntry Entry = FWeaponInventoryEntry::CreateFromWeapon(HomeAsset);
		Entry.PersistentID = FGuid::NewGuid();
		Entry.Tier = EItemTier::S_Tier;
		Pool->SetGearOwner(Entry.PersistentID, Key());
		Pool->SetWearer(Entry.PersistentID, Key());
		Pool->UpdateWeapon(Entry);
		HomeSwordID = Entry.PersistentID;
		FWornGear Worn;
		Worn.Equipment.SetNum(WornGearLayout::FIRST_ADAPTER_INDEX);
		Worn.Equipment[WornGearLayout::PRIMARY_INDEX].GearID = HomeSwordID;
		Worn.ActiveGearID = HomeSwordID;
		Worn.EvolutionID = FGuid::NewGuid();
		Worn.InnateSpells.Add(NewObject<USpellData>(GetTransientPackage()));
		Pool->SetWornGear(Key(), Worn);
		FWheelPick Pick;
		Pick.FieldAttackIndex = KIT_TEST_PICKED_ATTACK;
		Pick.bPicked = true;
		Pool->SetWheelPick(Key(), Pick);
	}

	AActor *SpawnMemberPawn() { return SpawnMemberPawn(Member, MemberId); }

	AActor *SpawnMemberPawn(UCharacterData *Data, const FGuid &Id)
	{
		AActor *Actor = TestWorld->GetWorld()->SpawnActor<AActor>();
		if (!Actor)
		{
			return nullptr;
		}
		FWoRTestWorld::AddComponent<UCrystalInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UEvolutionInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UCurrencyComponent>(Actor);
		FWoRTestWorld::AddComponent<UInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<ULoadoutComponent>(Actor);
		UCharacterDataComponent *CharComp = NewObject<UCharacterDataComponent>(Actor);
		CharComp->CharacterData = Data;
		CharComp->PartyMemberId = Id;
		Actor->AddInstanceComponent(CharComp);
		CharComp->RegisterComponent();
		return Actor;
	}

	FGuid KitSwordID() const
	{
		const FClassDefaultKitIDs *IDs = Pool->GetClassDefaultKit(Key());
		return IDs && !IDs->Pieces.IsEmpty() ? IDs->Pieces[WornGearLayout::PRIMARY_INDEX] : FGuid();
	}
END_DEFINE_SPEC(FTrialClassDefaultsSpec)

void FTrialClassDefaultsSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("world"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		Member = FWoRTestWorld::NewCharacterData();
		Member->Name = TEXT("Kit tester");
		Member->CharacterClass = ECharacterClass::Generic;
		HomeAsset = NewObject<UWeaponData>(GetTransientPackage());
		KitAsset = NewObject<UWeaponData>(GetTransientPackage());
		KitSkill = NewObject<UAbilityData>(GetTransientPackage());
		Kits = NewObject<UClassDefaultLoadoutData>(GetTransientPackage());
		FClassDefaultLoadout &Kit = Kits->Defaults.Add(ECharacterClass::Generic);
		FClassDefaultPiece &Sword = Kit.Pieces.AddDefaulted_GetRef();
		Sword.Piece = KitAsset;
		Sword.SkillPicks.Add(KitSkill);
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party) || !TestNotNull(TEXT("Pool"), Pool) || !TestNotNull(TEXT("Trial run"), TrialRun)) return;
		Party->Members.Empty();
		FPartyMember &PartyMember = Party->Members.AddDefaulted_GetRef();
		PartyMember.PawnClass = ACombatCharacter::StaticClass();
		PartyMember.CharacterData = Member;
		PartyMember.MemberId = FGuid::NewGuid();
		MemberId = PartyMember.MemberId;
		TrialRun->SetClassDefaultLoadouts(TSoftObjectPtr<UClassDefaultLoadoutData>(Kits));
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		TrialRun = nullptr;
		TestWorld.Reset();
	});

	It("starts a character picked up inside the run on its class kit, taken on the run (B-552, D-239)", [this]()
	{
		if (!Pool || !TrialRun) return;
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UCharacterData *Recruit = FWoRTestWorld::NewCharacterData();
		Recruit->Name = TEXT("Recruit");
		Recruit->CharacterClass = ECharacterClass::Generic;
		TestFalse(TEXT("outside a run it joins ungeared"), TrialRun->StartRecruitOnKit(Recruit, UPoolSubsystem::GetCharacterKey(Recruit)));
		TrialRun->StartRunGearAndGold();
		if (!TestTrue(TEXT("joins"), PartySession && PartySession->InviteRunMember(ACombatCharacter::StaticClass(), Recruit))) return;
		const FName RecruitKey = UPoolSubsystem::GetCharacterKey(Recruit);
		const FWornGear *Worn = Pool->GetWornGear(RecruitKey);
		const FClassDefaultKitIDs *IDs = Pool->GetClassDefaultKit(RecruitKey);
		if (!TestNotNull(TEXT("a record"), Worn) || !TestTrue(TEXT("its own kit"), IDs && !IDs->Pieces.IsEmpty())) return;
		const FGuid KitID = IDs->Pieces[WornGearLayout::PRIMARY_INDEX];
		TestEqual(TEXT("it wears its kit sword"), Worn->Equipment[WornGearLayout::PRIMARY_INDEX].GearID, KitID);
		TestTrue(TEXT("taken on the run"), Pool->IsOnRun(KitID));
		TestNotEqual(TEXT("not the first member's"), KitID, KitSwordID());
	});

	It("Q-S83: a recruit picked up in the run knows its class kit's skills; they stay behind when it leaves, a skill it found goes to the host", [this]()
	{
		if (!Pool || !TrialRun) return;
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UAbilityData *RecruitKitSkill = NewObject<UAbilityData>(GetTransientPackage());
		FClassDefaultPiece &Piece = Kits->Defaults.Add(ECharacterClass::Resonator).Pieces.AddDefaulted_GetRef();
		Piece.Piece = KitAsset;
		Piece.SkillPicks.Add(RecruitKitSkill);
		UCharacterData *Recruit = FWoRTestWorld::NewCharacterData();
		Recruit->Name = TEXT("Recruit");
		Recruit->CharacterClass = ECharacterClass::Resonator;
		Pool->BankSkills(Key(), {}, {});
		TrialRun->StartRunGearAndGold();
		if (!TestTrue(TEXT("joins"), PartySession && PartySession->InviteRunMember(ACombatCharacter::StaticClass(), Recruit))) return;
		const FName RecruitKey = UPoolSubsystem::GetCharacterKey(Recruit);
		TestTrue(TEXT("it knows its kit skill for the run, so the slotted skill stays"), Pool->KnowsAbility(RecruitKey, RecruitKitSkill));
		UAbilityData *Found = NewObject<UAbilityData>(GetTransientPackage());
		TestTrue(TEXT("it learns a skill in the run"), Pool->LearnSkillCopy(RecruitKey, Found));
		TestEqual(TEXT("it leaves"), PartySession->DismissRunMembers(), 1);
		TestFalse(TEXT("its kit skill doesn't reach the host"), Pool->KnowsAbility(Key(), RecruitKitSkill));
		TestTrue(TEXT("the skill it found does (D-152, Q-361c)"), Pool->KnowsAbility(Key(), Found));
		Pool->EndRunLayer();
	});

	It("S-83b: wor.Party.RecruitForRun end to end: a Generic on a weaponless class kit starts on the starter weapon and knows its skills; at a kept run's end the host gains the skill it learned in the run, not its own or kit skills (D-152, Q-361c, Q-S83)", [this]()
	{
		if (!Pool || !TrialRun) return;
		UAbilityData *SecondSkill = NewObject<UAbilityData>(GetTransientPackage());
		UAbilityData *AuthoredSkill = NewObject<UAbilityData>(GetTransientPackage());
		Kits->Defaults[ECharacterClass::Generic].Pieces.Reset();  // as the real class kit: the weapon comes from the Gate pick
		Kits->StarterList.Weapons = {KitAsset};
		Kits->StarterList.Abilities = {KitSkill, SecondSkill};
		UCharacterData *Recruit = FWoRTestWorld::NewCharacterData();
		Recruit->Name = TEXT("Recruit");
		Recruit->CharacterClass = ECharacterClass::Generic;
		Recruit->Inventory = NewObject<UInventoryData>(GetTransientPackage());
		Recruit->Inventory->Abilities = {AuthoredSkill};
		Pool->BankSkills(Key(), {}, {});
		TrialRun->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), KIT_TEST_RUN_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		TrialRun->StartRunGearAndGold();
		// a kit skill only the recruit carries: the host slotted the starter skills itself, and Q-525 keeps its own slotted ones at a kept end
		UAbilityData *RecruitKitOnly = NewObject<UAbilityData>(GetTransientPackage());
		Kits->Defaults[ECharacterClass::Generic].StartingSkills = {RecruitKitOnly};
		IConsoleManager::Get().ProcessUserConsoleInput(*FString::Printf(TEXT("wor.Party.RecruitForRun %s"), *Recruit->GetPathName()), *GLog,
													   TestWorld->GetWorld());
		const FName RecruitKey = UPoolSubsystem::GetCharacterKey(Recruit);
		const FWornGear *Worn = Pool->GetWornGear(RecruitKey);
		if (!TestTrue(TEXT("it joined with a primary"), Worn && Worn->Equipment.IsValidIndex(WornGearLayout::PRIMARY_INDEX))) return;
		const FWeaponInventoryEntry *Weapon = Pool->FindWeaponInPool(Worn->Equipment[WornGearLayout::PRIMARY_INDEX].GearID);
		TestTrue(TEXT("the starter weapon, not a stock refill"), Weapon && Weapon->Weapon == KitAsset);
		TestTrue(TEXT("it knows the first starter skill, so it isn't greyed"), Pool->KnowsAbility(RecruitKey, KitSkill));
		TestTrue(TEXT("and the second"), Pool->KnowsAbility(RecruitKey, SecondSkill));
		TestTrue(TEXT("and its kit's starting skill"), Pool->KnowsAbility(RecruitKey, RecruitKitOnly));
		UAbilityData *LearnedInRun = NewObject<UAbilityData>(GetTransientPackage());
		UAbilityData *LearnedUnslotted = NewObject<UAbilityData>(GetTransientPackage());
		TestTrue(TEXT("it learns two skills in the run"), Pool->LearnSkillCopy(RecruitKey, LearnedInRun) && Pool->LearnSkillCopy(RecruitKey, LearnedUnslotted));
		FWornGear Slotting = *Worn;
		Slotting.Equipment[WornGearLayout::PRIMARY_INDEX].AssignedAbilities.Add(LearnedInRun);
		Pool->SetWornGear(RecruitKey, Slotting);
		TrialRun->FinishRun();  // a kept run's end: the hand-over, CloseRun (hub lists back, Q-523), then DismissRunMembers
		const UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		TestTrue(TEXT("the recruit has left"), Party && !Party->Members.ContainsByPredicate([Recruit](const FPartyMember &M) { return M.CharacterData == Recruit; }));
		TestTrue(TEXT("the host keeps the slotted skill it learned in the run (D-152, Q-361c)"), Pool->KnowsAbility(Key(), LearnedInRun));
		TestFalse(TEXT("not the unslotted one (ER-65h, Q-525)"), Pool->KnowsAbility(Key(), LearnedUnslotted));
		TestFalse(TEXT("the recruit's own skill doesn't reach the host"), Pool->KnowsAbility(Key(), AuthoredSkill));
		TestFalse(TEXT("nor its kit skill (Q-S83)"), Pool->KnowsAbility(Key(), RecruitKitOnly));
	});

	It("S-83c: a recruit's fight pawn wears its kit record, a skill it slots there is written back, kept through a reload, and handed over at a kept end", [this]()
	{
		if (!Pool || !TrialRun) return;
		UAbilityData *SecondSkill = NewObject<UAbilityData>(GetTransientPackage());
		Kits->Defaults[ECharacterClass::Generic].Pieces.Reset();  // as the real class kit: the weapon comes from the Gate pick
		Kits->StarterList.Weapons = {KitAsset};
		Kits->StarterList.Abilities = {KitSkill, SecondSkill};
		UCharacterData *Recruit = FWoRTestWorld::NewCharacterData();
		Recruit->Name = TEXT("Recruit");
		Recruit->CharacterClass = ECharacterClass::Generic;
		Recruit->Inventory = NewObject<UInventoryData>(GetTransientPackage());
		Pool->BankSkills(Key(), {}, {});
		TrialRun->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), KIT_TEST_RUN_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		TrialRun->StartRunGearAndGold();
		IConsoleManager::Get().ProcessUserConsoleInput(*FString::Printf(TEXT("wor.Party.RecruitForRun %s"), *Recruit->GetPathName()), *GLog,
													   TestWorld->GetWorld());
		const UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		const FPartyMember *Seat = Party ? Party->Members.FindByPredicate([Recruit](const FPartyMember &M) { return M.CharacterData == Recruit; }) : nullptr;
		if (!TestNotNull(TEXT("the recruit has a seat"), Seat)) return;
		const FGuid RecruitId = Seat->MemberId;
		const FName RecruitKey = UPoolSubsystem::GetCharacterKey(Recruit);
		const auto PrimaryOf = [](const AActor *Pawn) -> const FWeaponLoadoutEntry *
		{
			const UInventoryComponent *Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
			return Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)
					   ? &Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon : nullptr;
		};

		AActor *FirstFight = SpawnMemberPawn(Recruit, RecruitId);
		const FWeaponLoadoutEntry *Primary = PrimaryOf(FirstFight);
		if (!TestNotNull(TEXT("the fight pawn has a loadout"), Primary)) return;
		TestTrue(TEXT("it fights with the kit's starter weapon, not a stock refill"), Primary->WeaponEntry.Weapon == KitAsset);
		const TArray<UAbilityData *> KitSlots = Primary->GetSkillSlotAbilities();
		TestTrue(TEXT("with the kit's skills slotted, so it has Skills in the fight"), KitSlots.Contains(KitSkill));

		UAbilityData *LearnedInRun = NewObject<UAbilityData>(GetTransientPackage());
		TestTrue(TEXT("it learns a skill in the run"), Pool->LearnSkillCopy(RecruitKey, LearnedInRun));
		UInventoryComponent *Inventory = FirstFight->FindComponentByClass<UInventoryComponent>();
		TArray<UAbilityData *> &Picks =Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon.WeaponEntry.SkillPicks;
		if (!TestTrue(TEXT("a skill place to slot into"), Picks.Num() > 0)) return;
		Picks.Last() = LearnedInRun;
		Inventory->WriteWornGear();  // what the loadout screen does after a change
		const FWornGear *Worn = Pool->GetWornGear(RecruitKey);
		TestTrue(TEXT("the slot is written to its record"), Worn && Worn->Equipment.IsValidIndex(WornGearLayout::PRIMARY_INDEX) &&
																Worn->Equipment[WornGearLayout::PRIMARY_INDEX].AssignedAbilities.Contains(LearnedInRun));
		FirstFight->Destroy();

		AActor *AfterReload = SpawnMemberPawn(Recruit, RecruitId);  // the next fight, or the map after it
		const FWeaponLoadoutEntry *Reloaded = PrimaryOf(AfterReload);
		TestTrue(TEXT("after a reload the slot still holds it"), Reloaded && Reloaded->GetSkillSlotAbilities().Contains(LearnedInRun));
		AfterReload->Destroy();

		TrialRun->FinishRun();
		TestTrue(TEXT("a kept end hands the slotted skill to the host"), Pool->KnowsAbility(Key(), LearnedInRun));
		TestFalse(TEXT("S-92: the recruit's own list keeps none of its kit's skills (PA-15)"), Pool->KnowsAbility(RecruitKey, KitSkill));
		TestFalse(TEXT("S-92: nor the one it handed to the host"), Pool->KnowsAbility(RecruitKey, LearnedInRun));
	});

	It("S-83c: a run-only member with no run kit leaves a hub record of its character alone", [this]()
	{
		if (!Pool) return;
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		if (!TestNotNull(TEXT("party"), Party)) return;
		UCharacterData *Visitor = FWoRTestWorld::NewCharacterData();
		Visitor->Name = TEXT("Run-only visitor");
		Visitor->CharacterClass = ECharacterClass::Generic;
		FPartyMember &Seat = Party->Members.AddDefaulted_GetRef();
		Seat.PawnClass = ACombatCharacter::StaticClass();
		Seat.CharacterData = Visitor;
		Seat.MemberId = FGuid::NewGuid();
		Seat.bRunOnly = true;
		const FName VisitorKey = UPoolSubsystem::GetCharacterKey(Visitor);
		FWornGear HubRecord;
		HubRecord.Equipment.AddDefaulted();
		HubRecord.Equipment[0].AssignedAbilities = {KitSkill};
		Pool->SetWornGear(VisitorKey, HubRecord);
		AActor *Pawn = SpawnMemberPawn(Visitor, Seat.MemberId);
		UInventoryComponent *Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
		if (!TestNotNull(TEXT("pawn inventory"), Inventory)) return;
		Inventory->WriteWornGear();
		const FWornGear *After = Pool->GetWornGear(VisitorKey);
		TestTrue(TEXT("its hub record is not written over"), After && After->SameAs(HubRecord));
	});

	It("S-85b: out of wipes a recruit's slotted run-learned skill reaches the host 3 tiers lower, never below F; a quit hands none (ER-65h, Q-525)", [this]()
	{
		if (!Pool) return;
		const FName From = TEXT("Recruit");
		UAbilityData *Strong = NewObject<UAbilityData>(GetTransientPackage());
		UAbilityData *Weak = NewObject<UAbilityData>(GetTransientPackage());
		Pool->BankSkills(Key(), {}, {});
		Pool->BankSkills(From, {}, {});
		TestTrue(TEXT("both run lists begin"), Pool->BeginRunSkills(Key(), {}, {}) && Pool->BeginRunSkills(From, {}, {}));
		TestTrue(TEXT("it learns both in the run"), Pool->LearnSkillCopy(From, Strong) && Pool->LearnSkillCopy(From, Weak));
		TMap<FName, FPoolSkills> Skills = Pool->GetCharacterSkills();
		for (FAbilityInstance &Instance : Skills[From].Abilities)
		{
			Instance.Tier = Instance.Ability == Strong ? EItemTier::B_Tier : EItemTier::F_Tier;
		}
		Pool->RestoreCharacterSkills(Skills);
		FWornGear Worn;
		Worn.Equipment.AddDefaulted();
		Worn.Equipment[0].AssignedAbilities = {Strong, Weak};
		Pool->SetWornGear(From, Worn);

		TestEqual(TEXT("a quit hands none"), Pool->HandOverRunLearnedSkills(From, Key(), {}, EPoolRunEnding::Quit), 0);
		TestEqual(TEXT("out of wipes both go"), Pool->HandOverRunLearnedSkills(From, Key(), {}, EPoolRunEnding::Lost), 2);
		const FPoolSkills *HostHub = Pool->GetRunStartSkills().Find(Key());
		const FAbilityInstance *Got = HostHub ? HostHub->Abilities.FindByPredicate([Strong](const FAbilityInstance &I) { return I.Ability == Strong; }) : nullptr;
		const FAbilityInstance *GotWeak = HostHub ? HostHub->Abilities.FindByPredicate([Weak](const FAbilityInstance &I) { return I.Ability == Weak; }) : nullptr;
		if (!TestNotNull(TEXT("into the host's hub list"), Got) || !TestNotNull(TEXT("both"), GotWeak)) return;
		TestEqual(TEXT("3 tiers lower"), static_cast<int32>(Got->Tier),
				  static_cast<int32>(TierHelpers::GetTierFromValue(TierHelpers::GetTierValue(EItemTier::B_Tier) - GearTierLoss::RANKS_LOST_ON_LOST_RUN)));
		TestEqual(TEXT("an F stays F"), static_cast<int32>(GotWeak->Tier), static_cast<int32>(EItemTier::F_Tier));
		TestEqual(TEXT("a second hand-over adds no copy (Q-361c)"), Pool->HandOverRunLearnedSkills(From, Key(), {}, EPoolRunEnding::Lost), 0);
	});

	It("starts the trial on the class kit whatever the hub wore; home gear stays owned at home", [this]()
	{
		if (!Pool || !TrialRun) return;
		WearHomeSword();
		TrialRun->StartRunGearAndGold();
		const FWornGear *Worn = Pool->GetWornGear(Key());
		const FGuid KitID = KitSwordID();
		if (!TestNotNull(TEXT("a record"), Worn) || !TestTrue(TEXT("a kit sword"), KitID.IsValid())) return;
		TestEqual(TEXT("the kit sword is worn"), Worn->Equipment[WornGearLayout::PRIMARY_INDEX].GearID, KitID);
		TestEqual(TEXT("and in hand"), Worn->ActiveGearID, KitID);
		TestTrue(TEXT("the wheel pick is cleared"), Worn->WheelPick == FWheelPick());
		TestTrue(TEXT("the kit goes on the run"), Pool->IsOnRun(KitID));
		TestFalse(TEXT("the home sword stays home"), Pool->IsOnRun(HomeSwordID));
		TestNotNull(TEXT("still owned"), Pool->FindWeaponInPool(HomeSwordID));
		TestEqual(TEXT("still the member's"), Pool->GetGearOwner(HomeSwordID), Key());
		const FWornGear *Start = Pool->GetRunStartWornGear().Find(Key());
		TestTrue(TEXT("the run-start copy is the hub's (a quit puts it back)"), Start && Start->ActiveGearID == HomeSwordID);
		Pool->EndRunLayer();
	});

	It("resets the kit each start: tier, sockets (the crystal back to the inventory, not a find) and skills", [this]()
	{
		if (!Pool || !TrialRun) return;
		TrialRun->StartRunGearAndGold();
		Pool->EndRunLayer();
		const FGuid KitID = KitSwordID();
		const FWeaponInventoryEntry *Kept = Pool->FindWeaponInPool(KitID);
		if (!TestNotNull(TEXT("the kit sword"), Kept)) return;
		FWeaponInventoryEntry Changed = *Kept;
		Changed.Tier = KIT_TEST_RAISED_TIER;
		Changed.AttachedItem = KitTestGem();
		Pool->UpdateWeapon(Changed);
		const int32 HeldBefore = Pool->GetCarriedCount(Key(), KIT_TEST_GEM) + Pool->GetStoredCount(KIT_TEST_GEM);

		TrialRun->StartRunGearAndGold();
		const FWeaponInventoryEntry *Reset = Pool->FindWeaponInPool(KitID);
		if (!TestNotNull(TEXT("the same kit sword"), Reset)) return;
		TestEqual(TEXT("its authored tier"), Reset->Tier, FWeaponInventoryEntry::CreateFromWeapon(KitAsset).Tier);
		TestTrue(TEXT("its socket empty"), Reset->AttachedItem.IsEmpty());
		const FWornGear *Worn = Pool->GetWornGear(Key());
		const FLoadoutSlot *KitEntry = Worn ? Worn->Equipment.FindByPredicate([&KitID](const FLoadoutSlot &E) { return E.GearID == KitID; }) : nullptr;
		TestTrue(TEXT("its authored skills, on the worn entry (D-224)"), KitEntry && KitEntry->AssignedAbilities.Num() == 1 && KitEntry->AssignedAbilities[0] == KitSkill);
		TestTrue(TEXT("and none on the piece"), Reset->SkillPicks.IsEmpty());
		TestEqual(TEXT("the crystal is back in the inventory"),
				  Pool->GetCarriedCount(Key(), KIT_TEST_GEM) + Pool->GetStoredCount(KIT_TEST_GEM), HeldBefore + 1);
		const int32 *AtStart = Pool->GetRunStartItems().Find(StatStone::Normalize(KIT_TEST_GEM));
		TestTrue(TEXT("held at the run's start, so not a find"), AtStart && *AtStart == HeldBefore + 1);
		Pool->EndRunLayer();
	});

	It("Q-S33 point 10: sockets the Gate set's gem from the member's own, gives it back at the next start, and leaves the socket empty with none owned", [this]()
	{
		if (!Pool || !TrialRun) return;
		const FCrystalId Unowned(ECrystalType::Sapphire, EItemTier::F_Tier);
		FClassDefaultLoadout StartKit;
		FClassDefaultPiece &Picked = StartKit.Pieces.AddDefaulted_GetRef();
		Picked.Piece = KitAsset;
		Picked.Crystal = KIT_TEST_GEM;
		TrialRun->SetStartKit(Key(), StartKit);
		Pool->CarryOrStore(Key(), KIT_TEST_GEM, 1);
		const auto OwnedGems = [this]() { return Pool->GetCarriedCount(Key(), KIT_TEST_GEM) + Pool->GetStoredCount(KIT_TEST_GEM); };
		const int32 Before = OwnedGems();

		for (int32 Run = 0; Run < 2; ++Run)
		{
			TrialRun->StartRunGearAndGold();
			const FWeaponInventoryEntry *Kit = Pool->FindWeaponInPool(KitSwordID());
			if (!TestNotNull(TEXT("the kit sword"), Kit)) return;
			TestTrue(TEXT("its own garnet socketed"), Kit->AttachedItem.IsCrystal() && Kit->AttachedItem.Crystal.Id == KIT_TEST_GEM);
			TestFalse(TEXT("as the member's own gem, not a prebuilt one"), Kit->bPrebuilt);
			TestEqual(TEXT("taken from the inventory, once"), OwnedGems(), Before - 1);
			Pool->EndRunLayer();
			const FWeaponInventoryEntry *Home = Pool->FindWeaponInPool(KitSwordID());
			TestTrue(TEXT("the run's end empties the kit socket"), Home && Home->AttachedItem.IsEmpty());
			TestEqual(TEXT("and the garnet is home in the inventory between runs"), OwnedGems(), Before);
		}
		TrialRun->StartRunGearAndGold();
		Pool->CloseRun(EPoolRunEnding::Lost);
		TestEqual(TEXT("a lost run gives it back too"), OwnedGems(), Before);

		Picked.Crystal = Unowned;
		TrialRun->SetStartKit(Key(), StartKit);
		TrialRun->StartRunGearAndGold();
		const FWeaponInventoryEntry *Bare = Pool->FindWeaponInPool(KitSwordID());
		TestTrue(TEXT("a gem it doesn't own: the socket stays empty"), Bare && Bare->AttachedItem.IsEmpty());
		TestEqual(TEXT("and the garnet is back"), OwnedGems(), Before);
		Pool->EndRunLayer();
	});

	It("keeps the character's own evolution and innate spells", [this]()
	{
		if (!Pool || !TrialRun) return;
		WearHomeSword();
		const FWornGear Hub = *Pool->GetWornGear(Key());
		TrialRun->StartRunGearAndGold();
		const FWornGear *Worn = Pool->GetWornGear(Key());
		if (!TestNotNull(TEXT("a record"), Worn)) return;
		TestEqual(TEXT("its evolution"), Worn->EvolutionID, Hub.EvolutionID);
		TestTrue(TEXT("its innate spells"), Worn->InnateSpells == Hub.InnateSpells);
		Pool->EndRunLayer();
	});

	It("starts every run on the loadout set at the Gate, its skills slotted, until it is changed (D-288)", [this]()
	{
		if (!Pool || !TrialRun) return;
		UWeaponData *PickedAsset = NewObject<UWeaponData>(GetTransientPackage());
		UAbilityData *FirstSkill = NewObject<UAbilityData>(GetTransientPackage());
		UAbilityData *SecondSkill = NewObject<UAbilityData>(GetTransientPackage());
		FClassDefaultLoadout StartKit;
		FClassDefaultPiece &Picked = StartKit.Pieces.AddDefaulted_GetRef();
		Picked.Piece = PickedAsset;
		Picked.SkillPicks = {FirstSkill, SecondSkill};
		TrialRun->SetStartKit(Key(), StartKit);

		for (int32 Run = 0; Run < 2; ++Run)
		{
			TrialRun->StartRunGearAndGold();
			const FWornGear *Worn = Pool->GetWornGear(Key());
			if (!TestNotNull(TEXT("a record"), Worn)) return;
			const FLoadoutSlot &Primary = Worn->Equipment[WornGearLayout::PRIMARY_INDEX];
			const FWeaponInventoryEntry *Weapon = Pool->FindWeaponInPool(Primary.GearID);
			TestTrue(TEXT("the picked weapon, not the class table's"), Weapon && Weapon->Weapon == PickedAsset);
			TestTrue(TEXT("its two skills slotted"), Primary.AssignedAbilities == TArray<TObjectPtr<UAbilityData>>({FirstSkill, SecondSkill}));
			TestTrue(TEXT("on the run"), Pool->IsOnRun(Primary.GearID));
			Pool->EndRunLayer();
		}

		Picked.Piece = KitAsset;
		Picked.SkillPicks = {SecondSkill};
		TrialRun->SetStartKit(Key(), StartKit);
		TrialRun->StartRunGearAndGold();
		const FLoadoutSlot &Changed = Pool->GetWornGear(Key())->Equipment[WornGearLayout::PRIMARY_INDEX];
		const FWeaponInventoryEntry *Weapon = Pool->FindWeaponInPool(Changed.GearID);
		TestTrue(TEXT("a changed loadout swaps the weapon"), Weapon && Weapon->Weapon == KitAsset);
		TestTrue(TEXT("and its skills"), Changed.AssignedAbilities == TArray<TObjectPtr<UAbilityData>>({SecondSkill}));
		Pool->EndRunLayer();
	});

	It("S-33h-fix (D-306): a kit saved under the old 5 cells starts the run on what its cells buy, as the Gate shows it", [this]()
	{
		if (!Pool || !TrialRun) return;
		const FLoadoutClassLimits Limits = LoadoutClassTable::Get(ECharacterClass::Generic);
		if (!TestTrue(TEXT("a Generic may carry adapters"), Limits.MaxAdapters > 0)) return;
		TestEqual(TEXT("no Starting Cells bought"), WoRGateKit::GetExtraCells(Pool->GetGameInstance()), 0);
		FStartKitPick OldPick;
		OldPick.Weapon = NewObject<UWeaponData>(GetTransientPackage());
		OldPick.Adapters.Add(NewObject<URingData>(GetTransientPackage()));
		OldPick.ExtraCells = LoadoutConstants::LOADOUT_TOTAL_BUDGET - StartKitRules::GATE_BASE_CELLS;  // the old 5-cell budget
		const FClassDefaultLoadout OldKit = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, OldPick);
		const auto CountAdapters = [](const FClassDefaultLoadout &Kit)
		{ return Kit.Pieces.FilterByPredicate([](const FClassDefaultPiece &Piece) { return Cast<URingData>(Piece.Piece) != nullptr; }).Num(); };
		if (!TestEqual(TEXT("the old kit holds the weapon and the adapter"), CountAdapters(OldKit), 1)) return;
		TrialRun->SetStartKit(Key(), OldKit);

		FStartKitPick Gate = WoRGateKit::PickFromKit(OldKit);
		Gate.ExtraCells = 0;
		const FStartKitPick Shown = WoRGateKitV5::FitPickToCells(ECharacterClass::Generic, Gate);
		TestTrue(TEXT("the Gate shows the weapon alone"), Shown.Weapon == OldPick.Weapon && Shown.Adapters.IsEmpty());
		TestEqual(TEXT("the run's kit is fitted the same"), CountAdapters(WoRGateKitV5::FitKitToCells(ECharacterClass::Generic, OldKit, 0)), 0);

		TrialRun->StartRunGearAndGold();
		const FWornGear *Worn = Pool->GetWornGear(Key());
		if (!TestNotNull(TEXT("a record"), Worn)) return;
		const FWeaponInventoryEntry *Weapon = Pool->FindWeaponInPool(Worn->Equipment[WornGearLayout::PRIMARY_INDEX].GearID);
		TestTrue(TEXT("starts on the weapon its 1 cell buys"), Weapon && Weapon->Weapon == OldPick.Weapon);
		int32 WornAdapters = 0;
		for (int32 Index = WornGearLayout::FIRST_ADAPTER_INDEX; Index < Worn->Equipment.Num(); ++Index)
		{
			WornAdapters += Pool->FindRingInPool(Worn->Equipment[Index].GearID) ? 1 : 0;
		}
		TestEqual(TEXT("not the adapter it has no cell for"), WornAdapters, 0);
		Pool->EndRunLayer();
	});

	It("brings the Gate kit's skills into the fight loadout built from the worn record, and back (D-288, S-6b check 5)", [this]()
	{
		if (!Pool || !TrialRun) return;
		UAbilityData *SecondSkill = NewObject<UAbilityData>(GetTransientPackage());
		FStartKitPick Pick;
		Pick.Weapon = KitAsset;
		Pick.Skills = {KitSkill, SecondSkill};
		TrialRun->SetStartKit(Key(), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick));
		TrialRun->StartRunGearAndGold();
		const FWornGear *Worn = Pool->GetWornGear(Key());
		if (!TestNotNull(TEXT("a record"), Worn)) return;
		const FWeaponInventoryEntry *Sword = Pool->FindWeaponInPool(Worn->Equipment[WornGearLayout::PRIMARY_INDEX].GearID);
		if (!TestNotNull(TEXT("the kit sword"), Sword)) return;
		AActor *Actor = TestWorld->GetWorld()->SpawnActor<AActor>();
		UInventoryComponent *Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Actor);
		Inventory->Weapons = {*Sword};
		const FCombatLoadout Built = FCombatLoadout::CreateFromWornGear(*Worn, ECharacterClass::Generic, Inventory, nullptr);
		TestEqual(TEXT("the fight's sword fills its skill slots"), Built.PrimaryWeapon.GetSkillSlotAbilities().Num(),
				  FMath::Min(Pick.Skills.Num(), Built.PrimaryWeapon.GetSkillSlotCount()));
		const FWornGear Back = Built.ToWornGear(ECharacterClass::Generic);
		TestTrue(TEXT("and writing it back keeps the picks"), Back.Equipment.IsValidIndex(WornGearLayout::PRIMARY_INDEX) &&
																  !Back.Equipment[WornGearLayout::PRIMARY_INDEX].AssignedAbilities.IsEmpty());
		Pool->EndRunLayer();
	});

	It("gives an F Gate starting set two skill places, in the Gate, the worn record and the fight, and the fight uses both (D-305)", [this]()
	{
		if (!Pool || !TrialRun) return;
		KitAsset->Tier = EItemTier::F_Tier;
		HomeAsset->Tier = EItemTier::F_Tier;
		UAbilityData *SecondSkill = NewObject<UAbilityData>(GetTransientPackage());
		FStartKitPick Pick;
		Pick.Weapon = KitAsset;
		Pick.Skills = {KitSkill, SecondSkill};
		TestEqual(TEXT("the Gate shows two places"), UClassDefaultLoadoutData::GetStartSetSkillSlots(Pick), WeaponSetRules::STARTER_SET_MIN_SKILL_SLOTS);
		TrialRun->SetStartKit(Key(), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick));
		TrialRun->StartRunGearAndGold();
		const FWornGear *Worn = Pool->GetWornGear(Key());
		if (!TestNotNull(TEXT("a record"), Worn)) return;
		const FLoadoutSlot &Primary = Worn->Equipment[WornGearLayout::PRIMARY_INDEX];
		const FWeaponInventoryEntry *Sword = Pool->FindWeaponInPool(Primary.GearID);
		if (!TestNotNull(TEXT("the kit sword"), Sword)) return;
		TestTrue(TEXT("the minted kit sword is a Gate starter"), Sword->bGateStarter);
		TestEqual(TEXT("at F"), Sword->Tier, EItemTier::F_Tier);
		TestEqual(TEXT("the worn record keeps both picks"), Primary.AssignedAbilities.Num(), WeaponSetRules::STARTER_SET_MIN_SKILL_SLOTS);
		AActor *Actor = TestWorld->GetWorld()->SpawnActor<AActor>();
		UInventoryComponent *Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Actor);
		Inventory->Weapons = {*Sword};
		const FCombatLoadout Built = FCombatLoadout::CreateFromWornGear(*Worn, ECharacterClass::Generic, Inventory, nullptr);
		TestEqual(TEXT("the fight's sword has two places"), Built.PrimaryWeapon.GetSkillSlotCount(), WeaponSetRules::STARTER_SET_MIN_SKILL_SLOTS);
		const TArray<UAbilityData *> InFight = Built.GetAllAbilities();
		TestTrue(TEXT("the fight offers the first skill"), InFight.Contains(KitSkill));
		TestTrue(TEXT("and the second"), InFight.Contains(SecondSkill));
		FWeaponLoadoutEntry Home;
		Home.WeaponEntry = FWeaponInventoryEntry::CreateFromWeapon(HomeAsset);
		TestEqual(TEXT("an F weapon that is not a starter keeps D-175's one place"), Home.GetSkillSlotCount(),
				  CrystalEffectTable::SlotsForContainerTier(EItemTier::F_Tier));
		Pool->EndRunLayer();
	});

	It("puts a Refractor's three Gate spells in its innate places for the run (D-288)", [this]()
	{
		if (!Pool || !TrialRun) return;
		WearHomeSword();
		FStartKitPick Pick;
		for (int32 Index = 0; Index < StartKitRules::REFRACTOR_SPELLS; ++Index)
		{
			Pick.Spells.Add(NewObject<USpellData>(GetTransientPackage()));
		}
		const FClassDefaultLoadout StartKit = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Caster, Pick);
		TrialRun->SetStartKit(Key(), StartKit);
		TrialRun->StartRunGearAndGold();
		const FWornGear *Worn = Pool->GetWornGear(Key());
		TestTrue(TEXT("its innate places hold the picks"), Worn && Worn->InnateSpells == StartKit.InnateSpellPicks);
		const FWornGear *Start = Pool->GetRunStartWornGear().Find(Key());
		TestTrue(TEXT("its home innate spells wait at home"), Start && Start->InnateSpells.Num() == 1 && !StartKit.InnateSpellPicks.Contains(Start->InnateSpells[0]));
		const TArray<TObjectPtr<USpellData>> Home = Start ? Start->InnateSpells : TArray<TObjectPtr<USpellData>>();
		TestEqual(TEXT("D-297.3: no free run Energy Potions"), Pool->GetCarriedCount(Key(), StartKitRules::GetRefractorEnergyPotion()), 0);
		Pool->CloseRun(EPoolRunEnding::Kept);
		const FWornGear *After = Pool->GetWornGear(Key());
		TestTrue(TEXT("a kept run gives its own innate spells back"), After && After->InnateSpells == Home);
	});

	It("D-297.3: a Refractor with no Gate kit gets no free potions; it brings its own from its inventory, the Void Market's extra supply on top", [this]()
	{
		if (!Pool || !TrialRun) return;
		UVoidMarketSubsystem *Market = UVoidMarketSubsystem::Get(TestWorld->GetWorld());
		if (!TestNotNull(TEXT("market"), Market)) return;
		FVoidMarketUpgrade Pouch;
		Pouch.Id = TEXT("Pouch");
		Pouch.Kind = EVoidUpgradeKind::StarterItemSupply;
		Pouch.Amount = 1;
		UVoidMarketData *Data = NewObject<UVoidMarketData>(GetTransientPackage());
		Data->Upgrades = {Pouch};
		Market->SetDataForTest(Data);
		Market->GrantForDebug(Pouch.Id);

		Member->CharacterClass = ECharacterClass::Caster;
		Member->Inventory = NewObject<UInventoryData>(GetTransientPackage());
		Kits->StarterList.Spells = {NewObject<USpellData>(GetTransientPackage())};
		const FCrystalId Potion = StartKitRules::GetRefractorEnergyPotion();
		const int32 Owned = 6;
		Pool->CarryOrStore(Key(), Potion, Owned);
		TrialRun->StartRunGearAndGold();
		const int32 Brought = StartKitRules::GetStartItemCap(Potion.Tier) + Pouch.Amount;
		TestTrue(TEXT("no run supply is given"), Pool->GetRunSupplyItems().IsEmpty());
		TestEqual(TEXT("its own potions, up to the tier cap plus the extra supply"), Pool->GetCarriedCount(Key(), Potion), Brought);
		TestEqual(TEXT("the rest wait at home"), Pool->GetStoredCount(Potion), Owned - Brought);
		Pool->CloseRun(EPoolRunEnding::Quit);
		TestEqual(TEXT("all back in its pouch after a quit"), Pool->GetCarriedCount(Key(), Potion), Owned);
		Market->SetDataForTest(nullptr);
		Market->ResetForDebug();
	});

	It("keeps the class kit's starting skills and a same piece's crystal under a Gate kit; an empty Gate kit keeps the class gear (D-288)", [this]()
	{
		if (!Pool || !TrialRun) return;
		FClassDefaultLoadout &ClassKit = Kits->Defaults[ECharacterClass::Generic];
		ClassKit.StartingSkills.Add(KitSkill);
		ClassKit.Pieces[WornGearLayout::PRIMARY_INDEX].Crystal = KIT_TEST_GEM;
		UAbilityData *GateSkill = NewObject<UAbilityData>(GetTransientPackage());
		FStartKitPick Pick;
		Pick.Weapon = KitAsset;
		Pick.Skills = {GateSkill};
		const FClassDefaultLoadout Applied = UClassDefaultLoadoutData::ApplyStartKit(&ClassKit, UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick));
		TestTrue(TEXT("the class kit's starting skills stay"), Applied.StartingSkills == ClassKit.StartingSkills);
		TestTrue(TEXT("the same sword keeps its crystal"), Applied.Pieces[WornGearLayout::PRIMARY_INDEX].Crystal == KIT_TEST_GEM);
		TestTrue(TEXT("with the Gate's skills"), Applied.Pieces[WornGearLayout::PRIMARY_INDEX].SkillPicks == TArray<TObjectPtr<UAbilityData>>({GateSkill}));

		Pick.Weapon = NewObject<UWeaponData>(GetTransientPackage());
		const FClassDefaultLoadout Other = UClassDefaultLoadoutData::ApplyStartKit(&ClassKit, UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick));
		TestFalse(TEXT("another weapon takes no crystal"), Other.Pieces[WornGearLayout::PRIMARY_INDEX].Crystal == KIT_TEST_GEM);

		const FClassDefaultLoadout Empty = UClassDefaultLoadoutData::ApplyStartKit(&ClassKit, UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, FStartKitPick()));
		TestTrue(TEXT("an empty Gate kit keeps the class gear"), Empty.Pieces.Num() == ClassKit.Pieces.Num() && Empty.Pieces[WornGearLayout::PRIMARY_INDEX].Piece == KitAsset);
	});

	It("D-297: brings the Gate's items from the inventory up to the tier cap, the rest waits at home; any end gives back what is unused, a quit takes the finds", [this]()
	{
		if (!Pool || !TrialRun) return;
		const int32 Owned = 5;
		const int32 Used = 1;
		const int32 Found = 2;  // ER-65b counts: a quit takes back only what is held above the run's start, so one find replaces the used one
		const FCrystalId Unpicked(ECrystalType::Sapphire, EItemTier::F_Tier);
		const int32 UnpickedOwned = 2;
		const int32 Cap = StartKitRules::GetStartItemCap(KIT_TEST_GEM.Tier);
		if (!TestTrue(TEXT("the cap leaves some at home"), Cap < Owned)) return;
		Pool->CarryOrStore(Key(), KIT_TEST_GEM, Owned);
		Pool->CarryOrStore(Key(), Unpicked, UnpickedOwned);
		FStartKitPick Pick;
		Pick.Items = {KIT_TEST_GEM};
		TrialRun->SetStartKit(Key(), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick));

		for (const EPoolRunEnding Ending : {EPoolRunEnding::Kept, EPoolRunEnding::Lost, EPoolRunEnding::Quit})
		{
			TrialRun->StartRunGearAndGold();
			TestEqual(TEXT("the picked kind up to its cap"), Pool->GetCarriedCount(Key(), KIT_TEST_GEM), Cap);
			TestEqual(TEXT("its other copies at home"), Pool->GetStoredCount(KIT_TEST_GEM), Owned - Cap);
			TestEqual(TEXT("an unpicked kind stays home"), Pool->GetCarriedCount(Key(), Unpicked), 0);
			TestTrue(TEXT("no run supply is given"), Pool->GetRunSupplyItems().IsEmpty());
			TestEqual(TEXT("picked as a fight item when it has a use"), Pool->IsFightItem(Key(), KIT_TEST_GEM), UPoolSubsystem::CanBeFightItem(KIT_TEST_GEM));
			Pool->TakeCarried(Key(), KIT_TEST_GEM, Used);
			Pool->CarryOrStore(Key(), KIT_TEST_GEM, Found);
			Pool->CloseRun(Ending);
			const bool bQuit = Ending == EPoolRunEnding::Quit;
			TestEqual(bQuit ? TEXT("quit: back to what it owned, the finds above that taken back") : TEXT("kept or wiped: the unused and the finds come home (D-297.5)"),
					  Pool->GetCarriedCount(Key(), KIT_TEST_GEM), bQuit ? Owned : Owned - Used + Found);
			TestEqual(TEXT("nothing left in storage"), Pool->GetStoredCount(KIT_TEST_GEM), 0);
			TestEqual(TEXT("the unpicked kind is back in the pouch"), Pool->GetCarriedCount(Key(), Unpicked), UnpickedOwned);
			TestTrue(TEXT("no hold left"), Pool->GetRunHomeHold().IsEmpty());
			const int32 OverOwned = Pool->GetCarriedCount(Key(), KIT_TEST_GEM) - Owned;  // back to Owned for the next ending
			Pool->TakeCarried(Key(), KIT_TEST_GEM, OverOwned);
		}
	});

	It("starts the kit with the Void Market's tier and item supply upgrades (D-288)", [this]()
	{
		if (!Pool || !TrialRun) return;
		UVoidMarketSubsystem *Market = UVoidMarketSubsystem::Get(TestWorld->GetWorld());
		if (!TestNotNull(TEXT("market"), Market)) return;
		FVoidMarketUpgrade Honed;
		Honed.Id = TEXT("Honed");
		Honed.Kind = EVoidUpgradeKind::StarterTier;
		Honed.Amount = 1;
		FVoidMarketUpgrade Pouch;
		Pouch.Id = TEXT("Pouch");
		Pouch.Kind = EVoidUpgradeKind::StarterItemSupply;
		Pouch.Amount = 1;
		UVoidMarketData *Data = NewObject<UVoidMarketData>(GetTransientPackage());
		Data->Upgrades = {Honed, Pouch};
		Market->SetDataForTest(Data);
		Market->GrantForDebug(Honed.Id);
		Market->GrantForDebug(Pouch.Id);

		FStartKitPick Pick;
		Pick.Weapon = KitAsset;
		Pick.Items = {KIT_TEST_GEM};
		const int32 Owned = 9;
		Pool->CarryOrStore(Key(), KIT_TEST_GEM, Owned);
		TrialRun->SetStartKit(Key(), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick));
		TrialRun->StartRunGearAndGold();
		TestEqual(TEXT("one more of each item kind over the tier cap (D-297.1)"), Pool->GetCarriedCount(Key(), KIT_TEST_GEM),
				  StartKitRules::GetStartItemCap(KIT_TEST_GEM.Tier) + Pouch.Amount);
		const FClassDefaultKitIDs *IDs = Pool->GetClassDefaultKit(Key());
		const FWeaponInventoryEntry *Weapon = IDs && IDs->Pieces.IsValidIndex(WornGearLayout::PRIMARY_INDEX) ? Pool->FindWeaponInPool(IDs->Pieces[WornGearLayout::PRIMARY_INDEX]) : nullptr;
		if (TestNotNull(TEXT("the kit weapon"), Weapon))
		{
			const EItemTier Authored = FWeaponInventoryEntry::CreateFromWeapon(KitAsset).Tier;
			TestEqual(TEXT("one tier up"), TierHelpers::GetTierValue(Weapon->Tier), TierHelpers::GetTierValue(Authored) + Honed.Amount);
		}
		Pool->CloseRun(EPoolRunEnding::Quit);
		Market->SetDataForTest(nullptr);
		Market->ResetForDebug();
	});

	It("D-297.3: a Refractor's Gate kit without items gets no potions; its own potions wait at home", [this]()
	{
		if (!Pool || !TrialRun) return;
		Member->CharacterClass = ECharacterClass::Caster;
		Member->Inventory = NewObject<UInventoryData>(GetTransientPackage());
		const FCrystalId Potion = StartKitRules::GetRefractorEnergyPotion();
		const int32 HubPotions = 2;
		Pool->CarryOrStore(Key(), Potion, HubPotions);
		FStartKitPick Pick;
		Pick.Spells = {NewObject<USpellData>(GetTransientPackage())};
		TrialRun->SetStartKit(Key(), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Caster, Pick));
		TrialRun->StartRunGearAndGold();
		TestEqual(TEXT("no potion carried"), Pool->GetCarriedCount(Key(), Potion), 0);
		TestTrue(TEXT("no run supply"), Pool->GetRunSupplyItems().IsEmpty());
		Pool->CloseRun(EPoolRunEnding::Quit);
		TestEqual(TEXT("its potions back after the run"), Pool->GetCarriedCount(Key(), Potion), HubPotions);
	});

	It("D-297: a Refractor drinks the potions it brought; the extract brings home its unused and held ones", [this]()
	{
		if (!Pool || !TrialRun) return;
		const FCrystalId Potion = StartKitRules::GetRefractorEnergyPotion();
		const int32 HubPotions = 5;
		const int32 Brought = StartKitRules::GetStartItemCap(Potion.Tier);
		const int32 Drinks = 2;
		const auto Total = [this, &Potion]() { return Pool->GetCarriedCount(Key(), Potion) + Pool->GetStoredCount(Potion); };
		Member->CharacterClass = ECharacterClass::Caster;
		Member->Inventory = NewObject<UInventoryData>(GetTransientPackage());
		Pool->CarryOrStore(Key(), Potion, HubPotions);
		FStartKitPick Pick;
		Pick.Spells = {NewObject<USpellData>(GetTransientPackage())};
		Pick.Items = {Potion};
		TrialRun->SetStartKit(Key(), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Caster, Pick));
		TrialRun->StartRunGearAndGold();
		TestEqual(TEXT("it brings its own potions up to the cap"), Pool->GetCarriedCount(Key(), Potion), Brought);
		AActor *Fighter = SpawnMemberPawn();
		UCrystalInventoryComponent *Crystals = Fighter ? Fighter->FindComponentByClass<UCrystalInventoryComponent>() : nullptr;
		ULoadoutComponent *Loadout = Fighter ? Fighter->FindComponentByClass<ULoadoutComponent>() : nullptr;
		if (!TestNotNull(TEXT("crystals"), Crystals) || !TestNotNull(TEXT("loadout"), Loadout)) return;
		Crystals->BindSharedItems(Pool, Key());
		for (int32 Drink = 0; Drink < Drinks; ++Drink)
		{
			TestTrue(TEXT("drinks a potion from its pouch"), Loadout->UseCarriedItem(Potion));
		}
		Pool->CloseRun(EPoolRunEnding::Kept);
		TestEqual(TEXT("the drunk ones are gone, the rest are home"), Total(), HubPotions - Drinks);
		TestEqual(TEXT("all in its pouch"), Pool->GetCarriedCount(Key(), Potion), HubPotions - Drinks);
	});

	It("D-297 (S-38): a run-only Refractor fights from the host's pouch, which keeps the host's picks; it holds nothing itself", [this]()
	{
		if (!Pool || !TrialRun) return;
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		if (!TestNotNull(TEXT("party"), Party)) return;
		const FCrystalId Potion = StartKitRules::GetRefractorEnergyPotion();
		const int32 HubPotions = 1;
		UCharacterData *Recruit = FWoRTestWorld::NewCharacterData();
		Recruit->Name = TEXT("Run-only Refractor");
		Recruit->CharacterClass = ECharacterClass::Caster;
		FPartyMember &Seat = Party->Members.AddDefaulted_GetRef();
		Seat.PawnClass = ACombatCharacter::StaticClass();
		Seat.CharacterData = Recruit;
		Seat.MemberId = FGuid::NewGuid();
		Seat.bRunOnly = true;
		const FName RecruitKey = UPoolSubsystem::GetCharacterKey(Recruit);
		const FName FightPouch = PartySession->GetPouchKey(RecruitKey);
		TestEqual(TEXT("it fights from the host's pouch"), FightPouch, Key());
		const auto Total = [this, &Potion, RecruitKey]()
		{ return Pool->GetCarriedCount(Key(), Potion) + Pool->GetCarriedCount(RecruitKey, Potion) + Pool->GetStoredCount(Potion); };
		Pool->CarryOrStore(Key(), Potion, HubPotions);
		FStartKitPick HostPick;
		HostPick.Items = {Potion};
		TrialRun->SetStartKit(Key(), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, HostPick));
		FStartKitPick Pick;
		Pick.Spells = {NewObject<USpellData>(GetTransientPackage())};
		TrialRun->SetStartKit(RecruitKey, UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Caster, Pick));
		TrialRun->StartRunGearAndGold();
		TestEqual(TEXT("no free run potions"), Total(), HubPotions);
		TestEqual(TEXT("the host's picked potion stays in the pouch it fights from"), Pool->GetCarriedCount(FightPouch, Potion), HubPotions);
		TestFalse(TEXT("the run-only member holds nothing of its own"), Pool->GetRunHomeHold().Contains(RecruitKey));
		Pool->CloseRun(EPoolRunEnding::Kept);
		TestEqual(TEXT("the extract keeps the host's potion"), Total(), HubPotions);
	});

	It("keeps the Gate kits through a save and load; a load drops kits the save doesn't hold (D-288)", [this]()
	{
		if (!Pool || !TrialRun) return;
		FStartKitPick SwordPick;
		SwordPick.Weapon = KitAsset;
		SwordPick.Skills = {KitSkill, NewObject<UAbilityData>(GetTransientPackage())};
		SwordPick.Items = {KIT_TEST_GEM};
		FClassDefaultLoadout SwordKit = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, SwordPick);
		// S-33f step 2: the set's off hand and crystal are saved too (set here directly: the pair and socket rules have their own spec)
		SwordKit.Pieces[WornGearLayout::PRIMARY_INDEX].OffHand = KitAsset;
		SwordKit.Pieces[WornGearLayout::PRIMARY_INDEX].Crystal = KIT_TEST_GEM;
		FStartKitPick RingPick;
		RingPick.Adapters = {NewObject<URingData>(GetTransientPackage()), NewObject<URingData>(GetTransientPackage())};
		RingPick.ExtraCells = 1;  // D-306: the Gate's 1 cell plus one bought, so both rings fit
		const FClassDefaultLoadout RingKit = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Resonator, RingPick);
		const FName RingKey(TEXT("Ring tester"));
		TrialRun->SetStartKit(Key(), SwordKit);
		TrialRun->SetStartKit(RingKey, RingKit);
		const TArray<FSavedStartKit> Saved = USaveSubsystem::CaptureStartKits(*TrialRun);

		const FName StaleKey(TEXT("Stale tester"));
		TrialRun->SetStartKit(StaleKey, SwordKit);
		USaveSubsystem::RestoreStartKits(Saved, *TrialRun);
		TestNull(TEXT("a kit the save doesn't hold is gone"), TrialRun->GetStartKit(StaleKey));
		const FClassDefaultLoadout *Sword = TrialRun->GetStartKit(Key());
		if (!TestTrue(TEXT("the sword kit is back"), Sword && Sword->Pieces.Num() == SwordKit.Pieces.Num())) return;
		TestTrue(TEXT("its weapon"), Sword->Pieces[WornGearLayout::PRIMARY_INDEX].Piece == KitAsset);
		TestTrue(TEXT("its skills, in order"), Sword->Pieces[WornGearLayout::PRIMARY_INDEX].SkillPicks == SwordKit.Pieces[WornGearLayout::PRIMARY_INDEX].SkillPicks);
		TestTrue(TEXT("its off hand and crystal (S-33f step 2)"), Sword->Pieces[WornGearLayout::PRIMARY_INDEX].OffHand == KitAsset &&
				 Sword->Pieces[WornGearLayout::PRIMARY_INDEX].Crystal == KIT_TEST_GEM);
		TestEqual(TEXT("its active place"), Sword->ActiveIndex, SwordKit.ActiveIndex);
		TestTrue(TEXT("its items (Q-S6b)"), Sword->ItemPicks == SwordKit.ItemPicks && !Sword->ItemPicks.IsEmpty());
		const FClassDefaultLoadout *Rings = TrialRun->GetStartKit(RingKey);
		if (!TestTrue(TEXT("the ring kit keeps its places"), Rings && Rings->Pieces.Num() == RingKit.Pieces.Num())) return;
		TestNull(TEXT("an empty place stays empty"), Rings->Pieces[WornGearLayout::PRIMARY_INDEX].Piece.Get());
		TestTrue(TEXT("the second ring in its place"), Rings->Pieces[WornGearLayout::FIRST_ADAPTER_INDEX + 1].Piece == RingPick.Adapters[1]);

		USaveSubsystem::RestoreStartKits({}, *TrialRun);
		TestTrue(TEXT("a new game clears every kit"), TrialRun->GetAllStartKits().IsEmpty());

		FSavedRun SavedRun;
		SavedRun.RunInnatePicks = {Key()};
		FSavedCrystalStack &Supply = SavedRun.RunSupplyItems.AddDefaulted_GetRef();
		Supply.Type = static_cast<uint8>(KIT_TEST_GEM.Type);
		Supply.Tier = KIT_TEST_GEM.Tier;
		Supply.Count = StartKitRules::STARTER_ITEM_COUNT;
		USaveSubsystem::RestoreSavedRunLayer(SavedRun, *Pool);
		TestTrue(TEXT("a resumed run still gives the Gate's innate spells back"), Pool->GetRunInnatePicks().Contains(Key()));
		TestEqual(TEXT("and still takes its unused supply back (Q-S6d)"), Pool->GetRunSupplyItems().FindRef(KIT_TEST_GEM), StartKitRules::STARTER_ITEM_COUNT);
		Pool->EndRunLayer();
	});

	It("keeps the worn gear with no kit, and on a resumed run", [this]()
	{
		if (!Pool || !TrialRun) return;
		WearHomeSword();
		TrialRun->SetClassDefaultLoadouts(TSoftObjectPtr<UClassDefaultLoadoutData>());
		TrialRun->StartRunGearAndGold();
		TestEqual(TEXT("no kit: the home sword is still worn"), Pool->GetWornGear(Key())->ActiveGearID, HomeSwordID);
		TestTrue(TEXT("and goes on the run"), Pool->IsOnRun(HomeSwordID));
		TestNull(TEXT("nothing minted"), Pool->GetClassDefaultKit(Key()));
		Pool->EndRunLayer();

		TrialRun->SetClassDefaultLoadouts(TSoftObjectPtr<UClassDefaultLoadoutData>(Kits));
		TrialRun->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), KIT_TEST_RUN_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		TestEqual(TEXT("a resumed run wears what was saved"), Pool->GetWornGear(Key())->ActiveGearID, HomeSwordID);
		TestNull(TEXT("and mints nothing"), Pool->GetClassDefaultKit(Key()));
		Pool->EndRunLayer();
	});

	It("keeps the Gate kit's skills slotted with the hub pawn alive at the start, on the trial's pawn (D-288, S-6b check 5)", [this]()
	{
		if (!Pool || !TrialRun) return;
		UAbilityData *SecondSkill = NewObject<UAbilityData>(GetTransientPackage());
		FStartKitPick Pick;
		Pick.Weapon = KitAsset;
		Pick.Skills = {KitSkill, SecondSkill};
		TrialRun->SetStartKit(Key(), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick));
		UInventoryData *Authored = NewObject<UInventoryData>(GetTransientPackage());  // a real member's: without one the pawn gets an empty loadout
		Authored->Weapons = {HomeAsset};
		FSavedLoadout HomeLoadout;
		HomeLoadout.RequiredClass = ECharacterClass::Generic;
		HomeLoadout.PrimarySlotType = EPrimarySlotType::Weapon;
		HomeLoadout.PrimaryWeapon = HomeAsset;
		Authored->SavedLoadouts = {HomeLoadout};
		Member->Inventory = Authored;
		AActor *Hub = SpawnMemberPawn();
		if (!TestNotNull(TEXT("hub pawn"), Hub)) return;
		TrialRun->StartRunGearAndGold();
		const auto RecordPicks = [this]()
		{
			const FWornGear *Worn = Pool->GetWornGear(Key());
			return Worn && Worn->Equipment.IsValidIndex(WornGearLayout::PRIMARY_INDEX) ? Worn->Equipment[WornGearLayout::PRIMARY_INDEX].AssignedAbilities.Num() : 0;
		};
		TestEqual(TEXT("the hub pawn leaves the Gate kit's picks in the record"), RecordPicks(), Pick.Skills.Num());
		const UInventoryComponent *HubInventory = Hub->FindComponentByClass<UInventoryComponent>();
		TestTrue(TEXT("S-28: the hub pawn wears the Gate kit's sword at once, as the record does"),
				 HubInventory && HubInventory->SavedLoadouts.IsValidIndex(HubInventory->ActiveLoadoutIndex) &&
					 HubInventory->SavedLoadouts[HubInventory->ActiveLoadoutIndex].PrimaryWeapon.WeaponEntry.Weapon == KitAsset);
		Hub->Destroy();
		AActor *Trial = SpawnMemberPawn();
		const UInventoryComponent *Inventory = Trial ? Trial->FindComponentByClass<UInventoryComponent>() : nullptr;
		if (!TestNotNull(TEXT("trial inventory"), Inventory) || !TestTrue(TEXT("a loadout"), Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))) return;
		const FWeaponLoadoutEntry &Primary = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon;
		TestEqual(TEXT("the trial pawn's sword has its skills slotted"), Primary.GetSkillSlotAbilities().Num(),
				  FMath::Min(Pick.Skills.Num(), Primary.GetSkillSlotCount()));
		TestEqual(TEXT("and the record still holds them"), RecordPicks(), Pick.Skills.Num());
		Pool->EndRunLayer();
	});

	It("teaches a Refractor's Gate spells for the run, banked from its asset when not spawned yet, so the fight keeps them (D-288, S-6b check 6)", [this]()
	{
		if (!Pool || !TrialRun) return;
		Member->CharacterClass = ECharacterClass::Caster;
		UInventoryData *Authored = NewObject<UInventoryData>(GetTransientPackage());
		USpellData *OwnSpell = NewObject<USpellData>(GetTransientPackage());
		Authored->Spells = {OwnSpell};
		FSavedLoadout Empty;
		Empty.RequiredClass = ECharacterClass::Caster;
		Authored->SavedLoadouts = {Empty};
		Member->Inventory = Authored;
		FStartKitPick Pick;
		for (int32 Index = 0; Index < StartKitRules::REFRACTOR_SPELLS; ++Index)
		{
			Pick.Spells.Add(NewObject<USpellData>(GetTransientPackage()));
		}
		TrialRun->SetStartKit(Key(), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Caster, Pick));
		TrialRun->StartRunGearAndGold();
		AActor *Fighter = SpawnMemberPawn();
		UInventoryComponent *Inventory = Fighter ? Fighter->FindComponentByClass<UInventoryComponent>() : nullptr;
		ULoadoutComponent *Loadout = Fighter ? Fighter->FindComponentByClass<ULoadoutComponent>() : nullptr;
		if (!TestNotNull(TEXT("inventory"), Inventory) || !TestNotNull(TEXT("loadout"), Loadout) ||
			!TestTrue(TEXT("a loadout in use"), Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))) return;
		for (USpellData *Spell : Pick.Spells)
		{
			TestTrue(TEXT("the pawn knows each Gate spell"), Inventory->HasSpell(Spell));
		}
		Loadout->PrepareForBattle(Inventory);
		TestEqual(TEXT("the fight keeps the three in its innate places"), Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].InnateSpells.Num(),
				  StartKitRules::REFRACTOR_SPELLS);
		Pool->EndRunLayer();
		const FPoolSkills *Home = Pool->GetCharacterSkills().Find(Key());
		TestTrue(TEXT("its own spell, banked from its asset, is back when the run ends (D-224)"),
				 Home && Home->Spells.ContainsByPredicate([OwnSpell](const FSpellInstance &I) { return I.Spell == OwnSpell; }));
	});

	It("starts a member with no Gate kit on the starter list's first picks, its skills known (D-288)", [this]()
	{
		if (!Pool || !TrialRun) return;
		UAbilityData *SecondSkill = NewObject<UAbilityData>(GetTransientPackage());
		Kits->StarterList.Weapons = {KitAsset};
		Kits->StarterList.Abilities = {KitSkill, SecondSkill};
		const FCrystalId FirstItem(ECrystalType::Garnet, EItemTier::F_Tier);
		const FCrystalId SecondItem(ECrystalType::Sapphire, EItemTier::F_Tier);
		const FCrystalId ThirdItem(ECrystalType::Emerald, EItemTier::F_Tier);
		Member->Inventory = NewObject<UInventoryData>(GetTransientPackage());  // banked from it at the start
		for (const FCrystalId &Item : {FirstItem, SecondItem, ThirdItem})
		{
			Pool->CarryOrStore(Key(), Item, 1);  // D-297.1: the default items are its inventory's first kinds
		}
		TrialRun->StartRunGearAndGold();
		TestTrue(TEXT("no run supply"), Pool->GetRunSupplyItems().IsEmpty());
		TestEqual(TEXT("the first item kind is brought"), Pool->GetCarriedCount(Key(), FirstItem), 1);
		TestEqual(TEXT("and the second"), Pool->GetCarriedCount(Key(), SecondItem), 1);
		TestEqual(TEXT("only the first two kinds: the third waits at home"), Pool->GetCarriedCount(Key(), ThirdItem), 0);
		TestEqual(TEXT("in storage"), Pool->GetStoredCount(ThirdItem), 1);
		const FWornGear *Worn = Pool->GetWornGear(Key());
		if (!TestNotNull(TEXT("a record"), Worn) || !TestTrue(TEXT("a primary"), Worn->Equipment.IsValidIndex(WornGearLayout::PRIMARY_INDEX))) return;
		const FLoadoutSlot &Primary = Worn->Equipment[WornGearLayout::PRIMARY_INDEX];
		const FWeaponInventoryEntry *Sword = Pool->FindWeaponInPool(Primary.GearID);
		TestTrue(TEXT("the starter weapon"), Sword && Sword->Weapon == KitAsset);
		TestTrue(TEXT("with the first two skills slotted"), Primary.AssignedAbilities == TArray<TObjectPtr<UAbilityData>>({KitSkill, SecondSkill}));
		const FPoolSkills *Skills = Pool->GetCharacterSkills().Find(Key());
		TestTrue(TEXT("and known for the run"), Skills && Skills->Abilities.ContainsByPredicate([SecondSkill](const FAbilityInstance &I) { return I.Ability == SecondSkill; }));
		Pool->EndRunLayer();
	});

	It("D-297.3: gives a Broken Darkness member no free run crystals (D-289 point 5 is gone)", [this]()
	{
		if (!Pool || !TrialRun) return;
		Member->CharacterClass = ECharacterClass::Caster;  // no class row and no starter picks: no kit of any kind
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		const FCrystalId Sapphire(ECrystalType::Sapphire, EItemTier::F_Tier);
		Kits->StarterList.Items = {Garnet, Sapphire};
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		if (!TestTrue(TEXT("one member"), Party && Party->Members.Num() == 1)) return;
		Party->Members[0].bBrokenDarkness = true;
		TrialRun->StartRunGearAndGold();
		TestTrue(TEXT("no run supply"), Pool->GetRunSupplyItems().IsEmpty());
		TestEqual(TEXT("no crystal appears"), Pool->GetCarriedCount(Key(), Garnet) + Pool->GetCarriedCount(Key(), Sapphire), 0);
		Pool->EndRunLayer();
	});

	It("puts the starter list's first picks over a new game's picked kit when no Gate kit is set (D-288: Gate kit > starter list > class kit)", [this]()
	{
		if (!Pool || !TrialRun) return;
		const UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		if (!TestNotNull(TEXT("party"), Party) || !TestEqual(TEXT("one member"), Party->Members.Num(), 1)) return;
		Party->Members[0].Picks.Name = TEXT("Ash");  // D-228: a new game's picks
		Party->Members[0].Picks.Class = ECharacterClass::Generic;
		Party->Members[0].Picks.Weapons = {EWeaponType::Sword};
		Kits->StarterList.Weapons = {HomeAsset};
		TrialRun->StartRunGearAndGold();
		const FWornGear *Worn = Pool->GetWornGear(Key());
		const FWeaponInventoryEntry *Primary = Worn && Worn->Equipment.IsValidIndex(WornGearLayout::PRIMARY_INDEX)
			? Pool->FindWeaponInPool(Worn->Equipment[WornGearLayout::PRIMARY_INDEX].GearID) : nullptr;
		TestTrue(TEXT("the starter list's weapon"), Primary && Primary->Weapon == HomeAsset);
		Pool->EndRunLayer();
	});

	It("keeps a run-only recruit with no Gate kit on its class kit, not the starter list (D-288)", [this]()
	{
		if (!Pool || !TrialRun) return;
		const UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		if (!TestNotNull(TEXT("party"), Party) || !TestEqual(TEXT("one member"), Party->Members.Num(), 1)) return;
		Party->Members[0].bRunOnly = true;
		Kits->StarterList.Weapons = {HomeAsset};
		TrialRun->StartRunGearAndGold();
		const FWeaponInventoryEntry *Worn = Pool->FindWeaponInPool(KitSwordID());
		TestTrue(TEXT("the class kit's weapon"), Worn && Worn->Weapon == KitAsset);
		TestTrue(TEXT("is the one worn"), Pool->GetWornGear(Key()) && Pool->GetWornGear(Key())->ActiveGearID == KitSwordID());
		Pool->EndRunLayer();
	});
}

#endif

// D-181

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Blueprint/UserWidget.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/PlayerBuild.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Field/FieldSkillTypes.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Trial/LevelDropPlacement.h"
#include "Infusion/ElementColors.h"
#include "Party/Party.h"
#include "Hub/InteractPrompt.h"
#include "Memory/MemorySpot.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRestSpot.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Combat/Battle/BattleHUDView.h"
#include "UI/Hub/HubHUDModel.h"
#include "UI/Hub/HubHUDWidget.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "WoRGameNames.h"
#include "WoRTestWorld.h"

namespace
{
	constexpr float HUB_HUD_TEST_JUST_CHANGED = 1.0f;
	constexpr float HUB_HUD_TEST_NEVER_CHANGED = -1.0f;
	constexpr int32 HUB_HUD_TEST_RUN_SEED = 503;
	constexpr int32 HUB_HUD_TEST_GEAR_MAX_HP = 3;
	constexpr int32 HUB_HUD_TEST_WORLD_LEVELS = 2;
	constexpr int32 HUB_HUD_TEST_MAX_HEALTH_POINTS = 20;
	const EInteractVerb HUB_HUD_TEST_VERBS[] = {EInteractVerb::Talk, EInteractVerb::Enter, EInteractVerb::Return,
												EInteractVerb::Invite, EInteractVerb::Dismiss, EInteractVerb::Open,
												EInteractVerb::Read, EInteractVerb::Challenge, EInteractVerb::PickUp,
												EInteractVerb::Rest};
}

BEGIN_DEFINE_SPEC(FHubHUDSpec, "WoR.UI.HubHUD", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FHubHUDSpec)

void FHubHUDSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("world"), TestWorld->Create());
	});
	AfterEach([this]()
	{
		TestWorld.Reset();
	});

	It("shows the battle card per member: the name, the carried HP and EP (B-503g, B-503j)", [this]()
	{
		UParty *Party = NewObject<UParty>(GetTransientPackage());
		const auto AddMember = [Party](const TCHAR *Name, int32 CurrentHP) -> UCharacterData *
		{
			UCharacterData *Data = FWoRTestWorld::NewCharacterData();
			Data->Name = Name;
			FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
			Member.CharacterData = Data;
			Member.CurrentHP = CurrentHP;
			return Data;
		};
		UCharacterData *Hub = AddMember(TEXT("Sera"), PartyConstants::NO_CARRIED_VITALS);
		UCharacterData *Hurt = AddMember(TEXT("Bram"), 0);
		Hurt->CharacterClass = ECharacterClass::Caster;
		Hurt->InnateElement = ESpellElement::Fire;
		Party->Members.Last().CurrentHP = Hurt->CalculateMaxHealth() / 2;
		Party->Members.AddDefaulted();

		Party->Members.Last(1).CurrentEP = 0;

		const TArray<FBattleHUDCard> Cards = WoRHubHUD::BuildPartyStrip(Party);
		if (!TestEqual(TEXT("one card per member with data"), Cards.Num(), 2))
		{
			return;
		}
		TestEqual(TEXT("party order, the character's name"), Cards[0].Name.ToString(), Hub->Name);
		TestTrue(TEXT("a party card"), Cards[0].bParty);
		TestEqual(TEXT("no carried vitals reads full"), Cards[0].HPFraction, 1.0f);
		TestEqual(TEXT("full HP in numbers"), Cards[0].HPLine.ToString(),
				  BattleHUDView::FormatPool(BattleHUDView::GetHPLabel(), Hub->CalculateMaxHealth(), Hub->CalculateMaxHealth()).ToString());
		TestEqual(TEXT("full EP in numbers"), Cards[0].EPLine.ToString(),
				  BattleHUDView::FormatPool(BattleHUDView::GetEPLabel(), Hub->CalculateMaxEnergy(), Hub->CalculateMaxEnergy()).ToString());
		TestEqual(TEXT("carried HP over max"), Cards[1].HPFraction,
				  static_cast<float>(Hurt->CalculateMaxHealth() / 2) / static_cast<float>(Hurt->CalculateMaxHealth()), UE_KINDA_SMALL_NUMBER);
		TestEqual(TEXT("carried EP"), Cards[1].EPLine.ToString(),
				  BattleHUDView::FormatPool(BattleHUDView::GetEPLabel(), 0, Hurt->CalculateMaxEnergy()).ToString());
		TestEqual(TEXT("B-503m: the EP bar follows it"), Cards[1].EPFraction, 0.0f);
		TestEqual(TEXT("and a full one is full"), Cards[0].EPFraction,
				  BattleHUDView::PoolFraction(Hub->CalculateMaxEnergy(), Hub->CalculateMaxEnergy()));
		TestEqual(TEXT("the build-up bar is empty between fights (SB-18)"), Cards[1].BuildupFraction, 0.0f);
		TestEqual(TEXT("no party, no cards"), WoRHubHUD::BuildPartyStrip(nullptr).Num(), 0);
		const TArray<FBattleHUDCard> Played = WoRHubHUD::BuildPartyStrip(Party, 1);
		TestTrue(TEXT("B-503m4 (D-217): the played member first, then the rest in party order"),
				 Played.Num() == 2 && Played[0].Name.ToString() == Hurt->Name && Played[1].Name.ToString() == Hub->Name);
	});

	It("S-24: a member with world levels and gear reads the same max HP and EP on the strip as in its fight; a carry over it is clamped", [this]()
	{
		UParty *Party = NewObject<UParty>(GetTransientPackage());
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
		Member.CharacterData = Data;
		const ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data, NewObject<UWeaponData>(GetTransientPackage()));
		AActor *Body = Loadout ? Loadout->GetOwner() : nullptr;
		UCharacterDataComponent *Live = Body ? Body->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		UInventoryComponent *Inventory = Body ? Body->FindComponentByClass<UInventoryComponent>() : nullptr;
		if (!TestNotNull(TEXT("a body"), Live) || !TestNotNull(TEXT("an inventory"), Inventory) ||
			!TestTrue(TEXT("an active loadout"), Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return;
		}
		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon.WeaponEntry.StatBonus.BonusMaxHP = HUB_HUD_TEST_GEAR_MAX_HP;
		TestTrue(TEXT("a world level earned"), Live->AddEarnedWorldStat(EWorldPillar::Body, HUB_HUD_TEST_WORLD_LEVELS));
		Live->RecomputeMaxPools();
		TestTrue(TEXT("the fight's max HP is over the asset's"), Live->MaxHP > Data->CalculateMaxHealth());

		const UWorld *World = TestWorld->GetWorld();
		TArray<FBattleHUDCard> Cards = WoRHubHUD::BuildPartyStrip(Party, INDEX_NONE, World);
		TestTrue(TEXT("HP and EP read the fight's max"), Cards.Num() == 1 &&
				 Cards[0].HPLine.ToString() == BattleHUDView::FormatPool(BattleHUDView::GetHPLabel(), Live->MaxHP, Live->MaxHP).ToString() &&
				 Cards[0].EPLine.ToString() == BattleHUDView::FormatPool(BattleHUDView::GetEPLabel(), Live->MaxEP, Live->MaxEP).ToString());

		Member.CurrentHP = Live->MaxHP + HUB_HUD_TEST_GEAR_MAX_HP;
		Cards = WoRHubHUD::BuildPartyStrip(Party, INDEX_NONE, World);
		TestTrue(TEXT("a carry over the max reads the max"), Cards.Num() == 1 &&
				 Cards[0].HPLine.ToString() == BattleHUDView::FormatPool(BattleHUDView::GetHPLabel(), Live->MaxHP, Live->MaxHP).ToString());

		const WoRLevelDrops::FShownPools Benched = WoRLevelDrops::GetShownPools(/*World=*/nullptr, Member);
		TestTrue(TEXT("with no body, the asset's formula"), Benched.MaxHP == Data->CalculateMaxHealth() && Benched.HP == Benched.MaxHP);

		Data->MaxHealth = HUB_HUD_TEST_MAX_HEALTH_POINTS;
		Member.HeadStartBody = HUB_HUD_TEST_WORLD_LEVELS;
		const WoRLevelDrops::FShownPools Raised = WoRLevelDrops::GetShownPools(/*World=*/nullptr, Member);
		TestEqual(TEXT("S-25: with no body, the formula at its live level"), Raised.MaxHP,
				  Data->CalculateMaxHealthForLevel(Data->WorldBodyLevel + HUB_HUD_TEST_WORLD_LEVELS));
		TestTrue(TEXT("S-25: not the asset's level"), Raised.MaxHP > Data->CalculateMaxHealth());
	});

	It("B-658: a Broken Darkness member's card reads 0 EP of its max with no carry, as its next fight starts; a carry still shows", [this]()
	{
		UParty *Party = NewObject<UParty>(GetTransientPackage());
		const auto AddCaster = [Party](const TCHAR *Name) -> FPartyMember &
		{
			UCharacterData *Data = FWoRTestWorld::NewCharacterData();
			Data->Name = Name;
			Data->CharacterClass = ECharacterClass::Caster;
			Data->InnateElement = ESpellElement::Darkness;
			FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
			Member.CharacterData = Data;
			return Member;
		};
		AddCaster(TEXT("Born")).CharacterData->bBrokenDarknessInnate = true;
		AddCaster(TEXT("Broken")).bBrokenDarkness = true;
		AddCaster(TEXT("Plain"));
		FPartyMember &Carried = AddCaster(TEXT("Absorbed"));
		Carried.CharacterData->bBrokenDarknessInnate = true;
		Carried.CurrentHP = Carried.CharacterData->CalculateMaxHealth();
		Carried.CurrentEP = 5;

		const TArray<FBattleHUDCard> Cards = WoRHubHUD::BuildPartyStrip(Party);
		if (!TestEqual(TEXT("one card each"), Cards.Num(), 4))
		{
			return;
		}
		const auto EPLine = [](const FPartyMember &Member, int32 EP)
		{
			return BattleHUDView::FormatPool(BattleHUDView::GetEPLabel(), EP, Member.CharacterData->CalculateMaxEnergy()).ToString();
		};
		TestTrue(TEXT("the pool has a size"), Party->Members[0].CharacterData->CalculateMaxEnergy() > 0);
		TestEqual(TEXT("a born Broken Darkness reads 0 of its max"), Cards[0].EPLine.ToString(), EPLine(Party->Members[0], 0));
		TestEqual(TEXT("its bar is empty"), Cards[0].EPFraction, 0.0f);
		TestEqual(TEXT("one broken since reads 0 too"), Cards[1].EPLine.ToString(), EPLine(Party->Members[1], 0));
		TestEqual(TEXT("anyone else reads full"), Cards[2].EPLine.ToString(), EPLine(Party->Members[2], Party->Members[2].CharacterData->CalculateMaxEnergy()));
		TestEqual(TEXT("a carry shows what was absorbed"), Cards[3].EPLine.ToString(), EPLine(Party->Members[3], 5));
		const int32 Max = Party->Members[3].CharacterData->CalculateMaxEnergy();
		Party->Members[3].CurrentEP = Max + 8;
		TestEqual(TEXT("an overloaded carry reads the max, as the fight clamps it"), Party->Members[3].GetShownEP(Max), Max);
		TestTrue(TEXT("the member says it is in Broken Darkness"), Party->Members[0].IsBrokenDarkness() && Party->Members[1].IsBrokenDarkness() &&
																	  !Party->Members[2].IsBrokenDarkness());
	});

	It("shows no Spirit or Body line under a player character's name, in the hub or a trial (D-254)", [this]()
	{
		UPackage *Package = GetTransientPackage();
		UCharacterData *Player = NewObject<UCharacterData>(
			Package, MakeUniqueObjectName(Package, UCharacterData::StaticClass(), *(FString(WoRPlayerBuild::BUILT_NAME) + TEXT("_HubCardSpec"))));
		Player->CharacterClass = ECharacterClass::Caster;
		Player->InnateElement = ESpellElement::Fire;
		UParty *Party = NewObject<UParty>();
		Party->Members.AddDefaulted_GetRef().CharacterData = Player;
		TestFalse(TEXT("the character has identity lines (the Character sheet shows them)"),
				  WoRPlayerBuild::GetDetailLine(Player, Party->Members[0].MemberId, nullptr).IsEmpty());
		const TArray<FBattleHUDCard> Cards = WoRHubHUD::BuildPartyStrip(Party);
		if (TestEqual(TEXT("one card"), Cards.Num(), 1))
		{
			TestTrue(TEXT("nothing under the name"), Cards[0].DetailLine.IsEmpty());
			TestFalse(TEXT("the name still shows"), Cards[0].Name.IsEmpty());
		}
	});

	It("fits a full party on one row (B-503i, B-503j; the chip's room is kept until it is deleted, B-503k)", [this]()
	{
		TestTrue(TEXT("the chip can grow past its minimum"), WoRHubHUD::FIELD_ATTACK_CHIP_MAX_WIDTH > WoRHubHUD::FIELD_ATTACK_CHIP_MIN_WIDTH);
		const float Room = WoRHubHUD::HUD_LAYOUT_WIDTH - 2.0f * WoRMenuStyle::ScreenPadding;
		TestTrue(TEXT("four cards and the widest chip fit"), WoRHubHUD::GetPartyStripMaxWidth(PartyConstants::MAX_PARTY_MEMBERS) <= Room);
	});

	It("shows the trial level on any map but the hub, run or not (B-503j, D-216; B-503m)", [this]()
	{
		TestTrue(TEXT("no world: the hub's cards (names only)"), WoRHubHUD::GetCardLevel(nullptr) == EBattleCardLevel::Hub);
		TestTrue(TEXT("not the hub map, no run (a trial map played straight from the editor): the trial's cards"),
				 WoRHubHUD::GetCardLevel(TestWorld->GetWorld()) == EBattleCardLevel::Trial);
		UTrialRunSubsystem *Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("run subsystem"), Run))
		{
			return;
		}
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), HUB_HUD_TEST_RUN_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
		TestTrue(TEXT("in a run: the trial's cards (HP, EP, build-up)"), WoRHubHUD::GetCardLevel(TestWorld->GetWorld()) == EBattleCardLevel::Trial);
	});

	It("puts the field attack strip above the played member's card, in a trial only (B-503k, D-217)", [this]()
	{
		TestFalse(TEXT("none in the hub"), WoRHubHUD::ShowsFieldAttackStrip(EBattleCardLevel::Hub));
		TestTrue(TEXT("in a trial"), WoRHubHUD::ShowsFieldAttackStrip(EBattleCardLevel::Trial));
		TestFalse(TEXT("not the battle's (its card has the gear tooltip)"), WoRHubHUD::ShowsFieldAttackStrip(EBattleCardLevel::Battle));

		UParty *Party = NewObject<UParty>(GetTransientPackage());
		Party->Members.AddDefaulted_GetRef().CharacterData = FWoRTestWorld::NewCharacterData();
		Party->Members.AddDefaulted();
		Party->Members.AddDefaulted_GetRef().CharacterData = FWoRTestWorld::NewCharacterData();
		TestEqual(TEXT("the first member's card"), WoRHubHUD::GetFieldAttackCardIndex(Party, 0), 0);
		TestEqual(TEXT("B-503m4 (D-217): the played member's card is always the first"), WoRHubHUD::GetFieldAttackCardIndex(Party, 2), 0);
		TestEqual(TEXT("a member with no card"), WoRHubHUD::GetFieldAttackCardIndex(Party, 1), INDEX_NONE);
		TestEqual(TEXT("no slot"), WoRHubHUD::GetFieldAttackCardIndex(Party, INDEX_NONE), INDEX_NONE);
		TestEqual(TEXT("no party"), WoRHubHUD::GetFieldAttackCardIndex(nullptr, 0), INDEX_NONE);
		TestEqual(TEXT("no pawn"), WoRHubHUD::FindFieldAttackCard(nullptr), INDEX_NONE);
	});

	It("opens the quick strip in the hub too, with no card strip (B-528, D-218)", [this]()
	{
		UWorld *World = TestWorld->GetWorld();
		UTrialRunSubsystem *Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		FSoftObjectProperty *HubLevel = FindFProperty<FSoftObjectProperty>(UTrialRunSubsystem::StaticClass(), TEXT("HubLevel"));
		if (!TestNotNull(TEXT("run subsystem"), Run) || !TestNotNull(TEXT("HubLevel property"), HubLevel))
		{
			return;
		}
		FSoftObjectPtr *HubLevelValue = HubLevel->ContainerPtrToValuePtr<FSoftObjectPtr>(Run);
		const FSoftObjectPtr AuthoredHub = *HubLevelValue;
		*HubLevelValue = FSoftObjectPtr(World);
		TestTrue(TEXT("the hub's cards"), WoRHubHUD::GetCardLevel(World) == EBattleCardLevel::Hub);
		TestFalse(TEXT("no card strip in the hub (D-216)"), WoRHubHUD::ShowsFieldAttackStrip(WoRHubHUD::GetCardLevel(World)));
		UHubHUDWidget *HUD = CreateWidget<UHubHUDWidget>(World, UHubHUDWidget::StaticClass());
		if (TestNotNull(TEXT("HUD created"), HUD))
		{
			HUD->TakeWidget();
			TestTrue(TEXT("the quick strip is built"), HUD->GetFieldWheelCapacity() > 0);
			FFieldAttackEntry Sword;
			Sword.Kind = EFieldAttackKind::Weapon;
			Sword.SliceName = FText::FromString(TEXT("Arming Sword"));
			TestTrue(TEXT("and opens"), HUD->ShowFieldAttackWheel({Sword}, 0, 0));
			HUD->HideFieldAttackWheel();
		}
		*HubLevelValue = AuthoredHub;
	});

	It("shows the field attack chip's name, table icon and element dot (B-503i)", [this]()
	{
		FFieldAttackEntry Sword;
		Sword.Kind = EFieldAttackKind::Weapon;
		Sword.Name = FText::FromString(TEXT("Generic Primary Weapon"));
		Sword.WeaponType = EWeaponType::Sword;
		Sword.Element = ESpellElement::Fire;
		const FHubHUDFieldAttackChip SwordChip = WoRHubHUD::BuildFieldAttackChip(Sword);
		TestEqual(TEXT("the item's name"), SwordChip.Name.ToString(), Sword.Name.ToString());
		TestTrue(TEXT("a weapon's table icon is its type's"), SwordChip.Icon.Kind == EWoRIconKind::WeaponType && SwordChip.Icon.WeaponType == EWeaponType::Sword);
		TestEqual(TEXT("its type in words with no texture"), SwordChip.IconText.ToString(), WoRGameNames::GetWeaponTypeName(EWeaponType::Sword).ToString());
		TestTrue(TEXT("elemental"), SwordChip.bElemental);
		TestEqual(TEXT("the dot is the element's colour"), SwordChip.ElementColor, ElementColors::GetColorForElement(ESpellElement::Fire));

		FFieldAttackEntry Ring;
		Ring.Kind = EFieldAttackKind::Ring;
		Ring.Name = FText::FromString(TEXT("Ring"));
		Ring.Element = ESpellElement::Water;
		const FHubHUDFieldAttackChip RingChip = WoRHubHUD::BuildFieldAttackChip(Ring);
		TestTrue(TEXT("a ring's table icon is its element's badge"), RingChip.Icon.Kind == EWoRIconKind::Element && RingChip.Icon.Element == ESpellElement::Water);

		const FHubHUDFieldAttackChip Plain = WoRHubHUD::BuildFieldAttackChip(FFieldAttackEntry());
		TestFalse(TEXT("the plain swing has a name"), Plain.Name.IsEmpty());
		TestTrue(TEXT("no icon"), Plain.Icon.Kind == EWoRIconKind::None && Plain.IconText.IsEmpty());
		TestFalse(TEXT("no element: no dot"), Plain.bElemental);
	});

	It("shows the money near a vendor, or for a few seconds after it changed", [this]()
	{
		TestTrue(TEXT("near a vendor"), WoRHubHUD::ShouldShowMoney(true, HUB_HUD_TEST_NEVER_CHANGED));
		TestFalse(TEXT("away, and it never changed"), WoRHubHUD::ShouldShowMoney(false, HUB_HUD_TEST_NEVER_CHANGED));
		TestTrue(TEXT("away, just changed"), WoRHubHUD::ShouldShowMoney(false, HUB_HUD_TEST_JUST_CHANGED));
		TestFalse(TEXT("away, changed a while ago"), WoRHubHUD::ShouldShowMoney(false, WoRHubHUD::MONEY_SHOWN_SECONDS));
	});

	It("labels the interact key for the device in use", [this]()
	{
		TestFalse(TEXT("gamepad"), WoRHubHUD::GetInteractKeyLabel(true).IsEmpty());
		TestFalse(TEXT("keyboard"), WoRHubHUD::GetInteractKeyLabel(false).IsEmpty());
		TestFalse(TEXT("not the same key"), WoRHubHUD::GetInteractKeyLabel(true).EqualTo(WoRHubHUD::GetInteractKeyLabel(false)));
	});

	It("writes a prompt as one line: the key, the verb, the thing (B-491, D-213)", [this]()
	{
		const FString Key = WoRHubHUD::GetInteractKeyLabel(false).ToString();
		const FString Chest = WoRHubHUD::FormatPromptLine(FInteractPrompt(EInteractVerb::Open, FText::FromString(TEXT("Chest")))).ToString();
		TestTrue(TEXT("key, verb, a dot, the thing"), Chest.StartsWith(Key) && Chest.Contains(TEXT("Open · Chest")));
		TestFalse(TEXT("no sentence"), Chest.Contains(TEXT("Press")));
		const FString Rest = WoRHubHUD::FormatPromptLine(FInteractPrompt(EInteractVerb::Rest)).ToString();
		TestTrue(TEXT("no thing: the key and the verb"), Rest.StartsWith(Key) && Rest.EndsWith(TEXT("Rest")) && !Rest.Contains(TEXT("·")));
		TestTrue(TEXT("no prompt: nothing"), WoRHubHUD::FormatPromptLine(FInteractPrompt()).IsEmpty());
	});

	It("has a word for every prompt verb, and none for no prompt", [this]()
	{
		for (const EInteractVerb Verb : HUB_HUD_TEST_VERBS)
		{
			TestFalse(TEXT("a verb is named"), WoRGameNames::GetInteractVerbName(Verb).IsEmpty());
		}
		TestTrue(TEXT("None has no word"), WoRGameNames::GetInteractVerbName(EInteractVerb::None).IsEmpty());
		TestTrue(TEXT("a default prompt is empty"), FInteractPrompt().IsEmpty());
	});

	It("prompts Rest at a rest spot and nothing at a memory spot", [this]()
	{
		const ATrialRestSpot *RestSpot = TestWorld->GetWorld()->SpawnActor<ATrialRestSpot>();
		const AMemorySpot *MemorySpot = TestWorld->GetWorld()->SpawnActor<AMemorySpot>();
		if (!TestNotNull(TEXT("rest spot"), RestSpot) || !TestNotNull(TEXT("memory spot"), MemorySpot))
		{
			return;
		}
		TestTrue(TEXT("Rest"), RestSpot->GetPrompt().Verb == EInteractVerb::Rest);
		TestTrue(TEXT("a memory spot stays unannounced"), MemorySpot->GetPrompt().IsEmpty());
	});

	It("shows no prompt and no money with nothing in reach (the HUD, headless)", [this]()
	{
		TestFalse(TEXT("no pawn: no prompt"), WoRHubHUD::BuildPrompt(nullptr).bShown);
		UHubHUDWidget *HUD = CreateWidget<UHubHUDWidget>(TestWorld->GetWorld(), UHubHUDWidget::StaticClass());
		if (!TestNotNull(TEXT("HUD created"), HUD))
		{
			return;
		}
		HUD->Refresh();
		TestFalse(TEXT("no prompt"), HUD->GetPrompt().bShown);
		TestFalse(TEXT("no money chip"), HUD->IsMoneyShown());
	});

	It("S-61: a field message (an Appraise refusal) shows on the HUD's toast, in FText", [this]()
	{
		UHubHUDWidget *HUD = CreateWidget<UHubHUDWidget>(TestWorld->GetWorld(), UHubHUDWidget::StaticClass());
		if (!TestNotNull(TEXT("HUD"), HUD))
		{
			return;
		}
		// Held like the viewport holds it: dropping the Slate widget runs NativeDestruct, which takes the HUD off screen.
		const TSharedRef<SWidget> OnScreen = HUD->TakeWidget();
		const FText Refusal = NSLOCTEXT("HubHUDSpec", "Refusal", "There is no enemy to read here.");
		TestTrue(TEXT("the toast took the message"), UHubHUDWidget::ShowToast(Refusal));
		TestEqual(TEXT("and shows it"), HUD->GetToastText().ToString(), Refusal.ToString());
		HUD->ReleaseSlateResources(true);
	});
}

#endif

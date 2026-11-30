// LoadoutCosmeticsSpec.cpp
// B-626c (Q-626c), B-638 (D-279): the loadout screen's Cosmetics page. A ‹ Weapon  Adapter  Evolution › selector
// picks the place; each place lists only the look keys its source gives the character now (Water gives Ice too) and
// keeps its own pick; a cosmetic look unlocks one place (the defaults cover all three); the party owns a look once; an
// old save's pick (no place) is worn in all three places.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Blueprint/UserWidget.h"
#include "Character/CharacterData.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Rings/RingData.h"
#include "Infusion/InfusionLookData.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Save/WoRSaveTypes.h"
#include "UI/Menus/LoadoutCosmeticsModel.h"
#include "UI/Menus/LoadoutV2ScreenWidget.h"

namespace
{
	constexpr int32 COSMETICS_PARTY_SIZE = 2;
	constexpr int32 COSMETICS_BODY_PLACE = 2; // an index of WoRLoadoutCosmetics::GetPlaces()
	const FName COSMETICS_FIRE(TEXT("Fire"));
	const FName COSMETICS_WATER(TEXT("Water"));
	const FName COSMETICS_ICE(TEXT("Ice"));
	const FCrystalId COSMETICS_ADAPTER_GEM(ECrystalType::Garnet, EItemTier::F_Tier);
	constexpr int32 COSMETICS_GEM_DURABILITY = 5;
}

BEGIN_DEFINE_SPEC(FLoadoutCosmeticsSpec, "WoR.UI.LoadoutCosmetics", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	TArray<UCharacterData *> Members;
	UInfusionLookData *FireEveryPlace = nullptr;
	UInfusionLookData *FireWeapon = nullptr;
	UInfusionLookData *WaterLook = nullptr;

	FName KeyOf(int32 Index) const { return UPoolSubsystem::GetCharacterKey(Members[Index]); }
	bool IsReady() const { return Pool && Members.Num() == COSMETICS_PARTY_SIZE && FireEveryPlace && FireWeapon && WaterLook; }

	UInfusionLookData *MakeLook(ESpellElement Element, EInfusionLookKind Place, const TCHAR *Name)
	{
		UInfusionLookData *Look = NewObject<UInfusionLookData>(GetTransientPackage(), Name);
		Look->Element = Element;
		Look->Place = Place;
		Look->DisplayName = FText::FromString(Name);
		return Look;
	}

	/** Member 0 in the hub as the loadout screen finds it: an inventory and a loadout, no weapon crystal. */
	UInventoryComponent *SpawnMember(int32 Index)
	{
		AActor *Actor = TestWorld->SpawnCombatant(Members[Index]);
		if (!Actor)
		{
			return nullptr;
		}
		FWoRTestWorld::AddComponent<UCrystalInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UEvolutionInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UCurrencyComponent>(Actor);
		UInventoryComponent *Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<ULoadoutComponent>(Actor);
		Inventory->SavedLoadouts = {FCombatLoadout()};
		Inventory->ActiveLoadoutIndex = 0;
		return Inventory;
	}
END_DEFINE_SPEC(FLoadoutCosmeticsSpec)

void FLoadoutCosmeticsSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party) || !TestNotNull(TEXT("Pool"), Pool)) return;
		Party->Members.Empty();
		for (int32 Index = 0; Index < COSMETICS_PARTY_SIZE; ++Index)
		{
			UCharacterData *Data = FWoRTestWorld::NewCharacterData();
			Data->Name = FString::Printf(TEXT("Cosmetics member %d"), Index);
			Data->CharacterClass = ECharacterClass::Caster;
			Data->InnateElement = ESpellElement::Fire;
			FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
			Member.PawnClass = ACombatCharacter::StaticClass();
			Member.CharacterData = Data;
			Members.Add(Data);
		}
		FireEveryPlace = MakeLook(ESpellElement::Fire, EInfusionLookKind::None, TEXT("DA_SpecFireEveryPlace"));
		FireWeapon = MakeLook(ESpellElement::Fire, EInfusionLookKind::Weapon, TEXT("DA_SpecFireWeapon"));
		WaterLook = MakeLook(ESpellElement::Water, EInfusionLookKind::None, TEXT("DA_SpecWaterLook"));
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		FireEveryPlace = nullptr;
		FireWeapon = nullptr;
		WaterLook = nullptr;
		Members.Empty();
		TestWorld.Reset();
	});

	It("lists only the keys the source's elements give, in the tab's order, Water's Ice with it", [this]()
	{
		const TArray<FName> Keys = WoRLoadoutCosmetics::GetKeysForElements({ESpellElement::Water, ESpellElement::Fire, ESpellElement::Generic, ESpellElement::None});
		TestTrue(TEXT("Fire, Water, Ice; no Generic or None"), Keys == TArray<FName>({COSMETICS_FIRE, COSMETICS_WATER, COSMETICS_ICE}));
		TestTrue(TEXT("nothing given: no rows"), WoRLoadoutCosmetics::GetKeysForElements({}).IsEmpty());
		TestEqual(TEXT("three places"), WoRLoadoutCosmetics::GetPlaces().Num(), 3);
	});

	It("unlocks a look in its one place, keeps a pick per place and per character, and refuses the rest", [this]()
	{
		if (!IsReady()) return;
		TestFalse(TEXT("a look not owned is refused"), Pool->PickInfusionLook(KeyOf(0), EInfusionLookKind::Weapon, COSMETICS_FIRE, FireWeapon));
		Pool->GiveInfusionLook(FireWeapon);
		Pool->GiveInfusionLook(FireEveryPlace);
		Pool->GiveInfusionLook(WaterLook);
		TestEqual(TEXT("the weapon has both Fire looks"), Pool->GetOwnedInfusionLooks(EInfusionLookKind::Weapon, COSMETICS_FIRE).Num(), 2);
		TestEqual(TEXT("the body only the every-place one"), Pool->GetOwnedInfusionLooks(EInfusionLookKind::Aura, COSMETICS_FIRE).Num(), 1);
		TestFalse(TEXT("a weapon look on the body is refused"), Pool->PickInfusionLook(KeyOf(0), EInfusionLookKind::Aura, COSMETICS_FIRE, FireWeapon));
		TestFalse(TEXT("another element's look refused for Fire"), Pool->PickInfusionLook(KeyOf(0), EInfusionLookKind::Weapon, COSMETICS_FIRE, WaterLook));
		TestTrue(TEXT("the weapon look on the weapon"), Pool->PickInfusionLook(KeyOf(0), EInfusionLookKind::Weapon, COSMETICS_FIRE, FireWeapon));
		TestTrue(TEXT("the every-place look on the body"), Pool->PickInfusionLook(KeyOf(0), EInfusionLookKind::Aura, COSMETICS_FIRE, FireEveryPlace));
		TestTrue(TEXT("each place keeps its own"), Pool->GetPickedInfusionLook(KeyOf(0), EInfusionLookKind::Weapon, COSMETICS_FIRE) == FireWeapon &&
													  Pool->GetPickedInfusionLook(KeyOf(0), EInfusionLookKind::Aura, COSMETICS_FIRE) == FireEveryPlace);
		TestTrue(TEXT("the hand untouched: the default"), Pool->GetPickedInfusionLook(KeyOf(0), EInfusionLookKind::Ring, COSMETICS_FIRE) == nullptr);
		TestTrue(TEXT("member 1 untouched"), Pool->GetPickedInfusionLook(KeyOf(1), EInfusionLookKind::Weapon, COSMETICS_FIRE) == nullptr);
		TestFalse(TEXT("the weapon look shows nothing on the body"), FireWeapon->GetPlace(EInfusionLookKind::Aura).IsSet() || FireWeapon->CoversPlace(EInfusionLookKind::Aura));

		const TArray<FLoadoutCosmeticChoice> Choices = WoRLoadoutCosmetics::BuildChoices(*Pool, KeyOf(0), EInfusionLookKind::Weapon, COSMETICS_FIRE);
		TestTrue(TEXT("weapon choices: Default and both Fire looks, the weapon one worn"), Choices.Num() == 3 && Choices[1].bPicked && !Choices[0].bPicked);
		TestTrue(TEXT("Default puts it back"), WoRLoadoutCosmetics::PickChoice(*Pool, KeyOf(0), EInfusionLookKind::Weapon, COSMETICS_FIRE, Choices[0]) &&
												   Pool->GetPickedInfusionLook(KeyOf(0), EInfusionLookKind::Weapon, COSMETICS_FIRE) == nullptr);
	});

	It("saves a pick with its place, and wears an old save's pick in all three places", [this]()
	{
		if (!IsReady()) return;
		Pool->GiveInfusionLook(FireEveryPlace);
		Pool->PickInfusionLook(KeyOf(0), EInfusionLookKind::Ring, COSMETICS_FIRE, FireEveryPlace);
		FSavedPool Saved = USaveSubsystem::CapturePool(*Pool);
		TestTrue(TEXT("saved once, with its place"), Saved.InfusionLookPicks.Num() == 1 && Saved.InfusionLookPicks[0].Place == EInfusionLookKind::Ring);

		Saved.InfusionLookPicks[0].Place = EInfusionLookKind::None; // as a B-626c save wrote it
		USaveSubsystem::RestorePool(Saved, *Pool);
		for (const EInfusionLookKind Place : WoRLoadoutCosmetics::GetPlaces())
		{
			TestTrue(TEXT("the old pick in every place"), Pool->GetPickedInfusionLook(KeyOf(0), Place, COSMETICS_FIRE) == FireEveryPlace);
		}
	});

	It("on the screen: each place is a section of its source's elements (B-652), A wears a look there only", [this]()
	{
		if (!IsReady()) return;
		SpawnMember(0);
		Pool->GiveInfusionLook(FireEveryPlace);
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(TestWorld->GetWorld(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ClickTabChip(LoadoutV2Chip_Cosmetics);
		if (!TestTrue(TEXT("the Cosmetics page"), Screen->GetTab() == ELoadoutV2Tab::Cosmetics)) return;
		const TArray<EInfusionLookKind> &Places = WoRLoadoutCosmetics::GetPlaces();
		for (int32 Place = 0; Place < Places.Num(); ++Place)
		{
			const int32 Header = Screen->FindListLine(ELoadoutV2ListRowKind::CosmeticHeader, Place);
			TestEqual(TEXT("B-652: the Weapon, Adapter and Evolution headers, in order"), Header, Place); // no weapon crystal, no adapter: empty
			TestTrue(TEXT("each header is its place's name"), Screen->GetLineName(Header).EqualTo(WoRLoadoutCosmetics::GetPlaceName(Places[Place])));
			TestTrue(TEXT("... ending with the open arrow"), Screen->GetLineDetail(Header).ToString() == TEXT("▾"));
		}
		const int32 BodyHeader = Screen->FindListLine(ELoadoutV2ListRowKind::CosmeticHeader, COSMETICS_BODY_PLACE);
		const FLoadoutCosmeticRow *Fire = Screen->GetCosmeticRow(BodyHeader + 1);
		if (!TestTrue(TEXT("the Caster's Fire innate: one Fire row under Evolution"), Fire && Fire->LookKey == COSMETICS_FIRE && Screen->GetCosmeticRows().Num() == 1)) return;
		TestEqual(TEXT("the page opens on the first element row"), Screen->GetSelected(), BodyHeader + 1);
		TestTrue(TEXT("its place is Evolution"), Screen->GetCosmeticPlace() == EInfusionLookKind::Aura);

		Screen->PressA();
		TestTrue(TEXT("A on Fire: Default and the look"), Screen->GetMode() == ELoadoutV2Mode::CosmeticChoices && Screen->GetCosmeticChoices().Num() == 2);
		TestTrue(TEXT("choosing keeps the place"), Screen->GetCosmeticPlace() == EInfusionLookKind::Aura);
		Screen->MoveSelection(1);
		Screen->PressA();
		TestTrue(TEXT("worn on the body, back on the rows"), Screen->GetMode() == ELoadoutV2Mode::List &&
																 Pool->GetPickedInfusionLook(KeyOf(0), EInfusionLookKind::Aura, COSMETICS_FIRE) == FireEveryPlace);
		TestTrue(TEXT("the weapon keeps its default"), Pool->GetPickedInfusionLook(KeyOf(0), EInfusionLookKind::Weapon, COSMETICS_FIRE) == nullptr);
		TestTrue(TEXT("the row shows it"), Screen->GetCosmeticRows()[0].Shown.EqualTo(FireEveryPlace->DisplayName));

		Screen->ClickLine(BodyHeader);
		TestFalse(TEXT("B-652: a click on its header closes Evolution"), Screen->IsSectionOpen(ELoadoutV2ListRowKind::CosmeticHeader, COSMETICS_BODY_PLACE));
		TestEqual(TEXT("... and its row with it, the header still lit"), Screen->FindListLine(ELoadoutV2ListRowKind::Cosmetic), INDEX_NONE);
		TestEqual(TEXT("... the header lit"), Screen->GetSelected(), BodyHeader);
		TestTrue(TEXT("... its arrow closed"), Screen->GetLineDetail(BodyHeader).ToString() == TEXT("▸"));
		TestTrue(TEXT("the other places stay open"), Screen->IsSectionOpen(ELoadoutV2ListRowKind::CosmeticHeader, 0));
		Screen->PressA();
		TestTrue(TEXT("A on the header opens it again"), Screen->IsSectionOpen(ELoadoutV2ListRowKind::CosmeticHeader, COSMETICS_BODY_PLACE) &&
															 Screen->GetCosmeticRow(BodyHeader + 1) != nullptr);
		Screen->PressBack();
	});

	It("on the screen: a Generic's one ring adapter gives the Adapter place its crystal's element", [this]()
	{
		if (!IsReady()) return;
		Members[0]->CharacterClass = ECharacterClass::Generic;
		UInventoryComponent *Inventory = SpawnMember(0);
		if (!TestNotNull(TEXT("member inventory"), Inventory)) return;
		FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		Active.PrimarySlotType = EPrimarySlotType::Ring;
		Active.PrimaryRing.RingEntry = FRingInventoryEntry::CreateFromRing(NewObject<URingData>(GetTransientPackage()));
		Active.PrimaryRing.RingEntry.PersistentID = FGuid::NewGuid();
		Active.PrimaryRing.RingEntry.AttachedItem.Kind = EAttachedItemKind::Crystal;
		Active.PrimaryRing.RingEntry.AttachedItem.Crystal = FCrystalAttachment(COSMETICS_ADAPTER_GEM, COSMETICS_GEM_DURABILITY);
		Active.BuildSlotsFromOldFields(ECharacterClass::Generic);

		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(TestWorld->GetWorld(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ClickTabChip(LoadoutV2Chip_Cosmetics);
		const FName GemKey = InfusionLook::GetLookKey(ItemIdentity::GetElement(COSMETICS_ADAPTER_GEM), false);
		const int32 GemLine = Screen->FindListLine(ELoadoutV2ListRowKind::CosmeticHeader, 1) + 1; // B-652: under the Adapter header
		const FLoadoutCosmeticRow *Gem = Screen->GetCosmeticRow(GemLine);
		TestTrue(TEXT("the adapter crystal's element, under Adapter"), Gem && Gem->LookKey == GemKey);
		TestEqual(TEXT("no weapon crystal: the page opens on it"), Screen->GetSelected(), GemLine);
		TestTrue(TEXT("its place is Adapter"), Screen->GetCosmeticPlace() == EInfusionLookKind::Ring);
		Screen->PressBack();
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

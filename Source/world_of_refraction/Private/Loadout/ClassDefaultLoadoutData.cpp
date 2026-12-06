
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/StatStone.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/EquipmentDataBase.h"
#include "Equipment/GearSockets.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Loadout/WeaponSetRules.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Rings/RingData.h"
#include "Character/CharacterData.h"
#include "Loadout/WornGear.h"
#include "UI/Menus/NewGameScreenModel.h"
#include "Engine/Texture2D.h"
#include "Inventory/InventoryData.h"
#include "Loadout/FSavedLoadout.h"
#include "Loadout/LoadoutRules.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

bool UClassDefaultLoadoutData::FindNumbers(ECharacterClass Class, ESpellElement Element, bool bBrokenDarkness,
										   FClassElementNumbers &OutNumbers, int32 &OutActionSpeed) const
{
	const FClassNumbers *Row = Classes.Find(Class);
	if (!Row)
	{
		return false;
	}
	OutActionSpeed = Row->ActionSpeed;
	if (Class != ECharacterClass::Caster)
	{
		OutNumbers = Row->Base;
		return true;
	}
	const bool bWantBrokenDarkness = bBrokenDarkness && Element == ESpellElement::Darkness;
	const FClassElementNumbers *Choice = Row->Elements.FindByPredicate([Element, bWantBrokenDarkness](const FClassElementNumbers &Entry)
	{
		return Entry.Element == Element && Entry.bBrokenDarkness == bWantBrokenDarkness;
	});
	if (!Choice)
	{
		return false;
	}
	OutNumbers = *Choice;
	return true;
}

int32 UClassDefaultLoadoutData::FillFrom(const TArray<UCharacterData *> &Sources)
{
	int32 Written = 0;
	for (const UCharacterData *Source : Sources)
	{
		if (!Source)
		{
			continue;
		}
		FClassElementNumbers Numbers;
		Numbers.Element = Source->InnateElement;
		Numbers.bBrokenDarkness = Source->bBrokenDarknessInnate;
		Numbers.WorldMindLevel = Source->WorldMindLevel;
		Numbers.WorldBodyLevel = Source->WorldBodyLevel;
		Numbers.WorldSpiritLevel = Source->WorldSpiritLevel;
		Numbers.Portrait = Source->Portrait;
		const UInventoryData *Inventory = Source->Inventory;
		const bool bCaster = Source->CharacterClass == ECharacterClass::Caster;
		if (bCaster && Inventory && !Inventory->SavedLoadouts.IsEmpty())
		{
			const FSavedLoadout &Loadout = Inventory->SavedLoadouts[FMath::Clamp(Inventory->DefaultActiveLoadoutIndex, 0, Inventory->SavedLoadouts.Num() - 1)];
			for (USpellData *Spell : FSpellRef::ExtractSpells(Loadout.InnateSpells))
			{
				Numbers.InnateSpells.Add(Spell);
			}
			for (const FSavedBDElementSpellPool &Pool : Loadout.BDSpellPools)
			{
				Numbers.BDSpellPools.Add(Pool.ToRuntimePool());
			}
		}
		FClassNumbers &Row = Classes.FindOrAdd(Source->CharacterClass);
		Row.ActionSpeed = Source->ActionSpeed;
		if (bCaster)
		{
			Row.Elements.RemoveAll([&Numbers](const FClassElementNumbers &Entry)
			{
				return Entry.Element == Numbers.Element && Entry.bBrokenDarkness == Numbers.bBrokenDarkness;
			});
			Row.Elements.Add(Numbers);
		}
		else
		{
			Row.Base = Numbers;
		}
		++Written;
		UE_LOG(LogWoRLoadout, Log, TEXT("[ClassTable] %s filled from %s"), *UEnum::GetDisplayValueAsText(Source->CharacterClass).ToString(), *Source->GetName());
	}
	return Written;
}

#define LOCTEXT_NAMESPACE "ClassDefaultLoadout"

const FPlayerPicks *UClassDefaultLoadoutData::FindRecruit(ECharacterClass Class, ESpellElement Element, bool bBrokenDarkness) const
{
	return Recruits.FindByPredicate([Class, Element, bBrokenDarkness](const FPlayerPicks &Row)
	{
		return Row.Class == Class && (Class != ECharacterClass::Caster || (Row.Element == Element && Row.bBrokenDarkness == bBrokenDarkness));
	});
}

TArray<FPlayerPicks> UClassDefaultLoadoutData::MakeDefaultRecruits()
{
	const auto Make = [](ECharacterClass Class, const FText &Name)
	{
		FPlayerPicks Row;
		Row.Name = Name.ToString();
		Row.Class = Class;
		Row.bRecruit = true;
		return Row;
	};
	TArray<FPlayerPicks> Rows;
	FPlayerPicks &Generic = Rows.Add_GetRef(Make(ECharacterClass::Generic, LOCTEXT("GenericSpirit", "Generic Spirit")));
	Generic.Weapons = {EWeaponType::Sword, EWeaponType::Shield};
	FPlayerPicks &Resonator = Rows.Add_GetRef(Make(ECharacterClass::Resonator, LOCTEXT("ResonatorSpirit", "Resonator Spirit")));
	Resonator.Crystals = {ECrystalType::Garnet, ECrystalType::Sapphire};
	const FText SpiritFormat = LOCTEXT("ElementSpirit", "{0} Spirit");
	for (uint8 Value = static_cast<uint8>(ESpellElement::Fire); Value < static_cast<uint8>(ESpellElement::None); ++Value)
	{
		const ESpellElement Element = static_cast<ESpellElement>(Value);
		FPlayerPicks &Refractor = Rows.Add_GetRef(Make(ECharacterClass::Caster, FText::Format(SpiritFormat, WoRGameNames::GetElementName(Element))));
		Refractor.Element = Element;
	}
	FPlayerPicks &Broken = Rows.Add_GetRef(Make(ECharacterClass::Caster, LOCTEXT("BrokenDarknessSpirit", "Broken Darkness Spirit")));
	Broken.Element = ESpellElement::Darkness;
	Broken.bBrokenDarkness = true;
	return Rows;
}

#undef LOCTEXT_NAMESPACE

void UClassDefaultLoadoutData::FillRecruits()
{
	Recruits = MakeDefaultRecruits();
	MarkPackageDirty();
	UE_LOG(LogWoRLoadout, Display, TEXT("[ClassTable] %d recruit row(s) filled; set each Body (Starting spirit), then save"), Recruits.Num());
}

void UClassDefaultLoadoutData::FillFromSources()
{
	TArray<UCharacterData *> Sources;
	for (UCharacterData *Source : FillSources)
	{
		Sources.Add(Source);
	}
	const int32 Written = FillFrom(Sources);
	if (Written > 0)
	{
		MarkPackageDirty();
	}
	UE_LOG(LogWoRLoadout, Display, TEXT("[ClassTable] %d row(s) filled from %d source(s); save the asset"), Written, FillSources.Num());
	PrintClassTable();
}

FString UClassDefaultLoadoutData::GetClassTableString() const
{
	FString Out = FString::Printf(TEXT("[ClassTable] %s: %d class row(s)"), *GetName(), Classes.Num());
	auto Line = [](const FClassElementNumbers &Numbers)
	{
		return FString::Printf(TEXT("M/B/S %d/%d/%d, portrait %s, %d innate spell(s), %d BD pool(s)"), Numbers.WorldMindLevel,
							   Numbers.WorldBodyLevel, Numbers.WorldSpiritLevel, *Numbers.Portrait.GetAssetName(),
							   Numbers.InnateSpells.Num(), Numbers.BDSpellPools.Num());
	};
	for (const TPair<ECharacterClass, FClassNumbers> &Pair : Classes)
	{
		Out += LINE_TERMINATOR;
		Out += FString::Printf(TEXT("  %s: action speed %d"), *UEnum::GetDisplayValueAsText(Pair.Key).ToString(), Pair.Value.ActionSpeed);
		if (Pair.Key != ECharacterClass::Caster)
		{
			Out += TEXT(", ") + Line(Pair.Value.Base);
		}
		for (const FClassElementNumbers &Choice : Pair.Value.Elements)
		{
			Out += LINE_TERMINATOR;
			Out += FString::Printf(TEXT("    %s%s: %s"), *UEnum::GetDisplayValueAsText(Choice.Element).ToString(),
								   Choice.bBrokenDarkness ? TEXT(" (Broken Darkness)") : TEXT(""), *Line(Choice));
		}
	}
	return Out;
}

void UClassDefaultLoadoutData::PrintClassTable() const
{
	UE_LOG(LogWoRLoadout, Display, TEXT("%s"), *GetClassTableString());
}

FString UClassDefaultLoadoutData::GetDefaultsString() const
{
	FString Out = FString::Printf(TEXT("[ClassDefaults] %s: %d class kit(s)"), *GetName(), Defaults.Num());
	for (const TPair<ECharacterClass, FClassDefaultLoadout> &Pair : Defaults)
	{
		const FClassDefaultLoadout &Kit = Pair.Value;
		Out += FString::Printf(TEXT("\n  %s: %d place(s), ACTIVE %d, %d apparel"), *UEnum::GetDisplayValueAsText(Pair.Key).ToString(),
							   Kit.Pieces.Num(), Kit.ActiveIndex, Kit.Apparel.Num());
		for (int32 Index = 0; Index < Kit.Pieces.Num(); ++Index)
		{
			const FClassDefaultPiece &Piece = Kit.Pieces[Index];
			TArray<FString> Skills;
			for (const UAbilityData *Skill : Piece.SkillPicks)
			{
				Skills.Add(GetNameSafe(Skill));
			}
			Out += FString::Printf(TEXT("\n    [%d] %s (tier %s)%s%s"), Index, Piece.Piece ? *Piece.Piece->GetName() : TEXT("<empty>"),
								   Piece.Piece ? *UEnum::GetDisplayValueAsText(Piece.Piece->Tier).ToString() : TEXT("-"),
								   Piece.OffHand ? *FString::Printf(TEXT(" + off hand %s"), *Piece.OffHand->GetName()) : TEXT(""),
								   Skills.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(", skills %s"), *FString::Join(Skills, TEXT(", "))));
		}
		for (const UApparelData *Apparel : Kit.Apparel)
		{
			Out += FString::Printf(TEXT("\n    apparel %s (tier %s)"), *GetNameSafe(Apparel), Apparel ? *UEnum::GetDisplayValueAsText(Apparel->Tier).ToString() : TEXT("-"));
			// S-33i (Q-S33i): starter apparel is F, the same as the starter weapon
			Out += Apparel && Apparel->Tier != EItemTier::F_Tier ? TEXT("\n    WARNING: starter apparel should be F tier") : TEXT("");
		}
		if (Kit.Apparel.IsEmpty())
		{
			Out += TEXT("\n    WARNING: no starter apparel (Q-S33i: one plain F piece per class)");
		}
		if (!Kit.Pieces.IsValidIndex(Kit.ActiveIndex) || !Kit.Pieces[Kit.ActiveIndex].Piece)
		{
			Out += TEXT("\n    WARNING: the ACTIVE place holds no piece");
		}
	}
	Out += FString::Printf(TEXT("\n  Picks: adapter %s; %d weapon type(s)"), *GetNameSafe(PickAdapter.Get()), PickWeapons.Num());
	for (const TPair<EWeaponType, TObjectPtr<UWeaponData>> &Pair : PickWeapons)
	{
		Out += FString::Printf(TEXT("\n    %s: %s (tier %s)"), *UEnum::GetDisplayValueAsText(Pair.Key).ToString(), *GetNameSafe(Pair.Value.Get()),
							   Pair.Value ? *UEnum::GetDisplayValueAsText(Pair.Value->Tier).ToString() : TEXT("-"));
	}
	Out += FString::Printf(TEXT("\n  Recruits: %d"), Recruits.Num());
	for (const FPlayerPicks &Recruit : Recruits)
	{
		Out += FString::Printf(TEXT("\n    %s: %s %s%s, body %s"), *Recruit.Name, *UEnum::GetDisplayValueAsText(Recruit.Class).ToString(),
							   *UEnum::GetDisplayValueAsText(Recruit.Element).ToString(), Recruit.bBrokenDarkness ? TEXT(" (BD)") : TEXT(""),
							   *UEnum::GetDisplayValueAsText(Recruit.Body).ToString());
	}
	return Out;
}

FClassDefaultLoadout UClassDefaultLoadoutData::MakePickedGear(const FPlayerPicks &Picks, const FClassDefaultLoadout *Base) const
{
	FClassDefaultLoadout Gear = Base ? *Base : FClassDefaultLoadout();
	const auto Place = [&Gear](int32 Index) -> FClassDefaultPiece &
	{
		if (Gear.Pieces.Num() <= Index)
		{
			Gear.Pieces.SetNum(Index + 1);
		}
		return Gear.Pieces[Index];
	};
	if (Picks.Class == ECharacterClass::Generic)
	{
		TArray<UWeaponData *> Weapons;
		for (const EWeaponType Type : Picks.Weapons)
		{
			UWeaponData *Weapon = PickWeapons.FindRef(Type);
			UE_CLOG(!Weapon, LogWoRLoadout, Warning, TEXT("[ClassDefaults] %s has no pick weapon for %s (Picks | Pick Weapons): none given"),
					*GetName(), *UEnum::GetDisplayValueAsText(Type).ToString());
			if (Weapon)
			{
				Weapons.Add(Weapon);
			}
		}
		Weapons.StableSort([](const UWeaponData &A, const UWeaponData &B) { return A.WeaponType != EWeaponType::Shield && B.WeaponType == EWeaponType::Shield; });
		UE_CLOG(Weapons.Num() > WornGearLayout::SECONDARY_INDEX + 1, LogWoRLoadout, Warning,
				TEXT("[ClassDefaults] %d weapons picked; only the first two are given"), Weapons.Num());
		static_assert(WornGearLayout::SECONDARY_INDEX > WornGearLayout::PRIMARY_INDEX, "Place the higher index first");
		FClassDefaultPiece &Second = Place(WornGearLayout::SECONDARY_INDEX);
		FClassDefaultPiece &Main = Place(WornGearLayout::PRIMARY_INDEX);
		Second = FClassDefaultPiece();
		Main.OffHand = nullptr;
		Main.Piece = Weapons.IsValidIndex(0) ? Weapons[0] : nullptr;
		if (Weapons.IsValidIndex(1))
		{
			const UWeaponData *First = Weapons[0];
			const UWeaponData *Other = Weapons[1];
			const bool bShieldPair = Other->WeaponType == EWeaponType::Shield && First->WeaponType != EWeaponType::Shield;
			const bool bDualPair = Other->WeaponType == First->WeaponType && First->WeaponType != EWeaponType::Shield &&
								   First->Handling != EWeaponHandling::SingleOnly &&
								   Other->Handling != EWeaponHandling::SingleOnly;
			if (bShieldPair || bDualPair)
			{
				Main.OffHand = Weapons[1];
			}
			else
			{
				Second = Base && Base->Pieces.IsValidIndex(WornGearLayout::SECONDARY_INDEX) ? Base->Pieces[WornGearLayout::SECONDARY_INDEX] : FClassDefaultPiece();
				Second.OffHand = nullptr;
				Second.Piece = Weapons[1];
			}
		}
		Gear.ActiveIndex = WornGearLayout::PRIMARY_INDEX;
	}
	else if (Picks.Class == ECharacterClass::Resonator)
	{
		UE_CLOG(!PickAdapter, LogWoRLoadout, Warning, TEXT("[ClassDefaults] %s has no pick adapter (Picks | Pick Adapter): none given"), *GetName());
		for (int32 Count = 0; Count < ClassPickRules::PICK_ADAPTER_COUNT; ++Count)
		{
			FClassDefaultPiece &Adapter = Place(WornGearLayout::FIRST_ADAPTER_INDEX + Count);
			Adapter.Piece = PickAdapter.Get();
		}
		if (!Base)
		{
			Gear.ActiveIndex = WornGearLayout::FIRST_ADAPTER_INDEX;
		}
	}
	return Gear;
}

TMap<FCrystalId, int32> UClassDefaultLoadoutData::GetPickedCrystals(const FPlayerPicks &Picks)
{
	TMap<FCrystalId, int32> Crystals;
	if (Picks.Class == ECharacterClass::Resonator)
	{
		for (const ECrystalType Type : Picks.Crystals)
		{
			Crystals.FindOrAdd(FCrystalId(Type, EItemTier::F_Tier)) += WoRNewGame::STARTING_CRYSTALS_PER_TYPE;
		}
	}
	return Crystals;
}

void UClassDefaultLoadoutData::PrintDefaults() const
{
	UE_LOG(LogWoRLoadout, Display, TEXT("%s"), *GetDefaultsString());
}

namespace
{
	template <typename T>
	TArray<TObjectPtr<T>> FirstSet(const TArray<TObjectPtr<T>> &Picks, int32 Count)
	{
		TArray<TObjectPtr<T>> Out;
		for (const TObjectPtr<T> &Pick : Picks)
		{
			if (Pick && Out.Num() < Count)
			{
				Out.Add(Pick);
			}
		}
		return Out;
	}
}

bool UClassDefaultLoadoutData::CanPairStartOffHand(ECharacterClass Class, UWeaponData *Main, UWeaponData *OffHand)
{
	FWeaponInventoryEntry MainEntry;
	MainEntry.Weapon = Main;
	FWeaponInventoryEntry OffEntry;
	OffEntry.Weapon = OffHand;
	// "Only a Generic can dual wield" (FLoadoutRules); the kit mints the off hand as its own piece, so the same asset pairs
	return Class == ECharacterClass::Generic && WeaponSetRules::CheckPair(MainEntry, OffEntry) == WeaponSetRules::EPairRefusal::None;
}

bool UClassDefaultLoadoutData::CanSocketStartCrystal(const UEquipmentDataBase *Piece, const FCrystalId &Crystal)
{
	return Piece && CrystalTypeHelpers::IsGemType(Crystal.Type) && GearSockets::AcceptsCrystal(Piece->AcceptedCrystalType, Crystal.Type);
}

namespace
{
	// the pick's weapon set as the loadout holds it, for its skill places (S-33f step 3)
	FWeaponLoadoutEntry MakeStartSet(const FStartKitPick &Pick)
	{
		FWeaponLoadoutEntry Set;
		Set.WeaponEntry = FWeaponInventoryEntry::CreateFromWeapon(Pick.Weapon);
		Set.WeaponEntry.bGateStarter = true;  // D-305: the Gate shows the places the run's minted kit weapon has
		if (Pick.OffHand)
		{
			Set.OffHandEntry = FWeaponInventoryEntry::CreateFromWeapon(Pick.OffHand);
		}
		if (UClassDefaultLoadoutData::CanSocketStartCrystal(Pick.Weapon, Pick.Crystal))
		{
			Set.WeaponEntry.AttachedItem.Kind = EAttachedItemKind::Crystal;
			Set.WeaponEntry.AttachedItem.Crystal = FCrystalAttachment(Pick.Crystal, ItemIdentity::GetMaxDurability(Pick.Crystal));
		}
		return Set;
	}
}

int32 UClassDefaultLoadoutData::GetStartSetSkillSlots(const FStartKitPick &Pick)
{
	return Pick.Weapon ? MakeStartSet(Pick).GetSkillSlotCount() : 0;
}

bool UClassDefaultLoadoutData::CanStartSetHoldSkill(const FStartKitPick &Pick, int32 Slot, const UAbilityData *Skill)
{
	if (!Pick.Weapon || !Skill || Skill->IsAttack() || Skill->RequiredWeaponType != Pick.Weapon->WeaponType)
	{
		return false;
	}
	// as the hub fills a set (FWornGear, WornGear.cpp): its wield mode, then the place's own rule
	const FWeaponLoadoutEntry Set = MakeStartSet(Pick);
	return Slot >= 0 && Slot < Set.GetSkillSlotCount() && Skill->AllowsWieldMode(WeaponSetRules::GetSetWieldMode(Set)) && Set.CanHoldSkill(Slot, Skill);
}

TArray<TObjectPtr<UAbilityData>> UClassDefaultLoadoutData::FitStartSetSkills(const FStartKitPick &Pick)
{
	TArray<TObjectPtr<UAbilityData>> Fitted;
	const int32 Places = GetStartSetSkillSlots(Pick);
	for (const TObjectPtr<UAbilityData> &Skill : Pick.Skills)
	{
		if (Fitted.Num() < Places && !Fitted.Contains(Skill) && CanStartSetHoldSkill(Pick, Fitted.Num(), Skill))
		{
			Fitted.Add(Skill);
		}
	}
	return Fitted;
}

FStartKitPick UClassDefaultLoadoutData::GetStartSet(const FStartKitPick &Pick, int32 SetIndex)
{
	FStartKitPick Set = Pick;
	if (SetIndex == StartKitRules::SECOND_WEAPON_SET)
	{
		Set.Weapon = Pick.SecondSet.Weapon;
		Set.OffHand = Pick.SecondSet.OffHand;
		Set.Crystal = Pick.SecondSet.Crystal;
		Set.Skills = Pick.SecondSet.Skills;
	}
	return Set;
}

void UClassDefaultLoadoutData::PutStartSet(FStartKitPick &Pick, int32 SetIndex, const FStartKitPick &Set)
{
	if (SetIndex == StartKitRules::SECOND_WEAPON_SET)
	{
		Pick.SecondSet.Weapon = Set.Weapon;
		Pick.SecondSet.OffHand = Set.OffHand;
		Pick.SecondSet.Crystal = Set.Crystal;
		Pick.SecondSet.Skills = Set.Skills;
	}
	else if (SetIndex == StartKitRules::FIRST_WEAPON_SET)
	{
		Pick.Weapon = Set.Weapon;
		Pick.OffHand = Set.OffHand;
		Pick.Crystal = Set.Crystal;
		Pick.Skills = Set.Skills;
	}
}

FClassDefaultLoadout UClassDefaultLoadoutData::MakeStartKit(ECharacterClass Class, const FStartKitPick &Pick)
{
	FClassDefaultLoadout Kit;
	if (Class == ECharacterClass::Caster)
	{
		Kit.InnateSpellPicks = FirstSet(Pick.Spells, StartKitRules::REFRACTOR_SPELLS);
	}
	else
	{
		// D-293.1: cells buy starting gear (D-287 costs): the weapon sets, then the rings, while the class carries more and the cells last,
		// the Gate's 1 cell plus the Void Market's (Pick.ExtraCells), capped at the class budget (D-306)
		const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
		int32 CellsLeft = StartKitRules::GetGateCellBudget(Limits.Budget, Pick.ExtraCells);
		int32 WeaponsLeft = Limits.MaxWeapons;
		bool bHasWeapon = false;
		for (int32 SetIndex = StartKitRules::FIRST_WEAPON_SET; SetIndex < StartKitRules::WEAPON_SETS; ++SetIndex)
		{
			FStartKitPick Set = GetStartSet(Pick, SetIndex);
			if (!Set.Weapon || WeaponsLeft <= 0 || Limits.WeaponCost > CellsLeft)
			{
				continue;
			}
			// S-33f: the first set in the primary place, a Generic's second in its second weapon place
			const int32 Place = SetIndex == StartKitRules::FIRST_WEAPON_SET ? WornGearLayout::PRIMARY_INDEX : WornGearLayout::SECONDARY_INDEX;
			Kit.Pieces.SetNum(FMath::Max(Kit.Pieces.Num(), Place + 1));
			FClassDefaultPiece &Main = Kit.Pieces[Place];
			Main.Piece = Set.Weapon;
			// D-293.1 point 4: the set's off hand and crystal (no cells: the pair is one slot, a crystal costs LOADOUT_CRYSTAL_COST)
			Main.OffHand = CanPairStartOffHand(Class, Set.Weapon, Set.OffHand) ? Set.OffHand.Get() : nullptr;
			Main.Crystal = CanSocketStartCrystal(Set.Weapon, Set.Crystal) ? Set.Crystal : FCrystalId();
			// D-293.1 point 3: skills belong to the whole set, as many as its places (S-33f step 3)
			Set.OffHand = Main.OffHand;
			Set.Crystal = Main.Crystal;
			Main.SkillPicks = FitStartSetSkills(Set);
			Kit.ActiveIndex = bHasWeapon ? Kit.ActiveIndex : Place;
			bHasWeapon = true;
			--WeaponsLeft;
			CellsLeft -= Limits.WeaponCost;
		}
		TArray<TObjectPtr<URingData>> Adapters;
		for (const TObjectPtr<URingData> &Ring : FirstSet(Pick.Adapters, Limits.MaxAdapters))
		{
			if (Limits.AdapterCost <= CellsLeft)
			{
				Adapters.Add(Ring);
				CellsLeft -= Limits.AdapterCost;
			}
		}
		if (!Adapters.IsEmpty())
		{
			Kit.Pieces.SetNum(WornGearLayout::FIRST_ADAPTER_INDEX + Adapters.Num());
			for (int32 Index = 0; Index < Adapters.Num(); ++Index)
			{
				Kit.Pieces[WornGearLayout::FIRST_ADAPTER_INDEX + Index].Piece = Adapters[Index];
			}
			// a Resonator starts with a ring in hand; a Generic with its weapon when it has one
			if (Class == ECharacterClass::Resonator || !bHasWeapon)
			{
				Kit.ActiveIndex = WornGearLayout::FIRST_ADAPTER_INDEX;
			}
		}
	}
	// D-297.1, D-297.6: every class brings item kinds from its inventory (D-292's free Energy Potion is gone, D-297.3).
	for (const FCrystalId &Item : Pick.Items)
	{
		if (Item.Type != ECrystalType::None && Kit.ItemPicks.Num() < StartKitRules::STARTER_ITEM_KINDS)
		{
			Kit.ItemPicks.AddUnique(StatStone::Normalize(Item));
		}
	}
	return Kit;
}

FClassDefaultLoadout UClassDefaultLoadoutData::ApplyStartKit(const FClassDefaultLoadout *Base, const FClassDefaultLoadout &Start)
{
	FClassDefaultLoadout Kit = Base ? *Base : FClassDefaultLoadout();
	if (Start.Pieces.ContainsByPredicate([](const FClassDefaultPiece &Piece) { return Piece.Piece != nullptr; }))
	{
		Kit.Pieces = Start.Pieces;
		for (int32 Place = 0; Place < Kit.Pieces.Num(); ++Place)
		{
			FClassDefaultPiece &Into = Kit.Pieces[Place];
			if (Into.Piece && Base && Base->Pieces.IsValidIndex(Place) && Base->Pieces[Place].Piece == Into.Piece)
			{
				const FClassDefaultPiece Picked = Into;
				Into = Base->Pieces[Place];
				Into.SkillPicks = Picked.SkillPicks;
				// S-33f step 2: the Gate's off hand and crystal win; with none picked the class kit's stay (ER-65j)
				Into.OffHand = Picked.OffHand ? Picked.OffHand : Into.OffHand;
				Into.Crystal = Picked.Crystal.Type != ECrystalType::None ? Picked.Crystal : Into.Crystal;
			}
		}
		Kit.ActiveIndex = Start.ActiveIndex;
	}
	if (!Start.InnateSpellPicks.IsEmpty())
	{
		Kit.InnateSpellPicks = Start.InnateSpellPicks;
	}
	Kit.ItemPicks = Start.ItemPicks;
	return Kit;
}

FString UClassDefaultLoadoutData::GetStarterListString() const
{
	const auto Names = [](const auto &Assets)
	{
		TArray<FString> Out;
		for (const auto &Asset : Assets)
		{
			Out.Add(GetNameSafe(Asset));
		}
		return Out.IsEmpty() ? FString(TEXT("(none)")) : FString::Join(Out, TEXT(", "));
	};
	TArray<FString> Items;
	for (const FCrystalId &Item : StarterList.Items)
	{
		Items.Add(ItemIdentity::GetDisplayName(Item));
	}
	return FString::Printf(TEXT("[ClassDefaults] %s starter list (D-288)\n  Weapons: %s\n  Adapters: %s\n  Abilities: %s\n  Spells: %s\n  Items: %s"),
						   *GetName(), *Names(StarterList.Weapons), *Names(StarterList.Adapters), *Names(StarterList.Abilities),
						   *Names(StarterList.Spells), Items.IsEmpty() ? TEXT("(none)") : *FString::Join(Items, TEXT(", ")));
}

void UClassDefaultLoadoutData::PrintStarterList() const
{
	UE_LOG(LogWoRLoadout, Display, TEXT("%s"), *GetStarterListString());
}

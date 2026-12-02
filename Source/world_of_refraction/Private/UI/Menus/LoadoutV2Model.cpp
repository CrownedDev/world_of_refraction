
#include "UI/Menus/LoadoutV2Model.h"
#include "Loadout/WornGear.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/StatStone.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/LoadoutRules.h"
#include "Loadout/WeaponSetRules.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Effects/EffectText.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/Menus/LoadoutV2InventoryModel.h"
#include "UI/WoRIconTable.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "WoRLoadoutV2"

namespace LoadoutV2Build
{
	FText AttachmentName(const FRuntimeAttachedItem &Item);

	ELoadoutV2SocketIcon IconOf(const FRuntimeAttachedItem &Item)
	{
		if (Item.IsEvolution())
		{
			return ELoadoutV2SocketIcon::Evolution;
		}
		if (Item.IsAugmentStone())
		{
			return ELoadoutV2SocketIcon::Stone;
		}
		return Item.IsEmpty() ? ELoadoutV2SocketIcon::Empty : ELoadoutV2SocketIcon::Crystal;
	}

	FText SetName(const FWeaponLoadoutEntry &Set)
	{
		return WoRGameNames::GetHeldPiecesName(Set.WeaponEntry.Weapon, Set.HasOffHand() ? Set.OffHandEntry.Weapon : nullptr);
	}

	FLoadoutV2Entry MakeWeaponEntry(const FWeaponLoadoutEntry &Set, ELoadoutV2Place Place)
	{
		FLoadoutV2Entry Entry;
		Entry.Kind = ELoadoutV2EntryKind::Weapon;
		Entry.Place = Place;
		Entry.Name = SetName(Set);
		Entry.Tier = Set.WeaponEntry.Tier;
		Entry.Sockets = {IconOf(Set.WeaponEntry.AttachedItem), IconOf(Set.WeaponEntry.StoneSocket)};
		Entry.SocketName = AttachmentName(Set.WeaponEntry.AttachedItem);
		Entry.SocketBadges = {WoRLoadoutV2::MakeSocketIcon(Set.WeaponEntry.AttachedItem), WoRLoadoutV2::MakeSocketIcon(Set.WeaponEntry.StoneSocket)};
		if (const UWeaponData *Weapon = Set.WeaponEntry.Weapon)
		{
			Entry.TypeIcon.Kind = ELoadoutV2IconKind::WeaponType;
			Entry.TypeIcon.WeaponType = Weapon->WeaponType;
			Entry.TypeIcon.Name = WoRGameNames::GetHeldWeaponTypeName(Weapon, Set.HasOffHand() ? Set.OffHandEntry.Weapon : nullptr);
		}
		Entry.SkillSlots = Set.GetSkillSlotCount();
		return Entry;
	}

	FLoadoutV2Entry MakeAdapterEntry(const FRingLoadoutEntry &Ring, ELoadoutV2Place Place, int32 AdapterIndex)
	{
		FLoadoutV2Entry Entry;
		Entry.Kind = ELoadoutV2EntryKind::Adapter;
		Entry.Place = Place;
		Entry.AdapterIndex = AdapterIndex;
		Entry.Name = WoRGameNames::GetAdapterName(Ring.RingEntry.Ring, Ring.RingEntry.AttachedItem);
		Entry.Tier = Ring.RingEntry.Tier; // TODO: stage 2b, the built average of the ring and its crystal (D-224 (1))
		Entry.Sockets = {IconOf(Ring.RingEntry.AttachedItem), IconOf(Ring.RingEntry.StoneSocket)};
		Entry.SocketName = AttachmentName(Ring.RingEntry.AttachedItem);
		Entry.SocketBadges = {WoRLoadoutV2::MakeSocketIcon(Ring.RingEntry.AttachedItem), WoRLoadoutV2::MakeSocketIcon(Ring.RingEntry.StoneSocket)};
		Entry.TypeIcon = WoRLoadoutV2::MakeAdapterIcon(Ring.RingEntry);  // D-229
		return Entry;
	}

	int32 CellsUsed(const FCombatLoadout &Loadout, ECharacterClass Class)
	{
		FCombatLoadout Mirror = Loadout;
		Mirror.BuildSlotsFromOldFields(Class);
		int32 Cells = Mirror.IsEvolutionLoadout() ? LoadoutConstants::EVOLUTION_PRIMARY_SLOT_COST : 0;
		for (const FLoadoutSlot &Slot : Mirror.Slots)
		{
			Cells += FLoadoutRules::SlotCost(Slot, Class);
		}
		return Cells;
	}

	bool PrimaryIsFree(const FCombatLoadout &Loadout)
	{
		return !Loadout.IsEvolutionLoadout() && !Loadout.PrimaryWeapon.IsValid() && !Loadout.PrimaryRing.IsValid();
	}

	int32 CountAdapters(const FCombatLoadout &Loadout)
	{
		int32 Count = Loadout.PrimarySlotType == EPrimarySlotType::Ring && Loadout.PrimaryRing.IsValid() ? 1 : 0;
		for (const FRingLoadoutEntry &Ring : Loadout.RingLoadout)
		{
			Count += Ring.IsValid() ? 1 : 0;
		}
		return Count;
	}

	// D-284, CL-03
	FText EvolutionFirstRefusal(const FCombatLoadout &Loadout)
	{
		return Loadout.IsEvolutionLoadout() ? LOCTEXT("RefuseOneEvolution", "One evolution at a time: pick another in its entry to swap.") : FText::GetEmpty();
	}

	// D-284, CL-03, Q-650b
	void MakeRoomForEvolution(FCombatLoadout &Loadout, ECharacterClass Class)
	{
		if (PrimaryIsFree(Loadout))
		{
			return;
		}
		const bool bWeaponFirst = Loadout.PrimarySlotType == EPrimarySlotType::Weapon || Loadout.PrimarySlotType == EPrimarySlotType::None;
		const FWeaponLoadoutEntry FirstWeapon = Loadout.PrimaryWeapon;
		const FRingLoadoutEntry FirstAdapter = Loadout.PrimaryRing;
		const bool bAdapterFirst = Loadout.PrimarySlotType == EPrimarySlotType::Ring;  // CL-05
		const bool bEvolutionFirst = Loadout.PrimarySlotType == EPrimarySlotType::Evolution;
		const bool bWeaponMoves = Class == ECharacterClass::Generic && bWeaponFirst && FirstWeapon.IsValid();
		const bool bAdapterMoves = Class == ECharacterClass::Generic && bAdapterFirst && FirstAdapter.IsValid();
		Loadout.EditSlots(Class, [&](FCombatLoadout &Edited)
		{
			Edited.ClearSlotAt(WornGearLayout::PRIMARY_INDEX);
			if (bWeaponFirst)
			{
				Edited.PrimaryWeapon.Clear();
			}
			if (bAdapterFirst)
			{
				Edited.PrimaryRing.Clear();
			}
			if (bEvolutionFirst)
			{
				Edited.PrimaryEvolution = FEvolutionAttachment();
				Edited.PrimaryEvolutionInstance = FGuid();
			}
			Edited.PrimarySlotType = EPrimarySlotType::None;
			if (bWeaponMoves)
			{
				Edited.PutSlotAt(WornGearLayout::SECONDARY_INDEX, FLoadoutSlot::FromWeaponLoadoutEntry(FirstWeapon));
				Edited.SecondarySlotType = ESecondarySlotType::Weapon;
			}
			else if (bAdapterMoves)
			{
				Edited.PutSlotAt(WornGearLayout::FIRST_ADAPTER_INDEX + Edited.RingLoadout.Num(), FLoadoutSlot::FromRingLoadoutEntry(FirstAdapter));
			}
		});
	}
}

namespace LoadoutV2Build
{
	constexpr int32 DEBUG_INDENT_SPACES = 2;

	int32 CountWeaponEntries(const FCombatLoadout &Loadout, ECharacterClass Class)
	{
		const bool bWeaponPrimary = Loadout.PrimarySlotType == EPrimarySlotType::Weapon || Loadout.PrimarySlotType == EPrimarySlotType::None;
		int32 Count = bWeaponPrimary && Loadout.PrimaryWeapon.IsValid() ? 1 : 0;
		Count += Class == ECharacterClass::Generic && Loadout.SecondarySlotType == ESecondarySlotType::Weapon && Loadout.SecondaryWeapon.IsValid() ? 1 : 0;
		return Count;
	}

	bool HoldsPiece(const FCombatLoadout &Loadout, const FGuid &ID)
	{
		if (!ID.IsValid())
		{
			return false;
		}
		if (Loadout.PrimaryWeapon.WeaponEntry.PersistentID == ID || Loadout.SecondaryWeapon.WeaponEntry.PersistentID == ID ||
			Loadout.PrimaryWeapon.OffHandEntry.PersistentID == ID || Loadout.SecondaryWeapon.OffHandEntry.PersistentID == ID ||
			Loadout.PrimaryRing.RingEntry.PersistentID == ID)
		{
			return true;
		}
		return Loadout.RingLoadout.ContainsByPredicate([&ID](const FRingLoadoutEntry &Ring) { return Ring.RingEntry.PersistentID == ID; });
	}

	FRuntimeAttachedItem EvolutionAttachment(const FEvolutionInventoryEntry &Owned)
	{
		return WoRLoadoutV2::MakeEvolutionAttachment(Owned);
	}

	FText AttachmentName(const FRuntimeAttachedItem &Item)
	{
		if (Item.IsEvolution())
		{
			return Item.Evolution.Item ? FText::FromString(Item.Evolution.Item->ItemName) : LOCTEXT("AttachmentEvolutionNoItem", "Evolution");
		}
		return Item.IsEmpty() ? FText::GetEmpty() : WoRGameNames::GetCrystalTypeName(StatStone::AsRowId(Item.Crystal.Id).Type);
	}

	FText SocketWord(const FRuntimeAttachedItem &Item, int32 SocketNumber)
	{
		if (Item.IsEvolution())
		{
			return LOCTEXT("SocketWordEvolution", "Evolution");
		}
		if (Item.IsAugmentStone())
		{
			return LOCTEXT("SocketWordStone", "Stone");
		}
		if (!Item.IsEmpty())
		{
			return LOCTEXT("SocketWordCrystal", "Crystal");
		}
		return FText::Format(LOCTEXT("SocketWordEmpty", "Augment socket {0}"), FText::AsNumber(SocketNumber));
	}

	FText AttachmentLine(const FRuntimeAttachedItem &Item)
	{
		if (Item.IsEmpty())
		{
			return LOCTEXT("SocketEmptyLine", "Empty");
		}
		const EItemTier Tier = Item.IsEvolution() ? Item.Evolution.Tier : StatStone::AsRowId(Item.Crystal.Id).Tier;
		const ESpellElement Element = Item.GetElement();
		const FText Name = FText::Format(LOCTEXT("AttachmentNameTier", "{0}  {1}"), AttachmentName(Item), WoRGameNames::GetTierLetter(Tier));
		return Element == ESpellElement::None ? Name : FText::Format(LOCTEXT("AttachmentWithElement", "{0} · {1}"), Name, WoRGameNames::GetElementName(Element));
	}

	FText ScalingLine(const TArray<FPillarScaling> &Scaling)
	{
		TArray<FText> Parts;
		for (const FPillarScaling &Each : Scaling)
		{
			Parts.Add(FText::Format(LOCTEXT("ScalingPart", "{0} {1}"), WoRGameNames::GetPillarName(Each.Pillar),
									StaticEnum<EScalingTier>()->GetDisplayNameTextByValue(static_cast<int64>(Each.Tier))));
		}
		return FText::Join(LOCTEXT("ScalingSeparator", " · "), Parts);
	}

	FLoadoutV2DetailLine *AddLine(TArray<FLoadoutV2DetailLine> &Lines, ELoadoutV2DetailKind Kind, const FText &Label, const FText &Value, int32 Depth = 0)
	{
		if (Kind == ELoadoutV2DetailKind::Stat && Value.IsEmpty())
		{
			return nullptr;
		}
		FLoadoutV2DetailLine &Line = Lines.AddDefaulted_GetRef();
		Line.Kind = Kind;
		Line.Depth = Depth;
		Line.Label = Label;
		Line.Value = Value;
		return &Line;
	}

	void SetTier(FLoadoutV2DetailLine *Line, EItemTier Tier)
	{
		if (Line)
		{
			Line->bHasTier = true;
			Line->Tier = Tier;
		}
	}

	// ET-50
	void AddEffects(TArray<FLoadoutV2DetailLine> &Lines, const UEquipmentDataBase *Piece, bool bSimple)
	{
		if (!Piece)
		{
			return;
		}
		TArray<FSkillEffect> Effects = Piece->GetStartingEffects();
		Effects.Append(Piece->GetConditionalEffects());
		if (Effects.IsEmpty())
		{
			return;
		}
		if (bSimple)
		{
			for (const FText &Short : EffectText::BuildShortForm(Effects, EEffectTextSource::Gear))
			{
				AddLine(Lines, ELoadoutV2DetailKind::Effect, FText::GetEmpty(), Short);
			}
			return;
		}
		for (const FEffectTextLine &Line : EffectText::BuildTree(Effects, EEffectTextSource::Gear))
		{
			FLoadoutV2DetailLine *Added = AddLine(Lines, ELoadoutV2DetailKind::Effect, FText::GetEmpty(), Line.Text, Line.Depth);
			if (Added && Line.Kind == EEffectTextLineKind::Effect && Effects.IsValidIndex(Line.EffectIndex) && Effects[Line.EffectIndex].Payloads.Num() > 0)
			{
				Added->Icon.Kind = ELoadoutV2IconKind::Effect;
				Added->Icon.EffectType = Effects[Line.EffectIndex].Payloads[0].EffectType;
				Added->Icon.Element = Effects[Line.EffectIndex].Payloads[0].Element;
				Added->Icon.Name = StaticEnum<ESkillEffectType>()->GetDisplayNameTextByValue(static_cast<int64>(Added->Icon.EffectType));
			}
		}
	}

	void AddWeaponPiece(TArray<FLoadoutV2DetailLine> &Lines, const FWeaponInventoryEntry &Owned, bool bSimple)
	{
		const UWeaponData *Weapon = Owned.Weapon;
		if (!Weapon)
		{
			return;
		}
		FLoadoutV2DetailLine *Piece = AddLine(Lines, ELoadoutV2DetailKind::Piece, FText::FromString(Weapon->GetDisplayName()), WoRGameNames::GetTierLetter(Owned.Tier));
		SetTier(Piece, Owned.Tier);
		if (Piece)
		{
			Piece->Icon.Kind = ELoadoutV2IconKind::WeaponType;
			Piece->Icon.WeaponType = Weapon->WeaponType;
			Piece->Icon.Name = WoRGameNames::GetHeldWeaponTypeName(Weapon);
			Piece->TypeName = Piece->Icon.Name;
		}
		AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("DetailPower", "Power"), Weapon->Power > 0 ? FText::AsNumber(Weapon->Power) : FText::GetEmpty());
		AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("DetailScaling", "Scaling"), ScalingLine(Weapon->StatScaling));
		AddEffects(Lines, Weapon, bSimple);
	}

	void AddSockets(TArray<FLoadoutV2DetailLine> &Lines, const FRuntimeAttachedItem &Socket1, const FRuntimeAttachedItem &Socket2)
	{
		const FRuntimeAttachedItem *Sockets[] = {&Socket1, &Socket2};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Sockets); ++Index)
		{
			const FRuntimeAttachedItem &Socket = *Sockets[Index];
			if (FLoadoutV2DetailLine *Line = AddLine(Lines, ELoadoutV2DetailKind::Socket, SocketWord(Socket, Index + 1), AttachmentLine(Socket)))
			{
				Line->Icon = WoRLoadoutV2::MakeSocketIcon(Socket);
				Line->bHasTier = WoRLoadoutV2::GetAttachmentTier(Socket, Line->Tier);
			}
		}
	}

	// D-226, D-227
	void AddPieceAndCrystalTiers(TArray<FLoadoutV2DetailLine> &Lines, const FText &PieceWord, EItemTier PieceTier,
								 const FRuntimeAttachedItem &Socket)
	{
		const auto AddTierLine = [&Lines](const FText &Word, EItemTier Tier)
		{
			FLoadoutV2DetailLine &Line = Lines.AddDefaulted_GetRef();
			Line.Kind = ELoadoutV2DetailKind::Stat;
			Line.Label = FText::Format(LOCTEXT("DetailTierInBrackets", "{0} ({1})"), Word, WoRGameNames::GetTierLetter(Tier));
			SetTier(&Line, Tier);
		};
		AddTierLine(PieceWord, PieceTier);
		if (const TOptional<EItemTier> SocketTier = CrystalEffectTable::GetSocketSkillTier(Socket))
		{
			AddTierLine(LOCTEXT("DetailCrystalWord", "Crystal"), SocketTier.GetValue());
		}
	}

	void AddWeaponSet(TArray<FLoadoutV2DetailLine> &Lines, const FWeaponLoadoutEntry &Set, bool bSimple)
	{
		AddWeaponPiece(Lines, Set.WeaponEntry, bSimple);
		if (Set.HasOffHand())
		{
			AddWeaponPiece(Lines, Set.OffHandEntry, bSimple);
		}
		AddSockets(Lines, Set.WeaponEntry.AttachedItem, Set.WeaponEntry.StoneSocket);
		AddPieceAndCrystalTiers(Lines, LOCTEXT("DetailWeaponWord", "Weapon"), Set.WeaponEntry.Tier, Set.WeaponEntry.AttachedItem);
		AddLine(Lines, ELoadoutV2DetailKind::SkillSlots, LOCTEXT("DetailSkillSlots", "Skill slots"), FText::AsNumber(Set.GetSkillSlotCount()));
	}

	void AddAdapter(TArray<FLoadoutV2DetailLine> &Lines, const FRingInventoryEntry &Owned, bool bSimple)
	{
		if (const URingData *Adapter = Owned.Ring)
		{
			if (FLoadoutV2DetailLine *Piece = AddLine(Lines, ELoadoutV2DetailKind::Piece, WoRGameNames::GetAdapterName(Adapter, Owned.AttachedItem), WoRGameNames::GetTierLetter(Owned.Tier)))
			{
				SetTier(Piece, Owned.Tier);
				Piece->TypeName = WoRGameNames::GetAdapterFormName(Adapter->Form);
			}
			AddEffects(Lines, Adapter, bSimple);
		}
		AddSockets(Lines, Owned.AttachedItem, Owned.StoneSocket);
		AddPieceAndCrystalTiers(Lines, WoRGameNames::GetAdapterWord(), Owned.Tier, Owned.AttachedItem);
	}

	const FWeaponLoadoutEntry *FindWeaponSet(const FCombatLoadout &Loadout, const FLoadoutV2Entry &Entry)
	{
		if (Entry.Kind != ELoadoutV2EntryKind::Weapon)
		{
			return nullptr;
		}
		return Entry.Place == ELoadoutV2Place::Primary ? &Loadout.PrimaryWeapon : Entry.Place == ELoadoutV2Place::Secondary ? &Loadout.SecondaryWeapon : nullptr;
	}

	const FRingLoadoutEntry *FindAdapter(const FCombatLoadout &Loadout, const FLoadoutV2Entry &Entry)
	{
		if (Entry.Kind != ELoadoutV2EntryKind::Adapter)
		{
			return nullptr;
		}
		if (Entry.Place == ELoadoutV2Place::Primary)
		{
			return &Loadout.PrimaryRing;
		}
		return Loadout.RingLoadout.IsValidIndex(Entry.AdapterIndex) ? &Loadout.RingLoadout[Entry.AdapterIndex] : nullptr;
	}

	int32 PlaceOf(const FLoadoutV2Entry &Entry)
	{
		switch (Entry.Place)
		{
		case ELoadoutV2Place::Primary:
			return WornGearLayout::PRIMARY_INDEX;
		case ELoadoutV2Place::Secondary:
			return WornGearLayout::SECONDARY_INDEX;
		case ELoadoutV2Place::Adapter:
			return Entry.AdapterIndex == INDEX_NONE ? INDEX_NONE : WornGearLayout::FIRST_ADAPTER_INDEX + Entry.AdapterIndex;
		default:
			return INDEX_NONE;
		}
	}

	void PutPiece(FCombatLoadout &Loadout, ECharacterClass Class, int32 Place, const FLoadoutSlot &Piece)
	{
		Loadout.EditSlots(Class, [Place, &Piece](FCombatLoadout &Edited) { Edited.PutSlotAt(Place, Piece); });
	}

	FLoadoutScreenRow ScreenRowOf(const FCombatLoadout &Loadout, const FLoadoutV2Entry &Entry)
	{
		FLoadoutScreenRow Row;
		switch (Entry.Kind)
		{
		case ELoadoutV2EntryKind::Evolution:
			Row.Kind = ELoadoutScreenRowKind::EvolutionSeat;
			Row.Place = ELoadoutScreenPlace::Primary;
			break;
		case ELoadoutV2EntryKind::Adapter:
			Row.Kind = ELoadoutScreenRowKind::Adapter;
			Row.Place = Entry.Place == ELoadoutV2Place::Primary ? ELoadoutScreenPlace::Primary : ELoadoutScreenPlace::Adapter;
			Row.AdapterIndex = Entry.AdapterIndex;
			if (const FRingLoadoutEntry *Ring = FindAdapter(Loadout, Entry))
			{
				Row.GearID = Ring->RingEntry.PersistentID;
			}
			break;
		case ELoadoutV2EntryKind::Weapon:
		default:
			Row.Kind = ELoadoutScreenRowKind::Weapon;
			Row.Place = Entry.Place == ELoadoutV2Place::Secondary ? ELoadoutScreenPlace::Secondary : ELoadoutScreenPlace::Primary;
			if (const FWeaponLoadoutEntry *Set = FindWeaponSet(Loadout, Entry))
			{
				Row.GearID = Set->WeaponEntry.PersistentID;
			}
			break;
		}
		return Row;
	}

	FText CheckDraftPieces(ECharacterClass Class, const FLoadoutV2Draft &Draft)
	{
		const bool bGear = Draft.Kind != ELoadoutV2DraftKind::Evolution;
		if (bGear && !Draft.Socket2.IsEmpty() && !Draft.Socket2.IsAugmentStone())
		{
			return LOCTEXT("RefuseSocket2Stone", "The second socket takes a stone.");
		}
		if (Draft.Kind == ELoadoutV2DraftKind::Weapon)
		{
			if (Draft.MainHand.Weapon && Draft.MainHand.Weapon->WeaponType == EWeaponType::Shield)
			{
				return WeaponSetRules::GetPairRefusalText(WeaponSetRules::EPairRefusal::ShieldInMainHand);
			}
			if (Draft.OffHand.IsValid())
			{
				if (Class != ECharacterClass::Generic)
				{
					return LOCTEXT("RefuseOnlyGenericPairs", "Only a Generic can dual wield.");
				}
				const WeaponSetRules::EPairRefusal Pair = WeaponSetRules::CheckPair(Draft.MainHand, Draft.OffHand);
				if (Pair != WeaponSetRules::EPairRefusal::None)
				{
					return WeaponSetRules::GetPairRefusalText(Pair);
				}
			}
			else if (Draft.MainHand.Weapon && !Draft.MainHand.Weapon->CanBeHeldAlone())
			{
				return LOCTEXT("RefuseTwinOnly", "Twin only: needs two, one item here.");
			}
			if (Draft.Socket1.IsEvolution() && Class == ECharacterClass::Resonator)
			{
				return LOCTEXT("RefuseResonatorEvolution", "Resonators put evolutions on adapters only.");
			}
		}
		if (Draft.Kind == ELoadoutV2DraftKind::Adapter && Draft.Socket1.IsEvolution() && Class == ECharacterClass::Generic)
		{
			return LOCTEXT("RefuseGenericEvolution", "Generics put evolutions on weapons only.");
		}
		return FText::GetEmpty();
	}

	FText CheckCells(const FCombatLoadout &After, ECharacterClass Class, int32 &OutCellsAfter)
	{
		const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
		OutCellsAfter = CellsUsed(After, Class);
		if (OutCellsAfter > Limits.Budget)
		{
			return FText::Format(LOCTEXT("RefuseOverCells", "Over the cells: {0} of {1}."), FText::AsNumber(OutCellsAfter), FText::AsNumber(Limits.Budget));
		}
		return FText::GetEmpty();
	}
}

FLoadoutV2WeaponsPage WoRLoadoutV2::BuildWeaponsPage(const FCombatLoadout &Loadout, ECharacterClass Class)
{
	using namespace LoadoutV2Build;
	FLoadoutV2WeaponsPage Page;
	const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);

	if (Loadout.IsEvolutionLoadout())
	{
		FLoadoutV2Entry Seat;
		Seat.Kind = ELoadoutV2EntryKind::Evolution;
		Seat.Place = ELoadoutV2Place::Seat;
		Seat.Name = Loadout.PrimaryEvolution.Item ? FText::FromString(Loadout.PrimaryEvolution.Item->ItemName) : LOCTEXT("EvolutionMissing", "Evolution (missing)");
		Seat.Tier = Loadout.PrimaryEvolution.Tier;
		Seat.CrystalLine = GetEvolutionCrystalLine(Loadout.PrimaryEvolution.Item, Seat.Tier);
		Seat.TypeLine = GetEvolutionTypeLine(Loadout.PrimaryEvolution.Item, Seat.Tier);
		if (Loadout.PrimaryEvolution.Item)
		{
			// S-58 5b PIE: the row's icon box was empty; the element gem, as the gear view's evolution tiles (MakeSocketIcon)
			Seat.TypeIcon.Kind = ELoadoutV2IconKind::Element;
			Seat.TypeIcon.Element = Loadout.PrimaryEvolution.Item->GetAssociatedElement();
			Seat.TypeIcon.Name = Seat.Name;
		}
		Page.Entries.Add(MoveTemp(Seat));
	}
	int32 WeaponEntries = 0;
	const bool bWeaponPrimary = Loadout.PrimarySlotType == EPrimarySlotType::Weapon || Loadout.PrimarySlotType == EPrimarySlotType::None;
	if (bWeaponPrimary && Loadout.PrimaryWeapon.IsValid())
	{
		Page.Entries.Add(MakeWeaponEntry(Loadout.PrimaryWeapon, ELoadoutV2Place::Primary));
		++WeaponEntries;
	}
	else if (Loadout.PrimarySlotType == EPrimarySlotType::Ring && Loadout.PrimaryRing.IsValid())
	{
		Page.Entries.Add(MakeAdapterEntry(Loadout.PrimaryRing, ELoadoutV2Place::Primary, INDEX_NONE));
	}
	if (Class == ECharacterClass::Generic && Loadout.SecondarySlotType == ESecondarySlotType::Weapon && Loadout.SecondaryWeapon.IsValid())
	{
		Page.Entries.Add(MakeWeaponEntry(Loadout.SecondaryWeapon, ELoadoutV2Place::Secondary));
		++WeaponEntries;
	}
	if (Class != ECharacterClass::Caster)
	{
		for (int32 Index = 0; Index < Loadout.RingLoadout.Num(); ++Index)
		{
			if (Loadout.RingLoadout[Index].IsValid())
			{
				Page.Entries.Add(MakeAdapterEntry(Loadout.RingLoadout[Index], ELoadoutV2Place::Adapter, Index));
			}
		}
	}
	TArray<FText> Names;
	TArray<EItemTier> Tiers;
	for (const FLoadoutV2Entry &Entry : Page.Entries)
	{
		Names.Add(Entry.Name);
		Tiers.Add(Entry.Tier);
	}
	WoRGameNames::NumberRepeatedNames(Names, Tiers);
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		Page.Entries[Index].Name = Names[Index];
	}
	if (WeaponEntries > 1)
	{
		const ELoadoutV2Place InHand = Loadout.bShowPrimary ? ELoadoutV2Place::Primary : ELoadoutV2Place::Secondary;
		for (FLoadoutV2Entry &Entry : Page.Entries)
		{
			Entry.bActive = Entry.Kind == ELoadoutV2EntryKind::Weapon && Entry.Place == InHand;
		}
	}

	Page.CellsUsed = CellsUsed(Loadout, Class);
	Page.CellsBudget = Limits.Budget;
	Page.CellsLine = FText::Format(LOCTEXT("CellsLine", "Cells used {0} of {1}"), FText::AsNumber(Page.CellsUsed), FText::AsNumber(Page.CellsBudget));
	Page.AddFrameLine = FText::Format(LOCTEXT("AddFrameLine", "{0}/{1} left"), FText::AsNumber(FMath::Max(0, Page.CellsBudget - Page.CellsUsed)),
									  FText::AsNumber(Page.CellsBudget));
	const int32 Adapters = CountAdapters(Loadout);
	const bool bWeaponRoom = WeaponEntries < Limits.MaxWeapons;
	const bool bAdapterRoom = Limits.MaxAdapters == LoadoutClassTable::NO_LIMIT || Adapters < Limits.MaxAdapters;
	const int32 Items = WeaponEntries + Adapters + (Loadout.IsEvolutionLoadout() ? 1 : 0);
	const bool bItemRoom = Limits.MaxItems == LoadoutClassTable::NO_LIMIT || Items < Limits.MaxItems;
	Page.bCanAdd = Class == ECharacterClass::Caster || (bItemRoom && (bWeaponRoom || bAdapterRoom));
	return Page;
}

bool WoRLoadoutV2::ApplyDraft(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Draft &Draft, FText &OutRefusal)
{
	using namespace LoadoutV2Build;
	OutRefusal = FText::GetEmpty();
	switch (Draft.Kind)
	{
	case ELoadoutV2DraftKind::Weapon:
	{
		if (!Draft.MainHand.IsValid())
		{
			OutRefusal = LOCTEXT("RefuseNoMainHand", "Pick a main hand.");
			return false;
		}
		FWeaponLoadoutEntry Set;
		Set.WeaponEntry = Draft.MainHand;
		Set.WeaponEntry.AttachedItem = Draft.Socket1;  // D-210
		Set.WeaponEntry.StoneSocket = Draft.Socket2;
		Set.OffHandEntry = Draft.OffHand;
		if (PrimaryIsFree(Loadout))
		{
			Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
			PutPiece(Loadout, Class, WornGearLayout::PRIMARY_INDEX, FLoadoutSlot::FromWeaponLoadoutEntry(Set));
			return true;
		}
		if (Class == ECharacterClass::Generic && !Loadout.SecondaryWeapon.IsValid())
		{
			PutPiece(Loadout, Class, WornGearLayout::SECONDARY_INDEX, FLoadoutSlot::FromWeaponLoadoutEntry(Set));
			return true;
		}
		if (Class == ECharacterClass::Caster)
		{
			// D-287, D-285
			MakeRoomForEvolution(Loadout, Class);
			Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
			PutPiece(Loadout, Class, WornGearLayout::PRIMARY_INDEX, FLoadoutSlot::FromWeaponLoadoutEntry(Set));
			return true;
		}
		OutRefusal = LOCTEXT("RefuseNoWeaponEntry", "No free weapon entry.");
		return false;
	}
	case ELoadoutV2DraftKind::Adapter:
	{
		if (!Draft.Adapter.IsValid())
		{
			OutRefusal = LOCTEXT("RefuseNoAdapter", "Pick an adapter.");
			return false;
		}
		FRingLoadoutEntry Ring;
		Ring.RingEntry = Draft.Adapter;
		Ring.RingEntry.AttachedItem = Draft.Socket1;
		Ring.RingEntry.StoneSocket = Draft.Socket2;
		if (Class == ECharacterClass::Caster)
		{
			MakeRoomForEvolution(Loadout, Class);  // D-287
			Loadout.PrimarySlotType = EPrimarySlotType::Ring;
			PutPiece(Loadout, Class, WornGearLayout::PRIMARY_INDEX, FLoadoutSlot::FromRingLoadoutEntry(Ring));
			return true;
		}
		const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
		if (Limits.MaxAdapters != LoadoutClassTable::NO_LIMIT && CountAdapters(Loadout) >= Limits.MaxAdapters)
		{
			OutRefusal = LOCTEXT("RefuseNoAdapterEntry", "No free adapter entry.");
			return false;
		}
		// D-210
		PutPiece(Loadout, Class, WornGearLayout::FIRST_ADAPTER_INDEX + Loadout.RingLoadout.Num(), FLoadoutSlot::FromRingLoadoutEntry(Ring));
		return true;
	}
	case ELoadoutV2DraftKind::Evolution:
	default:
	{
		if (!Draft.Socket1.IsEvolution() || !Draft.Socket1.Evolution.Item)
		{
			OutRefusal = LOCTEXT("RefuseNoEvolution", "Pick an evolution.");
			return false;
		}
		OutRefusal = EvolutionFirstRefusal(Loadout);
		if (!OutRefusal.IsEmpty())
		{
			return false;
		}
		MakeRoomForEvolution(Loadout, Class);  // D-284
		Loadout.PrimarySlotType = EPrimarySlotType::Evolution;
		Loadout.PrimaryEvolution = Draft.Socket1.Evolution;
		Loadout.PrimaryEvolutionInstance = Draft.EvolutionInstance;
		return true;
	}
	}
}

FText WoRLoadoutV2::GetLeftEntryNames(const FCombatLoadout &Before, const FCombatLoadout &After, ECharacterClass Class)
{
	using namespace LoadoutV2Build;
	TArray<FText> Left;
	for (const FLoadoutV2Entry &Entry : BuildWeaponsPage(Before, Class).Entries)
	{
		if (Entry.Kind == ELoadoutV2EntryKind::Evolution)
		{
			continue;
		}
		const FLoadoutV2Draft Piece = DraftFromEntry(Before, Entry);
		const FGuid ID = Entry.Kind == ELoadoutV2EntryKind::Adapter ? Piece.Adapter.PersistentID : Piece.MainHand.PersistentID;
		if (ID.IsValid() && !HoldsPiece(After, ID))
		{
			Left.Add(Entry.Name);
		}
	}
	return FText::Join(LOCTEXT("LeftEntryJoin", ", "), Left);
}

FText WoRLoadoutV2::CheckDraft(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Draft &Draft, int32 &OutCellsAfter)
{
	using namespace LoadoutV2Build;
	OutCellsAfter = CellsUsed(Loadout, Class);
	const FText PieceRefusal = CheckDraftPieces(Class, Draft);
	if (!PieceRefusal.IsEmpty())
	{
		return PieceRefusal;
	}
	FCombatLoadout After = Loadout;
	FText Refusal;
	if (!ApplyDraft(After, Class, Draft, Refusal))
	{
		return Refusal;
	}
	return CheckCells(After, Class, OutCellsAfter);
}

TArray<FLoadoutV2OffHandChoice> WoRLoadoutV2::BuildOffHandChoices(const FWeaponInventoryEntry &MainHand, const TArray<FWeaponInventoryEntry> &OwnedWeapons,
																 ECharacterClass Class)
{
	TArray<FLoadoutV2OffHandChoice> Choices;
	for (const FWeaponInventoryEntry &Owned : OwnedWeapons)
	{
		if (!Owned.Weapon || (Owned.PersistentID.IsValid() && Owned.PersistentID == MainHand.PersistentID))
		{
			continue;
		}
		FLoadoutV2OffHandChoice &Choice = Choices.AddDefaulted_GetRef();
		Choice.Weapon = Owned;
		if (Class != ECharacterClass::Generic)
		{
			Choice.Refusal = LOCTEXT("RefuseOnlyGenericPairs", "Only a Generic can dual wield.");
			continue;
		}
		const WeaponSetRules::EPairRefusal Pair = WeaponSetRules::CheckPair(MainHand, Owned);
		if (Pair == WeaponSetRules::EPairRefusal::DifferentTypes && MainHand.Weapon)
		{
			Choice.Refusal = FText::Format(LOCTEXT("RefusePairsOnlyWith", "Pairs only with a {0}."), WoRGameNames::GetWeaponTypeName(MainHand.Weapon->WeaponType));
		}
		else if (Pair == WeaponSetRules::EPairRefusal::NotPairable && MainHand.Weapon && !MainHand.Weapon->CanBePaired())
		{
			Choice.Refusal = FText::Format(LOCTEXT("RefuseMainTakesNoOffHand", "{0} takes no off hand."), FText::FromString(MainHand.Weapon->GetDisplayName()));
		}
		else if (Pair != WeaponSetRules::EPairRefusal::None)
		{
			Choice.Refusal = WeaponSetRules::GetPairRefusalText(Pair);
		}
	}
	return Choices;
}

TArray<FLoadoutV2MainHandChoice> WoRLoadoutV2::BuildMainHandChoices(const FCombatLoadout &Loadout, ECharacterClass Class,
																	 const TArray<FWeaponInventoryEntry> &OwnedWeapons)
{
	const auto InLoadout = [&Loadout](const FGuid &ID)
	{
		return ID.IsValid() && (Loadout.PrimaryWeapon.WeaponEntry.PersistentID == ID || Loadout.SecondaryWeapon.WeaponEntry.PersistentID == ID ||
								Loadout.PrimaryWeapon.OffHandEntry.PersistentID == ID || Loadout.SecondaryWeapon.OffHandEntry.PersistentID == ID);
	};
	TArray<FLoadoutV2MainHandChoice> Choices;
	for (const FWeaponInventoryEntry &Owned : OwnedWeapons)
	{
		if (!Owned.Weapon || InLoadout(Owned.PersistentID))
		{
			continue;
		}
		FLoadoutV2MainHandChoice &Choice = Choices.AddDefaulted_GetRef();
		Choice.Weapon = Owned;
		FLoadoutV2Draft Draft;
		Draft.Kind = ELoadoutV2DraftKind::Weapon;
		Draft.MainHand = Owned;
		Draft.Socket1 = Owned.AttachedItem;
		Draft.Socket2 = Owned.StoneSocket;
		Choice.Refusal = CheckDraft(Loadout, Class, Draft, Choice.CellsAfter);
	}
	return Choices;
}

bool WoRLoadoutV2::SetMainHand(FLoadoutV2Draft &Draft, const FWeaponInventoryEntry &MainHand)
{
	Draft.MainHand = MainHand;
	Draft.Socket1 = MainHand.AttachedItem;  // Q-476c
	Draft.Socket2 = MainHand.StoneSocket;
	if (!Draft.OffHand.IsValid())
	{
		return false;
	}
	const WeaponSetRules::EPairRefusal Pair = WeaponSetRules::CheckPair(MainHand, Draft.OffHand);
	if (Pair != WeaponSetRules::EPairRefusal::NotPairable && Pair != WeaponSetRules::EPairRefusal::DifferentTypes)
	{
		return false;
	}
	Draft.OffHand = FWeaponInventoryEntry();
	return true;
}

FText WoRLoadoutV2::GetWeaponRowName(const FText &Name, const UWeaponData *Weapon)
{
	const FText Type = WoRGameNames::GetHeldWeaponTypeName(Weapon);
	return Type.IsEmpty() ? Name : FText::Format(LOCTEXT("WeaponRowName", "{0} · {1}"), Name, Type);
}

FLoadoutV2Compare WoRLoadoutV2::BuildCompare(const FWeaponInventoryEntry &Equipped, const FWeaponInventoryEntry &Selected)
{
	FLoadoutV2Compare Compare;
	Compare.EquippedPower = Equipped.Weapon ? Equipped.Weapon->Power : 0;
	Compare.SelectedPower = Selected.Weapon ? Selected.Weapon->Power : 0;
	Compare.CellsChange = 0;  // D-287
	// D-224
	// OBSOLETE, deleted in stage 6).
	return Compare;
}

TArray<FLoadoutV2KindChoice> WoRLoadoutV2::BuildAddKinds(const FCombatLoadout &Loadout, ECharacterClass Class)
{
	using namespace LoadoutV2Build;
	const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
	const FLoadoutV2WeaponsPage Page = BuildWeaponsPage(Loadout, Class);
	// D-220
	const FText ClassName = WoRGameNames::GetCharacterClassName(Class);
	const FText Full = Limits.MaxItems == LoadoutClassTable::NO_LIMIT
						   ? LOCTEXT("RefuseEntriesFull", "Every entry is taken.")
						   : FText::Format(LOCTEXT("RefusePieceLimit", "A {0} holds at most {1} {1}|plural(one=piece,other=pieces)."), ClassName, Limits.MaxItems);
	TArray<FLoadoutV2KindChoice> Kinds;

	FLoadoutV2KindChoice &Weapon = Kinds.AddDefaulted_GetRef();
	Weapon.Kind = ELoadoutV2DraftKind::Weapon;
	Weapon.Name = LOCTEXT("KindWeapon", "Add a weapon");
	const bool bWeaponPlace = PrimaryIsFree(Loadout) || (Class == ECharacterClass::Generic && !Loadout.SecondaryWeapon.IsValid());
	if (Class == ECharacterClass::Caster)
	{
		// D-287
	}
	else if (!Page.bCanAdd)
	{
		Weapon.Refusal = Full;
	}
	else if (CountWeaponEntries(Loadout, Class) >= Limits.MaxWeapons)
	{
		Weapon.Refusal = FText::Format(LOCTEXT("RefuseWeaponLimit", "A {0} holds at most {1} {1}|plural(one=weapon,other=weapons)."), ClassName, Limits.MaxWeapons);
	}
	else if (!bWeaponPlace)
	{
		Weapon.Refusal = LOCTEXT("RefuseNoWeaponEntry", "No free weapon entry.");
	}

	FLoadoutV2KindChoice &Adapter = Kinds.AddDefaulted_GetRef();
	Adapter.Kind = ELoadoutV2DraftKind::Adapter;
	Adapter.Name = FText::Format(LOCTEXT("KindAdapter", "Add an {0}"), WoRGameNames::GetAdapterWord().ToLower());  // D-062
	const bool bAdapterRoom = Class == ECharacterClass::Caster
								|| Limits.MaxAdapters == LoadoutClassTable::NO_LIMIT || CountAdapters(Loadout) < Limits.MaxAdapters;
	if (!Page.bCanAdd)
	{
		Adapter.Refusal = Full;
	}
	else if (!bAdapterRoom && Class != ECharacterClass::Caster)
	{
		Adapter.Refusal = FText::Format(LOCTEXT("RefuseAdapterLimit", "A {0} holds at most {1} {1}|plural(one=adapter,other=adapters)."), ClassName, Limits.MaxAdapters);
	}
	else if (!bAdapterRoom)
	{
		Adapter.Refusal = LOCTEXT("RefuseNoAdapterEntry", "No free adapter entry.");
	}

	FLoadoutV2KindChoice &Evolution = Kinds.AddDefaulted_GetRef();
	Evolution.Kind = ELoadoutV2DraftKind::Evolution;
	Evolution.Name = LOCTEXT("KindEvolution", "Add an evolution");
	// Q-640
	if (!Loadout.IsEvolutionLoadout())
	{
		// D-284
		Evolution.Refusal = EvolutionFirstRefusal(Loadout);
	}
	return Kinds;
}

namespace LoadoutV2Replace
{
	// D-116
	bool TakeOut(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry, FText &OutRefusal)
	{
		if (WoRLoadoutV2::RemoveEntry(Loadout, Class, Entry, OutRefusal))
		{
			return true;
		}
		if (Entry.Place != ELoadoutV2Place::Primary && Entry.Place != ELoadoutV2Place::Seat)
		{
			return false;
		}
		OutRefusal = FText::GetEmpty();
		Loadout.EditSlots(Class, [](FCombatLoadout &Edited)
		{
			Edited.ClearSlotAt(WornGearLayout::PRIMARY_INDEX);
			Edited.PrimaryWeapon.Clear();
			Edited.PrimaryRing.Clear();
			Edited.PrimaryEvolution = FEvolutionAttachment();
			Edited.PrimaryEvolutionInstance = FGuid();
			Edited.EvolutionSpells.Reset();
			Edited.PrimarySlotType = EPrimarySlotType::None;
		});
		return true;
	}

	bool FillsFirstEntry(ELoadoutV2DraftKind Kind, ECharacterClass Class)
	{
		return Kind != ELoadoutV2DraftKind::Adapter || Class == ECharacterClass::Caster;
	}

	FText KeepFirstEntry()
	{
		return LOCTEXT("RefuseReplaceFirst", "The first entry keeps a weapon: it can't become this.");
	}
}

ELoadoutV2DraftKind WoRLoadoutV2::GetDraftKind(ELoadoutV2EntryKind Kind)
{
	return Kind == ELoadoutV2EntryKind::Adapter ? ELoadoutV2DraftKind::Adapter : Kind == ELoadoutV2EntryKind::Evolution ? ELoadoutV2DraftKind::Evolution : ELoadoutV2DraftKind::Weapon;
}

TArray<FLoadoutV2KindChoice> WoRLoadoutV2::BuildEditKinds(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry)
{
	using namespace LoadoutV2Build;
	FCombatLoadout Without = Loadout;
	FText OutRefusal;
	const bool bOut = LoadoutV2Replace::TakeOut(Without, Class, Entry, OutRefusal);
	TArray<FLoadoutV2KindChoice> Kinds = BuildAddKinds(bOut ? Without : Loadout, Class);
	const ELoadoutV2DraftKind Own = GetDraftKind(Entry.Kind);
	for (FLoadoutV2KindChoice &Kind : Kinds)
	{
		if (Kind.Kind == Own)
		{
			Kind.Refusal = FText::GetEmpty();
		}
		else if (!bOut)
		{
			Kind.Refusal = OutRefusal;
		}
		else if (Kind.Refusal.IsEmpty() && PrimaryIsFree(Without) && !LoadoutV2Replace::FillsFirstEntry(Kind.Kind, Class))
		{
			Kind.Refusal = LoadoutV2Replace::KeepFirstEntry();
		}
	}
	return Kinds;
}

TArray<FLoadoutV2PieceChoice> WoRLoadoutV2::BuildAdapterChoices(const FCombatLoadout &Loadout, ECharacterClass Class, const TArray<FRingInventoryEntry> &OwnedAdapters)
{
	using namespace LoadoutV2Build;
	TArray<FLoadoutV2PieceChoice> Choices;
	for (const FRingInventoryEntry &Owned : OwnedAdapters)
	{
		if (!Owned.Ring || HoldsPiece(Loadout, Owned.PersistentID))
		{
			continue;
		}
		FLoadoutV2PieceChoice &Choice = Choices.AddDefaulted_GetRef();
		Choice.Kind = ELoadoutV2DraftKind::Adapter;
		Choice.Adapter = Owned;
		Choice.Name = WoRGameNames::GetAdapterName(Owned.Ring, Owned.AttachedItem);
		Choice.Line = WoRGameNames::GetAdapterFormName(Owned.Ring->Form);
		FLoadoutV2Draft Draft;
		Draft.Kind = ELoadoutV2DraftKind::Adapter;
		Draft.Adapter = Owned;
		Draft.Socket1 = Owned.AttachedItem;
		Draft.Socket2 = Owned.StoneSocket;
		Choice.Refusal = CheckDraft(Loadout, Class, Draft, Choice.CellsAfter);
	}
	return Choices;
}

TArray<FLoadoutV2PieceChoice> WoRLoadoutV2::BuildEvolutionChoices(const FCombatLoadout &Loadout, ECharacterClass Class, const TArray<FEvolutionInventoryEntry> &Evolutions,
																   const TSet<FGuid> &InUse)
{
	using namespace LoadoutV2Build;
	TArray<FLoadoutV2PieceChoice> Choices;
	for (const FEvolutionInventoryEntry &Owned : Evolutions)
	{
		if (!Owned.Item || !Owned.InstanceID.IsValid())
		{
			continue;
		}
		FLoadoutV2PieceChoice &Choice = Choices.AddDefaulted_GetRef();
		Choice.Kind = ELoadoutV2DraftKind::Evolution;
		Choice.Evolution = Owned;
		Choice.Name = FText::FromString(Owned.Item->ItemName);
		const FRuntimeAttachedItem Attachment = EvolutionAttachment(Owned);
		const ESpellElement Element = Attachment.GetElement();
		Choice.Line = FText::Format(LOCTEXT("EvolutionChoiceLine", "{0} · Uses {1} cells"),
									Element == ESpellElement::None ? WoRGameNames::GetTierLetter(Owned.Tier) : WoRGameNames::GetElementName(Element),
									FText::AsNumber(LoadoutConstants::EVOLUTION_PRIMARY_SLOT_COST));
		if (InUse.Contains(Owned.InstanceID))
		{
			Choice.CellsAfter = CellsUsed(Loadout, Class);
			Choice.Refusal = LOCTEXT("RefuseEvolutionInUse", "It's in use: in a loadout or on other gear.");
			continue;
		}
		FLoadoutV2Draft Draft;
		Draft.Kind = ELoadoutV2DraftKind::Evolution;
		Draft.Socket1 = Attachment;
		Draft.EvolutionInstance = Owned.InstanceID;
		Choice.Refusal = CheckDraft(Loadout, Class, Draft, Choice.CellsAfter);
	}
	return Choices;
}

FRuntimeAttachedItem WoRLoadoutV2::MakeEvolutionAttachment(const FEvolutionInventoryEntry &Owned)
{
	FRuntimeAttachedItem Item;
	Item.Kind = EAttachedItemKind::Evolution;
	Item.Evolution.Item = Owned.Item;
	Item.Evolution.Tier = Owned.Tier;
	Item.Evolution.InstanceID = Owned.InstanceID;
	Item.Evolution.CurrentDurability = Owned.CurrentDurability;
	Item.Evolution.GeneratedStatBonus = Owned.GeneratedStatBonus;
	Item.Evolution.GeneratedResistance = Owned.GeneratedResistance;
	return Item;
}

FLoadoutV2Draft WoRLoadoutV2::DraftFromEntry(const FCombatLoadout &Loadout, const FLoadoutV2Entry &Entry)
{
	using namespace LoadoutV2Build;
	FLoadoutV2Draft Draft;
	switch (Entry.Kind)
	{
	case ELoadoutV2EntryKind::Evolution:
		Draft.Kind = ELoadoutV2DraftKind::Evolution;
		Draft.Socket1.Kind = EAttachedItemKind::Evolution;
		Draft.Socket1.Evolution = Loadout.PrimaryEvolution;
		Draft.EvolutionInstance = Loadout.PrimaryEvolutionInstance;
		break;
	case ELoadoutV2EntryKind::Adapter:
		Draft.Kind = ELoadoutV2DraftKind::Adapter;
		if (const FRingLoadoutEntry *Ring = FindAdapter(Loadout, Entry))
		{
			Draft.Adapter = Ring->RingEntry;
			Draft.Socket1 = Ring->RingEntry.AttachedItem;
			Draft.Socket2 = Ring->RingEntry.StoneSocket;
		}
		break;
	case ELoadoutV2EntryKind::Weapon:
	default:
		Draft.Kind = ELoadoutV2DraftKind::Weapon;
		if (const FWeaponLoadoutEntry *Set = FindWeaponSet(Loadout, Entry))
		{
			Draft.MainHand = Set->WeaponEntry;
			Draft.OffHand = Set->OffHandEntry;
			Draft.Socket1 = Set->WeaponEntry.AttachedItem;
			Draft.Socket2 = Set->WeaponEntry.StoneSocket;
		}
		break;
	}
	return Draft;
}

bool WoRLoadoutV2::ReplaceEntry(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry, const FLoadoutV2Draft &Draft, FText &OutRefusal)
{
	using namespace LoadoutV2Build;
	OutRefusal = FText::GetEmpty();
	if (Draft.Kind != GetDraftKind(Entry.Kind))
	{
		// D-230
		FCombatLoadout After = Loadout;
		if (!LoadoutV2Replace::TakeOut(After, Class, Entry, OutRefusal) || !ApplyDraft(After, Class, Draft, OutRefusal))
		{
			return false;
		}
		if (PrimaryIsFree(After))
		{
			OutRefusal = LoadoutV2Replace::KeepFirstEntry();
			return false;
		}
		Loadout = MoveTemp(After);
		return true;
	}
	const FText WrongPlace = LOCTEXT("RefuseWrongPlace", "It can't go in this place.");
	switch (Entry.Kind)
	{
	case ELoadoutV2EntryKind::Weapon:
	{
		const FWeaponLoadoutEntry *Current = FindWeaponSet(Loadout, Entry);
		if (Draft.Kind != ELoadoutV2DraftKind::Weapon || !Current || !Current->IsValid() || PlaceOf(Entry) == INDEX_NONE)
		{
			OutRefusal = WrongPlace;
			return false;
		}
		if (!Draft.MainHand.IsValid())
		{
			OutRefusal = LOCTEXT("RefuseNoMainHand", "Pick a main hand.");
			return false;
		}
		FWeaponLoadoutEntry Set = *Current;
		const bool bSamePiece = Set.WeaponEntry.PersistentID == Draft.MainHand.PersistentID;
		Set.WeaponEntry = Draft.MainHand;
		Set.WeaponEntry.AttachedItem = Draft.Socket1;  // D-210
		Set.WeaponEntry.StoneSocket = Draft.Socket2;
		Set.OffHandEntry = Draft.OffHand;
		if (!bSamePiece)
		{
			Set.InitializeFromWeapon();
		}
		PutPiece(Loadout, Class, PlaceOf(Entry), FLoadoutSlot::FromWeaponLoadoutEntry(Set));
		return true;
	}
	case ELoadoutV2EntryKind::Adapter:
	{
		const FRingLoadoutEntry *Current = FindAdapter(Loadout, Entry);
		if (Draft.Kind != ELoadoutV2DraftKind::Adapter || !Current || !Current->IsValid() || !Draft.Adapter.IsValid() || PlaceOf(Entry) == INDEX_NONE)
		{
			OutRefusal = WrongPlace;
			return false;
		}
		FRingLoadoutEntry Ring = *Current;
		const bool bSamePiece = Ring.RingEntry.PersistentID == Draft.Adapter.PersistentID;
		Ring.RingEntry = Draft.Adapter;
		Ring.RingEntry.AttachedItem = Draft.Socket1;
		Ring.RingEntry.StoneSocket = Draft.Socket2;
		if (!bSamePiece)
		{
			Ring.InitializeFromRing();
		}
		PutPiece(Loadout, Class, PlaceOf(Entry), FLoadoutSlot::FromRingLoadoutEntry(Ring));
		return true;
	}
	case ELoadoutV2EntryKind::Evolution:
	default:
		if (Draft.Kind != ELoadoutV2DraftKind::Evolution || !Loadout.IsEvolutionLoadout() || !Draft.Socket1.IsEvolution() || !Draft.Socket1.Evolution.Item)
		{
			OutRefusal = WrongPlace;
			return false;
		}
		if (Loadout.PrimaryEvolutionInstance != Draft.EvolutionInstance)
		{
			Loadout.EvolutionSpells.Reset();
		}
		Loadout.PrimaryEvolution = Draft.Socket1.Evolution;
		Loadout.PrimaryEvolutionInstance = Draft.EvolutionInstance;
		return true;
	}
}

FText WoRLoadoutV2::CheckEntryEdit(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry, const FLoadoutV2Draft &Draft,
								   int32 &OutCellsAfter)
{
	using namespace LoadoutV2Build;
	OutCellsAfter = CellsUsed(Loadout, Class);
	const FText PieceRefusal = CheckDraftPieces(Class, Draft);
	if (!PieceRefusal.IsEmpty())
	{
		return PieceRefusal;
	}
	FCombatLoadout After = Loadout;
	FText Refusal;
	if (!ReplaceEntry(After, Class, Entry, Draft, Refusal))
	{
		return Refusal;
	}
	return CheckCells(After, Class, OutCellsAfter);
}

bool WoRLoadoutV2::RemoveEntry(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry, FText &OutRefusal)
{
	return WoRLoadoutScreen::TakeOffGear(Loadout, Class, LoadoutV2Build::ScreenRowOf(Loadout, Entry), OutRefusal);
}

int32 WoRLoadoutV2::RemoveAllGear(FCombatLoadout &Loadout, ECharacterClass Class)
{
	int32 Removed = 0;
	Loadout.EditSlots(Class, [&Removed](FCombatLoadout &Edited)
	{
		if (Edited.SecondaryWeapon.IsValid())
		{
			Edited.ClearSlotAt(WornGearLayout::SECONDARY_INDEX);
			Edited.SecondaryWeapon.Clear();
			Edited.SecondarySlotType = ESecondarySlotType::None;
			++Removed;
		}
		Edited.bShowPrimary = true;
		Removed += Edited.Slots.RemoveAll([](const FLoadoutSlot &Slot) { return Slot.Place >= WornGearLayout::FIRST_ADAPTER_INDEX; });
	});
	return Removed;  // D-116
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV2::BuildEntryDetails(const FCombatLoadout &Loadout, const FLoadoutV2Entry &Entry, bool bSimple)
{
	using namespace LoadoutV2Build;
	TArray<FLoadoutV2DetailLine> Lines;
	if (const FWeaponLoadoutEntry *Set = FindWeaponSet(Loadout, Entry))
	{
		AddWeaponSet(Lines, *Set, bSimple);
	}
	else if (const FRingLoadoutEntry *Ring = FindAdapter(Loadout, Entry))
	{
		AddAdapter(Lines, Ring->RingEntry, bSimple);
	}
	else if (Entry.Kind == ELoadoutV2EntryKind::Evolution && Loadout.IsEvolutionLoadout())
	{
		const UEvolutionItemData *Evolution = Loadout.PrimaryEvolution.Item;
		AddLine(Lines, ELoadoutV2DetailKind::Piece, Evolution ? FText::FromString(Evolution->ItemName) : LOCTEXT("EvolutionMissing", "Evolution (missing)"),
				WoRGameNames::GetTierLetter(Loadout.PrimaryEvolution.Tier));
		AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("DetailCrystal", "Crystal"), GetEvolutionCrystalLine(Evolution, Loadout.PrimaryEvolution.Tier));
		FRuntimeAttachedItem AsItem;
		AsItem.Kind = EAttachedItemKind::Evolution;
		AsItem.Evolution = Loadout.PrimaryEvolution;
		const ESpellElement Element = AsItem.GetElement();
		AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("DetailElement", "Element"), Element == ESpellElement::None ? FText::GetEmpty() : WoRGameNames::GetElementName(Element));
		AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("DetailCells", "Cells"), FText::AsNumber(LoadoutConstants::EVOLUTION_PRIMARY_SLOT_COST));
		TArray<FText> Spells;
		for (const USpellData *Spell : Loadout.EvolutionSpells)
		{
			if (Spell)
			{
				Spells.Add(FText::FromString(Spell->Name));
			}
		}
		AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("DetailSpells", "Spells"), FText::Join(LOCTEXT("NameSeparator", ", "), Spells));
		// TODO: B-476d: the evolution's passives as the ET-50 tree (its effects live per infusion on UEvolutionItemData).
	}
	return Lines;
}

FLoadoutV2Icon WoRLoadoutV2::MakeSocketIcon(const FRuntimeAttachedItem &Item)
{
	FLoadoutV2Icon Icon;
	if (Item.IsEmpty())
	{
		Icon.Kind = ELoadoutV2IconKind::EmptySocket;
		Icon.Name = LOCTEXT("IconEmptySocket", "Empty socket");
		return Icon;
	}
	Icon.Name = LoadoutV2Build::AttachmentName(Item);
	if (Item.IsAugmentStone())
	{
		Icon.Kind = ELoadoutV2IconKind::Stone;
		return Icon;
	}
	Icon.Kind = ELoadoutV2IconKind::Element;
	Icon.Element = Item.GetElement();
	return Icon;
}

FLoadoutV2Icon WoRLoadoutV2::MakeAdapterIcon(const FRingInventoryEntry &Adapter)
{
	const FRuntimeAttachedItem &Socket = Adapter.AttachedItem;
	const ESpellElement Element = Socket.IsEmpty() || Socket.IsAugmentStone() ? ESpellElement::None : Socket.GetElement();
	return WoRIcons::MakeAdapterIcon(Element, WoRGameNames::GetAdapterName(Adapter.Ring, Socket));
}

FText WoRLoadoutV2::GetAttachmentName(const FRuntimeAttachedItem &Item)
{
	return LoadoutV2Build::AttachmentName(Item);
}

bool WoRLoadoutV2::GetAttachmentTier(const FRuntimeAttachedItem &Item, EItemTier &OutTier)
{
	if (Item.IsEmpty())
	{
		return false;
	}
	OutTier = Item.IsEvolution() ? Item.Evolution.Tier : StatStone::AsRowId(Item.Crystal.Id).Tier;
	return true;
}

FText WoRLoadoutV2::GetEvolutionCrystalLine(const UEvolutionItemData *Evolution, EItemTier Tier)
{
	if (!Evolution)
	{
		return FText::GetEmpty();
	}
	return FText::Format(LOCTEXT("EvolutionCrystalLine", "{0} ({1}) · {2}"), WoRGameNames::GetCrystalTypeName(Evolution->CrystalType), WoRGameNames::GetTierLetter(Tier),
						 WoRGameNames::GetElementName(Evolution->GetAssociatedElement()));
}

FText WoRLoadoutV2::GetEvolutionTypeLine(const UEvolutionItemData *Evolution, EItemTier Tier)
{
	const FText Kind = LOCTEXT("EvolutionTypeWord", "Evolution");
	if (!Evolution)
	{
		return Kind;
	}
	return FText::Format(LOCTEXT("EvolutionTypeLine", "{0} · {1} ({2})"), Kind, WoRGameNames::GetCrystalTypeName(Evolution->CrystalType), WoRGameNames::GetTierLetter(Tier));
}

void WoRLoadoutV2::AddFightItems(FLoadoutV2WeaponsPage &Page, const TArray<FCrystalId> &FightItems, const TMap<FCrystalId, int32> &Stacks, int32 SlotCount)
{
	Page.ItemSlots = SlotCount;
	for (const FCrystalId &Id : FightItems)
	{
		FLoadoutV2ItemRow &Row = Page.Items.AddDefaulted_GetRef();
		const bool bStone = CrystalTypeHelpers::IsAugmentStoneType(Id.Type);
		Row.Piece.Kind = bStone ? EAttachedItemKind::AugmentStone : EAttachedItemKind::Crystal;
		Row.Piece.Crystal.Id = StatStone::Normalize(Id);
		Row.Count = Stacks.FindRef(Id);
		Row.PlainName = WoRGameNames::GetCrystalTypeName(StatStone::AsRowId(Row.Piece.Crystal.Id).Type);
		Row.Name = GetStackedName(Row.PlainName, Row.Count);
		Row.Icon = MakeSocketIcon(Row.Piece);
		Row.bHasTier = !CrystalTypeHelpers::IsPotionType(Id.Type) && GetAttachmentTier(Row.Piece, Row.Tier);
	}
}

TArray<FLoadoutV2ListRow> WoRLoadoutV2::BuildListRows(const FLoadoutV2WeaponsPage &Page, bool bGearOpen, bool bItemsOpen, bool bApparelOpen)
{
	TArray<FLoadoutV2ListRow> Rows;
	Rows.Add({ELoadoutV2ListRowKind::GearHeader});
	if (bGearOpen)
	{
		if (Page.bHasInnate)
		{
			Rows.Add({ELoadoutV2ListRowKind::Innate});
		}
		for (int32 Index = 0; Index < Page.Entries.Num(); ++Index)
		{
			Rows.Add({ELoadoutV2ListRowKind::Entry, Index});
		}
		if (Page.bCanAdd)
		{
			Rows.Add({ELoadoutV2ListRowKind::AddFrame});
		}
	}
	Rows.Add({ELoadoutV2ListRowKind::ApparelHeader});
	if (bApparelOpen)
	{
		for (int32 Place = 0; Place < Page.ApparelWorn; ++Place)
		{
			Rows.Add({ELoadoutV2ListRowKind::Apparel, Place});
		}
		if (Page.ApparelWorn < Page.ApparelPlaces)
		{
			Rows.Add({ELoadoutV2ListRowKind::AddApparel, Page.ApparelWorn});
		}
	}
	Rows.Add({ELoadoutV2ListRowKind::ItemsHeader});
	if (bItemsOpen)
	{
		for (int32 Index = 0; Index < Page.Items.Num(); ++Index)
		{
			Rows.Add({ELoadoutV2ListRowKind::Item, Index});
		}
	}
	return Rows;
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV2::BuildInnateDetails(ESpellElement Element)
{
	using namespace LoadoutV2Build;
	TArray<FLoadoutV2DetailLine> Lines;
	const FText ElementName = WoRGameNames::GetElementName(Element);
	if (FLoadoutV2DetailLine *Piece = AddLine(Lines, ELoadoutV2DetailKind::Piece, ElementName, FText::GetEmpty()))
	{
		Piece->Icon.Kind = ELoadoutV2IconKind::Element;
		Piece->Icon.Element = Element;
		Piece->Icon.Name = ElementName;
		Piece->TypeName = LOCTEXT("InnateTypeName", "Innate element");
	}
	AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("InnateGenericSpells", "Generic spells cast as"), ElementName);
	Lines.Add(MakeNoteLine(LOCTEXT("InnateFixedNote", "A Refractor's own element: fixed, it never comes off.")));
	return Lines;
}

FText WoRLoadoutV2::GetSectionLine(const FLoadoutV2WeaponsPage &Page, ELoadoutV2ListRowKind Header)
{
	switch (Header)
	{
	case ELoadoutV2ListRowKind::GearHeader:
		return FText::Format(LOCTEXT("GearSectionCount", "{0}/{1}"), FText::AsNumber(Page.CellsUsed), FText::AsNumber(Page.CellsBudget));
	case ELoadoutV2ListRowKind::ApparelHeader:
		return FText::Format(LOCTEXT("ApparelSectionCount", "{0}/{1}"), FText::AsNumber(Page.ApparelWorn), FText::AsNumber(Page.ApparelPlaces));
	default:
		return FText::Format(LOCTEXT("ItemsSectionLine", "{0}/{1} slots"), FText::AsNumber(Page.Items.Num()), FText::AsNumber(Page.ItemSlots));
	}
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV2::BuildWeaponDetails(const FWeaponInventoryEntry &Weapon, bool bSimple)
{
	TArray<FLoadoutV2DetailLine> Lines;
	if (Weapon.Weapon)
	{
		FWeaponLoadoutEntry Alone;
		Alone.WeaponEntry = Weapon;
		LoadoutV2Build::AddWeaponSet(Lines, Alone, bSimple);
	}
	return Lines;
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV2::BuildWeaponPickDetails(const FWeaponInventoryEntry &Weapon, bool bSimple)
{
	TArray<FLoadoutV2DetailLine> Lines;
	if (!Weapon.Weapon)
	{
		return Lines;
	}
	LoadoutV2Build::AddWeaponPiece(Lines, Weapon, bSimple);
	TArray<FText> Held;
	for (const FRuntimeAttachedItem *Socket : {&Weapon.AttachedItem, &Weapon.StoneSocket})
	{
		EItemTier Tier = EItemTier::F_Tier;
		if (!Socket->IsEmpty() && GetAttachmentTier(*Socket, Tier))
		{
			Held.Add(FText::Format(LOCTEXT("PickSocketHeld", "{0} ({1})"), LoadoutV2Build::AttachmentName(*Socket), WoRGameNames::GetTierLetter(Tier)));
		}
	}
	if (!Held.IsEmpty())
	{
		Lines.Add(MakeNoteLine(FText::Format(LOCTEXT("PickInItsSockets", "In its sockets: {0}"), FText::Join(LOCTEXT("PickSocketJoin", ", "), Held))));
	}
	return Lines;
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV2::BuildAdapterDetails(const FRingInventoryEntry &Adapter, bool bSimple)
{
	TArray<FLoadoutV2DetailLine> Lines;
	if (Adapter.Ring)
	{
		LoadoutV2Build::AddAdapter(Lines, Adapter, bSimple);
	}
	return Lines;
}

FLoadoutV2DetailLine WoRLoadoutV2::MakeNoteLine(const FText &Text)
{
	FLoadoutV2DetailLine Line;
	Line.Kind = ELoadoutV2DetailKind::Effect;
	Line.Value = Text;
	return Line;
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV2::BuildSocketDetails(const FRuntimeAttachedItem &Item, bool bFirstSocket, bool bSimple)
{
	if (!Item.IsEmpty())
	{
		return BuildAttachmentDetails(Item, bSimple);
	}
	return {MakeNoteLine(bFirstSocket ? LOCTEXT("SocketOneTakes", "Empty. Takes a crystal, an evolution or a stone.")
									  : LOCTEXT("SocketTwoTakes", "Empty. Takes a stone."))};
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV2::BuildOffHandDetails(const FWeaponInventoryEntry &OffHand, bool bSimple)
{
	if (OffHand.IsValid())
	{
		return BuildWeaponDetails(OffHand, bSimple);
	}
	return {MakeNoteLine(LOCTEXT("OffHandTakes", "Empty: the weapon alone. A second weapon of the same type that can be dual wielded goes here."))};
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV2::BuildAttachmentDetails(const FRuntimeAttachedItem &Item, bool bSimple)
{
	using namespace LoadoutV2Build;
	TArray<FLoadoutV2DetailLine> Lines;
	if (Item.IsEmpty())
	{
		return Lines;
	}
	EItemTier Tier = EItemTier::F_Tier;
	GetAttachmentTier(Item, Tier);
	if (FLoadoutV2DetailLine *Piece = AddLine(Lines, ELoadoutV2DetailKind::Piece, AttachmentName(Item), WoRGameNames::GetTierLetter(Tier)))
	{
		SetTier(Piece, Tier);
		Piece->Icon = MakeSocketIcon(Item);
		constexpr int32 FILLED_SOCKET = 1;
		Piece->TypeName = SocketWord(Item, FILLED_SOCKET);
	}
	if (Item.IsEvolution())
	{
		AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("DetailCrystal", "Crystal"), GetEvolutionCrystalLine(Item.Evolution.Item, Item.Evolution.Tier));
	}
	const ESpellElement Element = Item.GetElement();
	AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("DetailElement", "Element"), Element == ESpellElement::None ? FText::GetEmpty() : WoRGameNames::GetElementName(Element));
	if (!bSimple)
	{
		const int32 Cells = Item.IsEvolution()		? LoadoutConstants::LOADOUT_EVOLUTION_COST
							: Item.IsAugmentStone() ? LoadoutConstants::LOADOUT_STONE_COST
													: LoadoutConstants::LOADOUT_CRYSTAL_COST;
		AddLine(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("DetailCells", "Cells"), FText::AsNumber(Cells));
	}
	// TODO: B-476d: a crystal's and a stone's effect text, and an evolution's passives (no text helper yet).
	return Lines;
}

FString WoRLoadoutV2::GetDetailsString(const TArray<FLoadoutV2DetailLine> &Lines)
{
	FString Out;
	for (const FLoadoutV2DetailLine &Line : Lines)
	{
		Out += FString::Printf(TEXT("\n  %s%s%s%s%s"), *FString::ChrN(Line.Depth * LoadoutV2Build::DEBUG_INDENT_SPACES, TEXT(' ')), *Line.Label.ToString(),
							   Line.Label.IsEmpty() || Line.Value.IsEmpty() ? TEXT("") : TEXT(": "), *Line.Value.ToString(),
							   Line.TypeName.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" [%s]"), *Line.TypeName.ToString()));
	}
	return Out;
}

FString WoRLoadoutV2::GetWeaponsPageString(const FLoadoutV2WeaponsPage &Page)
{
	FString Out = FString::Printf(TEXT("%s; Add equipment %s%s"), *Page.CellsLine.ToString(), *Page.AddFrameLine.ToString(), Page.bCanAdd ? TEXT("") : TEXT(" (full)"));
	for (const FLoadoutV2Entry &Entry : Page.Entries)
	{
		Out += FString::Printf(TEXT("\n  %s%s, %d socket(s), %d skill slot(s)"), *Entry.Name.ToString(), Entry.bActive ? TEXT(" [ACTIVE]") : TEXT(""),
							   Entry.Sockets.Num(), Entry.SkillSlots);
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE

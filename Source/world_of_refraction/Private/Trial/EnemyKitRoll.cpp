
#include "Trial/EnemyKitRoll.h"

#include "Character/CharacterData.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/GearSockets.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Loadout/LoadoutRules.h"
#include "Loadout/WeaponSetRules.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/ElementHelpers.h"
#include "Skills/Definitions/SpellData.h"
#include "Combat/Encounter/EncounterComponent.h"
#include "Combat/Encounter/EncounterData.h"
#include "Combat/Encounter/EnemyZone.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Trial/PrebuiltFindData.h"
#include "Trial/TrialData.h"
#include "Trial/TrialLoot.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRLog.h"

namespace
{
	bool AsPiece(UObject *Item, FRolledKitPiece &Out)
	{
		if (const UPrebuiltFindData *Find = Cast<UPrebuiltFindData>(Item))
		{
			if (!AsPiece(Find->Piece, Out))
			{
				return false;
			}
			Out.Crystal = Find->Crystal;  // D-231
			return true;
		}
		if (Cast<UWeaponData>(Item) || Cast<URingData>(Item))
		{
			Out.Piece = Cast<UEquipmentDataBase>(Item);
			return true;
		}
		return false;
	}

	bool IsWeapon(const FRolledKitPiece &Piece) { return Cast<UWeaponData>(Piece.Piece) != nullptr; }

	int32 CountWeapons(const FRolledEnemyKit &Kit)
	{
		return Kit.Pieces.FilterByPredicate([](const FRolledKitPiece &Piece) { return IsWeapon(Piece); }).Num();
	}

	bool HasRoom(int32 Count, int32 Limit) { return Limit == LoadoutClassTable::NO_LIMIT || Count < Limit; }

	EItemTier RollTier(const FTrialTierRange &Range, FRandomStream &Roll)
	{
		return static_cast<EItemTier>(Roll.RandRange(static_cast<int32>(Range.Min), static_cast<int32>(Range.Max)));
	}

	void RollCrystal(FRolledKitPiece &Piece, const FEnemyKit &Limits, const FEnemyKitRollInput &Input, const FTrialTierRange &Range, FRandomStream &Roll)
	{
		if (IsWeapon(Piece) || Piece.Crystal.Type != ECrystalType::None)
		{
			return;
		}
		const ECrystalType Accepted = Piece.Piece->AcceptedCrystalType;
		Piece.Crystal = TrialPool::PickCrystal(Input.TrialElement, Range, Roll, [&Limits, Accepted](ECrystalType Type)
		{
			return GearSockets::AcceptsCrystal(Accepted, Type) && EnemyKitRules::AllowsElement(Limits, CrystalTypeHelpers::GetElement(Type));
		});
	}

	FWeaponLoadoutEntry AsWeaponEntry(const FRolledKitPiece &Piece, const FRolledKitPiece *OffHand = nullptr)
	{
		FWeaponLoadoutEntry Entry;
		Entry.WeaponEntry = FWeaponInventoryEntry::CreateFromWeapon(Cast<UWeaponData>(Piece.Piece));
		Entry.WeaponEntry.Tier = Piece.Tier;
		Entry.WeaponEntry.AttachedItem = EnemyKitRoll::MakeSocket(Piece);
		if (OffHand)
		{
			Entry.OffHandEntry = AsWeaponEntry(*OffHand).WeaponEntry;
		}
		return Entry;
	}

	FRingLoadoutEntry AsRingEntry(const FRolledKitPiece &Piece)
	{
		FRingLoadoutEntry Entry;
		Entry.RingEntry = FRingInventoryEntry::CreateFromRing(Cast<URingData>(Piece.Piece));
		Entry.RingEntry.Tier = Piece.Tier;
		Entry.RingEntry.AttachedItem = EnemyKitRoll::MakeSocket(Piece);
		return Entry;
	}

	/** OffHand: the piece held with it as a pair, whose set (slots, wield mode) decides. */
	bool CanHold(const FRolledKitPiece &Piece, const FRolledKitPiece *OffHand, const USkillDataBase &Skill)
	{
		if (const UAbilityData *Ability = Cast<UAbilityData>(&Skill))
		{
			const UWeaponData *Weapon = Cast<UWeaponData>(Piece.Piece);
			if (!Weapon || Ability->IsAttack() || Ability->RequiredWeaponType != Weapon->WeaponType)
			{
				return false;
			}
			const FWeaponLoadoutEntry Entry = AsWeaponEntry(Piece, OffHand);
			return Ability->AllowsWieldMode(WeaponSetRules::GetSetWieldMode(Entry)) && Entry.CanHoldSkill(Piece.Abilities.Num(), Ability);
		}
		const USpellData *Spell = Cast<USpellData>(&Skill);
		return Spell && !IsWeapon(Piece) && Piece.Crystal.Type != ECrystalType::None &&
			   ElementHelpers::SpellElementMatchesHost(Spell->Element, CrystalTypeHelpers::GetElement(Piece.Crystal.Type));
	}

	/** S-119: a worn ring's crystal tier rolls from the zone, so an F crystal (1 slot) could hold none of the always-has spells
	 *  past the first (the Ember's FireBall never fit). Raise it to the lowest tier whose slots hold the always-has spells this
	 *  ring is the first to carry, within the per-piece limit; logged. */
	void RaiseCrystalToHoldAlwaysHas(FRolledKitPiece &Piece, const FEnemyKit &Limits, TArray<const USkillDataBase *> &Counted, const UCharacterData &Template)
	{
		if (Piece.Crystal.Type == ECrystalType::None)
		{
			return;
		}
		TArray<const USkillDataBase *> Carried;
		for (const USkillDataBase *Skill : Limits.Skills)
		{
			if (Skill && !Counted.Contains(Skill) && CanHold(Piece, nullptr, *Skill))
			{
				Carried.Add(Skill);
			}
		}
		const int32 Needed = EnemyKitRules::GetMostSkillsOnPiece(Limits, Carried.Num());
		const EItemTier Rolled = Piece.Crystal.Tier;
		while (EnemyKitRoll::GetPieceSlots(Piece) < Needed && Piece.Crystal.Tier < EItemTier::S_Tier)
		{
			Piece.Crystal.Tier = static_cast<EItemTier>(static_cast<uint8>(Piece.Crystal.Tier) + 1);
		}
		// only those this ring holds (in Place's order: always-has first, as listed); the rest spill to the next worn ring
		Counted.Append(TConstArrayView<const USkillDataBase *>(Carried).Left(FMath::Min(Needed, EnemyKitRoll::GetPieceSlots(Piece))));
		UE_CLOG(Piece.Crystal.Tier != Rolled, LogWoRLoadout, Log, TEXT("[EnemyKitRoll] %s: %s's crystal raised from %s to %s to hold its %d always-has spell(s)"),
				*Template.GetName(), *GetNameSafe(Piece.Piece), *ItemIdentity::GetTierLetter(Rolled), *ItemIdentity::GetTierLetter(Piece.Crystal.Tier), Needed);
	}

	FString GetPieceString(const FRolledKitPiece &Piece)
	{
		FString Line = FString::Printf(TEXT("%s %s"), *GetNameSafe(Piece.Piece), *ItemIdentity::GetTierLetter(Piece.Tier));
		if (Piece.Crystal.Type != ECrystalType::None)
		{
			Line += FString::Printf(TEXT(" [%s]"), *ItemIdentity::GetDisplayName(Piece.Crystal));
		}
		if (Piece.bAlwaysHas)
		{
			Line += TEXT(" (always)");
		}
		TArray<FString> Picks;
		for (const UAbilityData *Ability : Piece.Abilities)
		{
			Picks.Add(GetNameSafe(Ability));
		}
		for (const USpellData *Spell : Piece.Spells)
		{
			Picks.Add(GetNameSafe(Spell));
		}
		return FString::Printf(TEXT("%s: %s"), *Line, Picks.IsEmpty() ? TEXT("no skills") : *FString::Join(Picks, TEXT(", ")));
	}
}

FString EnemyKitRoll::MakeEncounterKey(TArray<FName> EncounterIds)
{
	EncounterIds.Sort(FNameLexicalLess());
	TArray<FString> Names;
	for (const FName &Id : EncounterIds)
	{
		Names.Add(Id.ToString());
	}
	return FString::Join(Names, TEXT("|"));
}

int32 EnemyKitRoll::MakeSeed(int32 RunSeed, const FString &EncounterKey, const UCharacterData *Template, int32 Occurrence)
{
	uint32 Hash = HashCombine(GetTypeHash(RunSeed), FCrc::StrCrc32(*EncounterKey));
	Hash = HashCombine(Hash, FCrc::StrCrc32(Template ? *Template->GetPathName() : TEXT("")));
	return static_cast<int32>(HashCombine(Hash, GetTypeHash(Occurrence)));
}

FRolledEnemyKit EnemyKitRoll::Roll(const UCharacterData &Template, const FEnemyKitRollInput &Input)
{
	const FEnemyKit &Limits = Template.EnemyKit;
	const ECharacterClass Class = Template.CharacterClass;
	const FTrialTierRange Range = EnemyKitRules::GetTierRange(Limits, Input.ZoneRange);
	FRandomStream Roll(Input.Seed);
	FRolledEnemyKit Kit;

	for (const FEnemyKitPiece &Given : Limits.Pieces)
	{
		FRolledKitPiece Piece;
		if (!AsPiece(Given.Item, Piece))
		{
			UE_LOG(LogWoRLoadout, Log, TEXT("[EnemyKitRoll] %s: %s is not worn yet (an evolution or apparel; B-568 shortcut)"), *Template.GetName(),
				   *GetNameSafe(Given.Item));
			continue;
		}
		Piece.Tier = Given.Tier;
		Piece.bAlwaysHas = true;
		Kit.Pieces.Add(Piece);
	}

	const int32 MostWeapons = EnemyKitRules::GetMostOfKind(Limits, Class, EEnemyKitKind::Weapon);
	const int32 MostAdapters = EnemyKitRules::GetMostOfKind(Limits, Class, EEnemyKitKind::Adapter);
	const int32 MostGear = EnemyKitRules::GetMostGear(Limits, Class);
	TArray<FRolledKitPiece> Candidates;
	for (UObject *Item : Input.Pool)
	{
		FRolledKitPiece Piece;
		if (!AsPiece(Item, Piece))
		{
			continue;
		}
		const UWeaponData *Weapon = Cast<UWeaponData>(Piece.Piece);
		if (!Weapon || EnemyKitRules::AllowsWeaponType(Limits, Weapon->WeaponType))
		{
			Candidates.Add(Piece);
		}
	}
	const bool bRangeMeets = Range.Min <= Range.Max;  // Q-567
	while (bRangeMeets)
	{
		const int32 Weapons = CountWeapons(Kit);
		const int32 Adapters = Kit.Pieces.Num() - Weapons;
		if (!HasRoom(Kit.Pieces.Num(), MostGear))
		{
			break;
		}
		const TArray<FRolledKitPiece> Fits = Candidates.FilterByPredicate([&](const FRolledKitPiece &Piece)
		{
			return IsWeapon(Piece) ? HasRoom(Weapons, MostWeapons) : HasRoom(Adapters, MostAdapters);
		});
		if (Fits.IsEmpty())
		{
			break;
		}
		FRolledKitPiece Piece = Fits[Roll.RandRange(0, Fits.Num() - 1)];
		Piece.Tier = RollTier(Range, Roll);
		Kit.Pieces.Add(Piece);
	}

	for (FRolledKitPiece &Piece : Kit.Pieces)
	{
		RollCrystal(Piece, Limits, Input, bRangeMeets ? Range : Input.ZoneRange, Roll);
	}

	// S-111b: a pair, held as main + off hand (ApplyRolledKit), has one set's slots (D-211), not each weapon's: its skills roll onto
	// the main hand against that count, always-has first, so wearing it drops none (the Reaver's two Hand Axes lost Whirlwind)
	const int32 OffHand = FindPairedOffHand(Kit, Class);
	const int32 MainHand = OffHand == INDEX_NONE ? INDEX_NONE : Kit.Pieces.IndexOfByPredicate([](const FRolledKitPiece &Piece) { return IsWeapon(Piece); });
	const auto PartnerOf = [&Kit, OffHand, MainHand](int32 Index) { return Index == MainHand ? &Kit.Pieces[OffHand] : nullptr; };
	// S-116: always-has pieces can go past what the class wears, and a piece it doesn't wear holds no skills (they would find no
	// slot). As ApplyRolledKit and the loadout read a kit: weapons take the hands first, up to the class's weapons (D-287); a
	// Refractor wears one piece, so a ring only with no weapon, and only its first (the Ember always has two); a Resonator or
	// Generic reads every ring (D-210).
	const int32 MostWeaponsWorn = LoadoutClassTable::Get(Class).MaxWeapons;
	const bool bWearsOnePiece = Class == ECharacterClass::Caster;
	const bool bWearsAWeapon = CountWeapons(Kit) > 0 && MostWeaponsWorn != 0;
	int32 WeaponsSeen = 0;
	int32 AdaptersSeen = 0;
	TArray<int32> Room;
	TArray<const USkillDataBase *> AlwaysHasCounted;  // S-119: always-has spells a worn ring before this one already holds
	for (int32 i = 0; i < Kit.Pieces.Num(); ++i)
	{
		FRolledKitPiece &Piece = Kit.Pieces[i];
		const bool bWeapon = IsWeapon(Piece);
		const bool bWorn = bWeapon ? HasRoom(WeaponsSeen++, MostWeaponsWorn) : !bWearsOnePiece || (!bWearsAWeapon && AdaptersSeen++ == 0);
		UE_CLOG(!bWorn, LogWoRLoadout, Warning, TEXT("[EnemyKitRoll] %s: %s is past the gear its class wears, so it holds no skills"), *Template.GetName(),
				*GetNameSafe(Piece.Piece));
		if (bWorn && !bWeapon)
		{
			RaiseCrystalToHoldAlwaysHas(Piece, Limits, AlwaysHasCounted, Template);
		}
		const int32 Slots = !bWorn || i == OffHand ? 0 : i == MainHand ? AsWeaponEntry(Piece, PartnerOf(i)).GetSkillSlotCount() : GetPieceSlots(Piece);
		Kit.SlotCount += Slots;
		Room.Add(EnemyKitRules::GetMostSkillsOnPiece(Limits, Slots));
	}
	UE_CLOG(MainHand != INDEX_NONE, LogWoRLoadout, Log, TEXT("[EnemyKitRoll] %s: %s + %s are held as a pair, its skills on %d slots"), *Template.GetName(),
			*GetNameSafe(Kit.Pieces[MainHand].Piece), *GetNameSafe(Kit.Pieces[OffHand].Piece), Room[MainHand]);
	const auto Place = [&Kit, &Room, &PartnerOf](USkillDataBase *Skill)
	{
		for (int32 i = 0; i < Kit.Pieces.Num(); ++i)
		{
			FRolledKitPiece &Piece = Kit.Pieces[i];
			if (Room[i] <= 0 || !CanHold(Piece, PartnerOf(i), *Skill))
			{
				continue;
			}
			--Room[i];
			if (UAbilityData *Ability = Cast<UAbilityData>(Skill))
			{
				Piece.Abilities.Add(Ability);
				Kit.Abilities.Add(Ability);
			}
			else
			{
				Piece.Spells.Add(Cast<USpellData>(Skill));
				Kit.Spells.Add(Cast<USpellData>(Skill));
			}
			return true;
		}
		return false;
	};
	TArray<USkillDataBase *> Placed;
	for (USkillDataBase *Skill : Limits.Skills)
	{
		if (Skill && !Placed.Contains(Skill))
		{
			Placed.Add(Skill);
			UE_CLOG(!Place(Skill), LogWoRLoadout, Warning, TEXT("[EnemyKitRoll] %s: no piece holds its always-has %s"), *Template.GetName(), *Skill->GetName());
		}
	}
	TArray<USkillDataBase *> Usable;
	for (UObject *Item : Input.Pool)
	{
		USkillDataBase *Skill = Cast<USkillDataBase>(Item);
		const USpellData *Spell = Cast<USpellData>(Item);
		if (Skill && !Placed.Contains(Skill) && (Cast<UAbilityData>(Item) || (Spell && EnemyKitRules::AllowsElement(Limits, Spell->Element))))
		{
			Usable.AddUnique(Skill);
		}
	}
	while (!Usable.IsEmpty() && Room.ContainsByPredicate([](int32 Left) { return Left > 0; }))
	{
		USkillDataBase *Skill = Usable[Roll.RandRange(0, Usable.Num() - 1)];
		Usable.RemoveSingle(Skill);
		Place(Skill);
	}
	Kit.MostInnate = EnemyKitRules::GetMostInnate(Template);
	return Kit;
}

FEnemyKitRollInput EnemyKitRoll::MakeInput(const UTrialData *Trial, const FEncounterZoneInfo &Zone)
{
	FEnemyKitRollInput Input;
	const FGameplayTag Pool = TrialPool::GetPoolTag(Trial, Zone);
	if (Pool.IsValid())
	{
		Input.Pool = TrialLoot::GatherPool(Pool);
	}
	Input.TrialElement = Trial ? Trial->Element : ESpellElement::Generic;
	Input.ZoneRange = TrialPool::GetZoneTierRange(Zone.Tier);
	return Input;
}

TArray<FRolledEnemyKit> EnemyKitRoll::RollTeam(TConstArrayView<UCharacterData *> Team, FEnemyKitRollInput Input, int32 RunSeed, const FString &EncounterKey)
{
	TArray<FRolledEnemyKit> Kits;
	Kits.SetNum(Team.Num());
	if (Input.Pool.IsEmpty())
	{
		return Kits;
	}
	TMap<const UCharacterData *, int32> Occurrences;
	for (int32 i = 0; i < Team.Num(); ++i)
	{
		if (Team[i])
		{
			Input.Seed = MakeSeed(RunSeed, EncounterKey, Team[i], Occurrences.FindOrAdd(Team[i])++);
			Kits[i] = Roll(*Team[i], Input);
		}
	}
	return Kits;
}

FRuntimeAttachedItem EnemyKitRoll::MakeSocket(const FRolledKitPiece &Piece)
{
	FRuntimeAttachedItem Socket;
	if (Piece.Crystal.Type != ECrystalType::None)
	{
		Socket.Kind = EAttachedItemKind::Crystal;
		Socket.Crystal = FCrystalAttachment(Piece.Crystal, ItemIdentity::GetMaxDurability(Piece.Crystal));
	}
	return Socket;
}

int32 EnemyKitRoll::GetPieceSlots(const FRolledKitPiece &Piece)
{
	if (IsWeapon(Piece))
	{
		return AsWeaponEntry(Piece).GetSkillSlotCount();
	}
	const FRingLoadoutEntry Ring = AsRingEntry(Piece);
	return Ring.RingEntry.AttachedItem.IsSpellSource() ? Ring.GetSpellSlotCap() : 0;
}

int32 EnemyKitRoll::FindPairedOffHand(const FRolledEnemyKit &Kit, ECharacterClass Class)
{
	constexpr int32 PAIRED_WEAPON_COUNT = 2;
	TArray<int32> WeaponIndices;
	for (int32 i = 0; i < Kit.Pieces.Num(); ++i)
	{
		if (IsWeapon(Kit.Pieces[i]))
		{
			WeaponIndices.Add(i);
		}
	}
	if (Class != ECharacterClass::Generic || WeaponIndices.Num() != PAIRED_WEAPON_COUNT)
	{
		return INDEX_NONE;
	}
	const FWeaponLoadoutEntry Pair = AsWeaponEntry(Kit.Pieces[WeaponIndices[0]], &Kit.Pieces[WeaponIndices[1]]);
	return WeaponSetRules::CheckPair(Pair.WeaponEntry, Pair.OffHandEntry) == WeaponSetRules::EPairRefusal::None ? WeaponIndices[1] : INDEX_NONE;
}

FString EnemyKitRoll::GetRolledKitString(const FRolledEnemyKit &Kit)
{
	TArray<FString> Pieces;
	for (const FRolledKitPiece &Piece : Kit.Pieces)
	{
		Pieces.Add(GetPieceString(Piece));
	}
	return FString::Printf(TEXT("%s | %d slots | innate budget %d"), Pieces.IsEmpty() ? TEXT("no gear") : *FString::Join(Pieces, TEXT("; ")),
						   Kit.SlotCount, Kit.MostInnate);
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GPrintEnemyKitsCommand(
	TEXT("wor.Trial.PrintEnemyKits"),
	TEXT("Every encounter on this map: each enemy's kit for this run, rolled as if that encounter were fought on its own (B-568)"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		const UGameInstance *Game = World ? World->GetGameInstance() : nullptr;
		const UTrialRunSubsystem *Run = Game ? Game->GetSubsystem<UTrialRunSubsystem>() : nullptr;
		if (!Run || !Run->GetActiveTrial())
		{
			UE_LOG(LogWoRLoadout, Log, TEXT("[EnemyKitRoll] no active trial: enemies wear their authored inventories"));
			return;
		}
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			const UEncounterComponent *Encounter = It->FindComponentByClass<UEncounterComponent>();
			const TArray<UCharacterData *> Team = Encounter && Encounter->EncounterData ? Encounter->EncounterData->GetEnemyRoster() : TArray<UCharacterData *>();
			if (Team.IsEmpty())
			{
				continue;
			}
			const FEncounterZoneInfo Zone = AEnemyZone::FindZoneAt(World, It->GetActorLocation());
			const TArray<FRolledEnemyKit> Kits = EnemyKitRoll::RollTeam(Team, EnemyKitRoll::MakeInput(Run->GetActiveTrial(), Zone), Run->GetRunSeed(),
																		EnemyKitRoll::MakeEncounterKey({Encounter->GetEncounterId()}));
			for (int32 i = 0; i < Team.Num(); ++i)
			{
				UE_LOG(LogWoRLoadout, Log, TEXT("[EnemyKitRoll] %s (zone %d) %s: %s"), *It->GetName(), Zone.Tier, *GetNameSafe(Team[i]),
					   Kits[i].HasGear() ? *EnemyKitRoll::GetRolledKitString(Kits[i]) : TEXT("authored inventory (no pool)"));
			}
		}
	}));
#endif

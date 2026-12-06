// D-288

#include "UI/Trial/GateKitModel.h"

#include "Character/CharacterData.h"
#include "Combat/Actions/ActionPipsRules.h"
#include "Combat/Actions/ActionStructs.h"
#include "Combat/Elements/ElementTable.h"
#include "Character/PlayerBuild.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/StatStone.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Hub/VoidMarketSubsystem.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRGateKit"

namespace
{
	enum class EGateKitRow : uint8
	{
		Weapon,
		Skill,
		Ring,
		Spell,
		Item
	};

	int32 GetGearRowCount(ECharacterClass Class)
	{
		switch (Class)
		{
		case ECharacterClass::Generic:
			return 1 + StartKitRules::GENERIC_SKILLS;
		case ECharacterClass::Resonator:
			return StartKitRules::RESONATOR_ADAPTERS;
		default:
			return StartKitRules::REFRACTOR_SPELLS;
		}
	}

	EGateKitRow GetRowKind(ECharacterClass Class, int32 Row, int32 &OutIndex)
	{
		const int32 GearRows = GetGearRowCount(Class);
		if (Row >= GearRows)  // D-297.6: every class brings items
		{
			OutIndex = Row - GearRows;
			return EGateKitRow::Item;
		}
		OutIndex = Row;
		if (Class == ECharacterClass::Generic)
		{
			OutIndex = Row - 1;
			return Row == 0 ? EGateKitRow::Weapon : EGateKitRow::Skill;
		}
		return Class == ECharacterClass::Resonator ? EGateKitRow::Ring : EGateKitRow::Spell;
	}

	/** Q-S6b: steps an item row through the starter items another row doesn't hold, then "none" (which removes a picked row). */
	void StepItem(TArray<FCrystalId> &Items, const TArray<FCrystalId> &Choices, int32 Index, int32 Delta)
	{
		const bool bPicked = Items.IsValidIndex(Index);
		const int32 Count = Choices.Num() + 1;  // the last place is "none"
		const int32 Direction = Delta > 0 ? 1 : -1;
		int32 Place = bPicked ? Choices.IndexOfByKey(Items[Index]) : INDEX_NONE;
		Place = Place != INDEX_NONE ? Place : Choices.Num();
		for (int32 Step = 0; Step < Count; ++Step)
		{
			Place = (Place + Direction + Count) % Count;
			if (Place == Choices.Num())
			{
				if (bPicked)
				{
					Items.RemoveAt(Index);
				}
				return;
			}
			if (!Items.Contains(Choices[Place]))
			{
				if (bPicked)
				{
					Items[Index] = Choices[Place];
				}
				else if (Items.Num() < StartKitRules::STARTER_ITEM_KINDS)
				{
					Items.Add(Choices[Place]);
				}
				return;
			}
		}
	}

	template <typename T>
	T *StepChoice(const TArray<T *> &Choices, const T *Current, int32 Delta, TFunctionRef<bool(const T *)> IsTaken)
	{
		const int32 Count = Choices.Num();
		const int32 Direction = Delta > 0 ? 1 : -1;
		const int32 Start = Choices.IndexOfByKey(Current);
		int32 Index = Start != INDEX_NONE ? Start : (Direction > 0 ? -1 : Count);
		for (int32 Step = 0; Step < Count; ++Step)
		{
			Index = (Index + Direction + Count) % Count;
			if (!IsTaken(Choices[Index]))
			{
				return Choices[Index];
			}
		}
		return const_cast<T *>(Current);
	}

	template <typename T>
	TArray<T *> Raw(const TArray<TObjectPtr<T>> &Assets)
	{
		TArray<T *> Out;
		for (const TObjectPtr<T> &Asset : Assets)
		{
			if (Asset)
			{
				Out.Add(Asset.Get());
			}
		}
		return Out;
	}

	template <typename T>
	void SetAt(TArray<TObjectPtr<T>> &Picks, int32 Index, T *Value)
	{
		if (Picks.Num() <= Index)
		{
			Picks.SetNum(Index + 1);
		}
		Picks[Index] = Value;
	}

	template <typename T>
	T *GetAt(const TArray<TObjectPtr<T>> &Picks, int32 Index)
	{
		return Picks.IsValidIndex(Index) ? Picks[Index].Get() : nullptr;
	}

	FText NameOf(const UEquipmentDataBase *Gear)
	{
		return Gear ? FText::FromString(Gear->GetDisplayName()) : LOCTEXT("None", "(none)");
	}

	FText NameOf(const USkillDataBase *Skill)
	{
		return Skill ? FText::FromString(Skill->Name) : LOCTEXT("None", "(none)");
	}

	void FillSkills(FStartKitPick &Pick, const FClassStarterList &List)
	{
		// S-33f step 3 (D-293.1 point 3): the kept skills the whole set still takes, then its free places filled in list order
		Pick.Skills = UClassDefaultLoadoutData::FitStartSetSkills(Pick);
		for (UAbilityData *Skill : WoRGateKit::GetSkillChoices(List, Pick.Weapon))
		{
			if (!Pick.Skills.Contains(Skill) && UClassDefaultLoadoutData::CanStartSetHoldSkill(Pick, Pick.Skills.Num(), Skill))
			{
				Pick.Skills.Add(Skill);
			}
		}
	}
}

TArray<FGateKitMember> WoRGateKit::GatherMembers(UWorld *World)
{
	TArray<FGateKitMember> Members;
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UPartySessionSubsystem *Session = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	const UParty *Party = Session ? Session->GetLocalParty() : nullptr;
	for (const FPartyMember &Member : Party ? Party->Members : TArray<FPartyMember>())
	{
		const FName Key = UPoolSubsystem::GetCharacterKey(Member);
		if (Member.CharacterData && !Member.bRunOnly && !Key.IsNone())
		{
			Members.Add({Key, WoRPlayerBuild::GetCardName(Member.CharacterData, Member.MemberId, World), Member.CharacterData->CharacterClass,
						 Member.CharacterData->GetElement()});
		}
	}
	return Members;
}

TOptional<FClassStarterList> WoRGateKit::FindStarterList(const UGameInstance *GameInstance)
{
	const UTrialRunSubsystem *TrialRun = GameInstance ? GameInstance->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const TSoftObjectPtr<UClassDefaultLoadoutData> &Table = TrialRun ? TrialRun->GetClassDefaultLoadouts() : TSoftObjectPtr<UClassDefaultLoadoutData>();
	const UClassDefaultLoadoutData *Data = Table.IsNull() ? nullptr : Table.LoadSynchronous();
	if (!Data)
	{
		return {};
	}
	FClassStarterList List = Data->StarterList;
	if (const UVoidMarketSubsystem *Market = GameInstance->GetSubsystem<UVoidMarketSubsystem>())
	{
		Market->AddUnlocks(List);
	}
	return List;
}

int32 WoRGateKit::GetExtraCells(const UGameInstance *GameInstance)
{
	const UVoidMarketSubsystem *Market = GameInstance ? GameInstance->GetSubsystem<UVoidMarketSubsystem>() : nullptr;
	return Market ? Market->GetExtraStartCells() : 0;
}

int32 WoRGateKit::GetExtraItems(const UGameInstance *GameInstance)
{
	const UVoidMarketSubsystem *Market = GameInstance ? GameInstance->GetSubsystem<UVoidMarketSubsystem>() : nullptr;
	return Market ? Market->GetExtraItemSupply() : 0;
}

TArray<FCrystalId> WoRGateKit::GetItemChoices(const UGameInstance *GameInstance, FName MemberKey)
{
	TArray<FCrystalId> Choices;
	const UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
	if (!Pool)
	{
		return Choices;
	}
	// S-71 (D-297.1): what it owns is its pouch and home storage; HoldHomeItems brings from both. A kind the others' picks take
	// up stays a choice and shows "None left" (S-76, GetOwnedItems).
	for (const TMap<FCrystalId, int32> *Stacks : {&Pool->GetPouch(MemberKey).Stacks, &Pool->GetCrystals()})
	{
		for (const TPair<FCrystalId, int32> &Stack : *Stacks)
		{
			if (Stack.Value > 0 && UPoolSubsystem::CanBeFightItem(Stack.Key))
			{
				Choices.AddUnique(Stack.Key);
			}
		}
	}
	// A fixed order, so the rows and a member's default picks (its first kinds) don't depend on the pouch's map order.
	Choices.Sort([](const FCrystalId &A, const FCrystalId &B) { return A.Type != B.Type ? A.Type < B.Type : A.Tier < B.Tier; });
	return Choices;
}

TMap<FCrystalId, int32> WoRGateKit::GetOwnedItems(const UPoolSubsystem &Pool, TConstArrayView<TPair<FName, TArray<FCrystalId>>> PartyPicks,
												  FName MemberKey, int32 ExtraSupply)
{
	// as HoldHomeItems: each pick wants its cap from the pouch first, the rest from what storage has left, member by member
	TMap<FCrystalId, int32> StorageLeft = Pool.GetCrystals();
	TMap<FCrystalId, int32> TakenByOthers;
	for (const TPair<FName, TArray<FCrystalId>> &Member : PartyPicks)
	{
		const TMap<FCrystalId, int32> &Pouch = Pool.GetPouch(Member.Key).Stacks;
		TSet<FCrystalId> Seen;  // a kind picked twice is brought once, as HoldHomeItems' map
		for (const FCrystalId &Pick : Member.Value)
		{
			const FCrystalId Id = StatStone::Normalize(Pick);
			bool bAlreadySeen = false;
			Seen.Add(Id, &bAlreadySeen);
			int32 *Left = bAlreadySeen ? nullptr : StorageLeft.Find(Id);
			const int32 Take = Left ? FMath::Clamp(StartKitRules::GetStartItemCap(Id.Tier) + ExtraSupply - Pouch.FindRef(Id), 0, *Left) : 0;
			if (Take > 0)
			{
				*Left -= Take;
				if (Member.Key != MemberKey)
				{
					TakenByOthers.FindOrAdd(Id) += Take;
				}
			}
		}
	}
	TMap<FCrystalId, int32> Owned = Pool.GetPouch(MemberKey).Stacks;
	for (const TPair<FCrystalId, int32> &Stored : Pool.GetCrystals())
	{
		const int32 Free = Stored.Value - TakenByOthers.FindRef(Stored.Key);
		if (Free > 0)
		{
			Owned.FindOrAdd(Stored.Key) += Free;
		}
	}
	return Owned;
}

TMap<FCrystalId, int32> WoRGateKit::GetOwnedItems(UWorld *World, FName MemberKey, const FStartKitPick &MemberPick)
{
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	if (!Pool)
	{
		return {};
	}
	const UTrialRunSubsystem *TrialRun = GI->GetSubsystem<UTrialRunSubsystem>();
	const TOptional<FClassStarterList> List = FindStarterList(GI);
	TArray<TPair<FName, TArray<FCrystalId>>> PartyPicks;
	for (const FGateKitMember &Member : GatherMembers(World))
	{
		// as the run start: the saved Gate kit's items (TrialRunSubsystem's StartKits, D-288)
		const FClassDefaultLoadout *Kit = TrialRun ? TrialRun->GetStartKit(Member.Key) : nullptr;
		TArray<FCrystalId> Items = Member.Key == MemberKey ? MemberPick.Items : Kit ? PickFromKit(*Kit).Items : TArray<FCrystalId>();
		if (Member.Key != MemberKey && !Kit && List)
		{
			// D-297.1: no kit set, so the run brings its inventory's first kinds (TrialRunSubsystem's default pick)
			const TArray<FCrystalId> Choices = GetItemChoices(GI, Member.Key);
			Items.Append(Choices.GetData(), FMath::Min(Choices.Num(), StartKitRules::DEFAULT_ITEM_KINDS));
		}
		PartyPicks.Emplace(Member.Key, MoveTemp(Items));
	}
	return GetOwnedItems(*Pool, PartyPicks, MemberKey, GetExtraItems(GI));
}

int32 WoRGateKit::GetRowCount(ECharacterClass Class, const FStartKitPick &Pick)
{
	const int32 ItemRows = FMath::Min(Pick.Items.Num() + 1, StartKitRules::STARTER_ITEM_KINDS);  // D-297.6
	return GetGearRowCount(Class) + ItemRows;
}

namespace
{
	FText GetItemRowLine(int32 Index, const FCrystalId &Item)
	{
		// shortcut: shows the tier cap without the Void Market's extra supply or how many you own; the v5 Gate screen (S-33) shows "xN of max M".
		const FText Line = FText::Format(LOCTEXT("ItemRow", "Item {0}: {1}, up to {2} from your inventory"), Index + 1,
										 FText::FromString(ItemIdentity::GetDisplayName(Item)), StartKitRules::GetStartItemCap(Item.Tier));
		// S-53 (Crown): a costly item can still be picked, with a note; the fight menu's own cost (FAction::GetActionCost) so they agree.
		FAction Use;
		Use.ActionType = EActionType::Item;
		Use.ItemData = Item;
		const int32 Cost = Use.GetActionCost();
		if (Cost <= ActionPipsRules::ItemCostForTier(/*bSTier=*/false))
		{
			return Line;
		}
		return FText::Format(LOCTEXT("ItemRowCost", "{0}, needs {1} {1}|plural(one=action,other=actions)"), Line, Cost);
	}
}

TArray<FText> WoRGateKit::GetRowLines(ECharacterClass Class, const FStartKitPick &Pick)
{
	TArray<FText> Lines;
	for (int32 Row = 0; Row < GetRowCount(Class, Pick); ++Row)
	{
		int32 Index = 0;
		switch (GetRowKind(Class, Row, Index))
		{
		case EGateKitRow::Weapon:
			Lines.Add(FText::Format(LOCTEXT("WeaponRow", "Weapon: {0}"), NameOf(Pick.Weapon)));
			break;
		case EGateKitRow::Skill:
			Lines.Add(FText::Format(LOCTEXT("SkillRow", "Skill {0}: {1}"), Index + 1, NameOf(GetAt(Pick.Skills, Index))));
			break;
		case EGateKitRow::Ring:
			Lines.Add(FText::Format(LOCTEXT("RingRow", "Ring {0}: {1}"), Index + 1, NameOf(GetAt(Pick.Adapters, Index))));
			break;
		case EGateKitRow::Spell:
			Lines.Add(FText::Format(LOCTEXT("SpellRow", "Spell {0}: {1}"), Index + 1, NameOf(GetAt(Pick.Spells, Index))));
			break;
		case EGateKitRow::Item:
			Lines.Add(Pick.Items.IsValidIndex(Index) ? GetItemRowLine(Index, Pick.Items[Index]) : LOCTEXT("AddItemRow", "+ Add item"));
			break;
		}
	}
	return Lines;
}

TArray<UAbilityData *> WoRGateKit::GetSkillChoices(const FClassStarterList &List, const UWeaponData *Weapon)
{
	TArray<UAbilityData *> Choices = Raw(List.Abilities);
	if (Weapon)
	{
		Choices.RemoveAll([Weapon](const UAbilityData *Skill) { return Skill->RequiredWeaponType != Weapon->WeaponType; });
	}
	return Choices;
}

FStartKitPick WoRGateKit::MakeDefaultPick(ECharacterClass Class, const FClassStarterList &List)
{
	FStartKitPick Pick;
	if (Class == ECharacterClass::Generic)
	{
		Pick.Weapon = List.Weapons.IsEmpty() ? nullptr : List.Weapons[0].Get();
		FillSkills(Pick, List);
	}
	else if (Class == ECharacterClass::Resonator)
	{
		for (int32 Index = 0; Index < StartKitRules::RESONATOR_ADAPTERS && !List.Adapters.IsEmpty(); ++Index)
		{
			Pick.Adapters.Add(List.Adapters[FMath::Min(Index, List.Adapters.Num() - 1)]);
		}
	}
	else
	{
		Pick.Spells.Append(List.Spells.GetData(), FMath::Min(List.Spells.Num(), StartKitRules::REFRACTOR_SPELLS));
	}
	return Pick;
}

TArray<FCrystalId> WoRGateKit::PickBrokenDarknessCrystals(const FClassStarterList &List)
{
	const TArray<FCrystalId> Absorbable = List.Items.FilterByPredicate([](const FCrystalId &Id)
		{ return ElementTable::ForElement(ItemIdentity::GetElement(Id)).bBDAbsorbable; });
	TArray<FCrystalId> Picked;
	for (int32 Index = 0; !Absorbable.IsEmpty() && Index < StartKitRules::BROKEN_DARKNESS_CRYSTALS; ++Index)
	{
		Picked.Add(Absorbable[Index % Absorbable.Num()]);
	}
	return Picked;
}

FStartKitPick WoRGateKit::PickFromKit(const FClassDefaultLoadout &Kit)
{
	FStartKitPick Pick;
	for (int32 Place = 0; Place < Kit.Pieces.Num(); ++Place)
	{
		const FClassDefaultPiece &Piece = Kit.Pieces[Place];
		if (UWeaponData *Weapon = Cast<UWeaponData>(Piece.Piece); Weapon && (!Pick.Weapon || !Pick.SecondSet.Weapon))
		{
			// S-33f: the first weapon is the first set, a Generic's next its second
			FStartKitPick Set;
			Set.Weapon = Weapon;
			Set.Skills = Piece.SkillPicks;
			Set.OffHand = Piece.OffHand;  // S-33f step 2
			Set.Crystal = Piece.Crystal;
			UClassDefaultLoadoutData::PutStartSet(Pick, Pick.Weapon ? StartKitRules::SECOND_WEAPON_SET : StartKitRules::FIRST_WEAPON_SET, Set);
		}
		else if (URingData *Ring = Cast<URingData>(Piece.Piece))
		{
			Pick.Adapters.Add(Ring);
		}
	}
	Pick.Spells = Kit.InnateSpellPicks;
	Pick.Items = Kit.ItemPicks;
	return Pick;
}

void WoRGateKit::StepRow(FStartKitPick &Pick, ECharacterClass Class, const FClassStarterList &List, int32 Row, int32 Delta)
{
	if (Delta == 0 || Row < 0 || Row >= GetRowCount(Class, Pick))
	{
		return;
	}
	int32 Index = 0;
	switch (GetRowKind(Class, Row, Index))
	{
	case EGateKitRow::Weapon:
		SetWeapon(Pick, List, StepChoice<UWeaponData>(Raw(List.Weapons), Pick.Weapon, Delta, [](const UWeaponData *) { return false; }));
		break;
	case EGateKitRow::Skill:
	{
		// S-33f step 3: only what this place of the whole set takes; a place past the set's (an F weapon alone has one) offers nothing
		TArray<UAbilityData *> Choices = GetSkillChoices(List, Pick.Weapon);
		Choices.RemoveAll([&Pick, Index](const UAbilityData *Skill) { return !UClassDefaultLoadoutData::CanStartSetHoldSkill(Pick, Index, Skill); });
		if (Choices.IsEmpty() || Index > Pick.Skills.Num())
		{
			break;
		}
		const UAbilityData *Current = GetAt(Pick.Skills, Index);
		SetAt<UAbilityData>(Pick.Skills, Index, StepChoice<UAbilityData>(Choices, Current, Delta,
																		[&Pick, Current](const UAbilityData *Skill) { return Skill != Current && Pick.Skills.Contains(Skill); }));
		break;
	}
	case EGateKitRow::Ring:
		SetAt<URingData>(Pick.Adapters, Index, StepChoice<URingData>(Raw(List.Adapters), GetAt(Pick.Adapters, Index), Delta, [](const URingData *) { return false; }));
		break;
	case EGateKitRow::Spell:
	{
		const USpellData *Current = GetAt(Pick.Spells, Index);
		SetAt<USpellData>(Pick.Spells, Index, StepChoice<USpellData>(Raw(List.Spells), Current, Delta,
																	[&Pick, Current](const USpellData *Spell) { return Spell != Current && Pick.Spells.Contains(Spell); }));
		break;
	}
	case EGateKitRow::Item:
		StepItem(Pick.Items, List.Items, Index, Delta);
		break;
	}
}

void WoRGateKit::SetWeapon(FStartKitPick &Pick, const FClassStarterList &List, UWeaponData *Weapon)
{
	Pick.Weapon = Weapon;
	// S-33f step 2: the off hand and crystal stay while the new weapon still pairs with / takes them (only a Generic picks an off hand;
	// MakeStartKit drops another class's by its real class)
	if (!UClassDefaultLoadoutData::CanPairStartOffHand(ECharacterClass::Generic, Weapon, Pick.OffHand))
	{
		Pick.OffHand = nullptr;
	}
	if (!UClassDefaultLoadoutData::CanSocketStartCrystal(Weapon, Pick.Crystal))
	{
		Pick.Crystal = FCrystalId();
	}
	// after them: the set's skill places count its off hand and gem (S-33f step 3)
	FillSkills(Pick, List);
}

void WoRGateKit::Save(UGameInstance *GameInstance, const FGateKitMember &Member, const FStartKitPick &Pick)
{
	UTrialRunSubsystem *TrialRun = GameInstance ? GameInstance->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	if (!TrialRun)
	{
		UE_LOG(LogWoR, Warning, TEXT("[GateKit] %s's kit not saved: no trial run subsystem"), *Member.Key.ToString());
		return;
	}
	// S-33f: the bought cells count on every save, so gear bought with them isn't cut (the old row page's pick doesn't carry them)
	FStartKitPick Saved = Pick;
	Saved.ExtraCells = GetExtraCells(GameInstance);
	TrialRun->SetStartKit(Member.Key, UClassDefaultLoadoutData::MakeStartKit(Member.Class, Saved));
}

FString WoRGateKit::GetGateKitString(UWorld *World)
{
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const TOptional<FClassStarterList> List = FindStarterList(GI);
	FString Out = FString::Printf(TEXT("[GateKit] starter list: %s"), List ? TEXT("found") : TEXT("none (ClassDefaultLoadouts in DefaultGame.ini)"));
	for (const FGateKitMember &Member : GatherMembers(World))
	{
		const FClassDefaultLoadout *Kit = TrialRun ? TrialRun->GetStartKit(Member.Key) : nullptr;
		FStartKitPick Pick = Kit ? PickFromKit(*Kit) : (List ? MakeDefaultPick(Member.Class, *List) : FStartKitPick());
		Pick.ExtraCells = GetExtraCells(GI);
		TArray<FString> Lines;
		for (const FText &Line : GetRowLines(Member.Class, Pick))
		{
			Lines.Add(Line.ToString());
		}
		Out += FString::Printf(TEXT("\n  %s (%s, %s): %s"), *Member.Name.ToString(), *WoRGameNames::GetCharacterClassName(Member.Class).ToString(),
							   Kit ? TEXT("set") : TEXT("not set, the class kit"), *FString::Join(Lines, TEXT("; ")));
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE

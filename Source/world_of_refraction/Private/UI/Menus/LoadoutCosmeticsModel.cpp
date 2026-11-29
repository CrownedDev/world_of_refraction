// LoadoutCosmeticsModel.cpp

#include "UI/Menus/LoadoutCosmeticsModel.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/WoRFightSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Rings/RingData.h"
#include "Infusion/InfusionLookData.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Pool/PoolSubsystem.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "LoadoutCosmetics"

namespace
{
	const FName ICE_KEY(TEXT("Ice"));

	FText GetKeyName(FName LookKey)
	{
		if (LookKey == ICE_KEY)
		{
			return WoRGameNames::GetIceName();
		}
		const int64 Value = StaticEnum<ESpellElement>()->GetValueByName(LookKey);
		return Value == INDEX_NONE ? FText::FromName(LookKey) : WoRGameNames::GetElementName(static_cast<ESpellElement>(Value));
	}

	void AddSourceElement(TArray<ESpellElement> &Elements, const UActionExecutor &Executor, AActor *Actor, EInfusionSourceOption Source)
	{
		const ESpellElement Element = Executor.ResolveInfusionSource(Actor, Source).Element; // None when missing or broken
		if (Element != ESpellElement::None)
		{
			Elements.AddUnique(Element);
		}
	}
}

const TArray<EInfusionLookKind> &WoRLoadoutCosmetics::GetPlaces()
{
	static const TArray<EInfusionLookKind> Places = {EInfusionLookKind::Weapon, EInfusionLookKind::Ring, EInfusionLookKind::Aura};
	return Places;
}

FText WoRLoadoutCosmetics::GetPlaceName(EInfusionLookKind Place)
{
	switch (Place)
	{
	case EInfusionLookKind::Weapon:
		return WoRGameNames::GetInfusionSourceWord(EInfusionSourceOption::WeaponCrystal);
	case EInfusionLookKind::Ring:
		return WoRGameNames::GetAdapterWord();
	case EInfusionLookKind::Aura:
		return WoRGameNames::GetInfusionSourceWord(EInfusionSourceOption::Evolution);
	default:
		return FText::GetEmpty();
	}
}

const TArray<FName> &WoRLoadoutCosmetics::GetLookKeys()
{
	static const TArray<FName> Keys = {
		InfusionLook::GetLookKey(ESpellElement::Fire, false),	  InfusionLook::GetLookKey(ESpellElement::Water, false),
		InfusionLook::GetLookKey(ESpellElement::Wind, false),	  InfusionLook::GetLookKey(ESpellElement::Lightning, false),
		InfusionLook::GetLookKey(ESpellElement::Water, true),	  InfusionLook::GetLookKey(ESpellElement::Earth, false),
		InfusionLook::GetLookKey(ESpellElement::Void, false),	  InfusionLook::GetLookKey(ESpellElement::Reality, false),
		InfusionLook::GetLookKey(ESpellElement::Light, false),	  InfusionLook::GetLookKey(ESpellElement::Darkness, false)};
	return Keys;
}

TArray<FName> WoRLoadoutCosmetics::GetKeysForElements(const TArray<ESpellElement> &Elements)
{
	TArray<FName> Given;
	for (const ESpellElement Element : Elements)
	{
		if (Element == ESpellElement::None || Element == ESpellElement::Generic)
		{
			continue;
		}
		Given.AddUnique(InfusionLook::GetLookKey(Element, false));
		if (Element == ESpellElement::Water)
		{
			Given.AddUnique(InfusionLook::GetLookKey(Element, true)); // an Ice infusion is a Water source's (B-593)
		}
	}
	return GetLookKeys().FilterByPredicate([&Given](FName Key) { return Given.Contains(Key); });
}

TArray<ESpellElement> WoRLoadoutCosmetics::GetSourceElements(UWorld *World, const FLoadoutScreenMember &Member, EInfusionLookKind Place)
{
	TArray<ESpellElement> Elements;
	UInventoryComponent *Inventory = nullptr;
	ULoadoutComponent *Loadout = WoRLoadoutScreen::FindMemberLoadout(World, Member, Inventory);
	const UActionExecutor *Executor = WoRFight::Get<UActionExecutor>(World);
	AActor *Actor = Loadout ? Loadout->GetOwner() : nullptr;
	if (!Actor || !Executor)
	{
		return Elements;
	}
	switch (Place)
	{
	case EInfusionLookKind::Weapon:
		AddSourceElement(Elements, *Executor, Actor, EInfusionSourceOption::WeaponCrystal);
		break;
	case EInfusionLookKind::Ring:
		// D-110: the adapter in use is a Resonator's active one, anyone else's only one (as the executor reads it).
		if (const URingData *Adapter = Loadout->GetActiveRing() ? Loadout->GetActiveRing() : Loadout->GetPrimaryRing(); Adapter && Adapter->Form == EAdapterForm::Ring)
		{
			AddSourceElement(Elements, *Executor, Actor, EInfusionSourceOption::ActiveRing);
		}
		break;
	case EInfusionLookKind::Aura:
		if (Member.Class == ECharacterClass::Caster)
		{
			AddSourceElement(Elements, *Executor, Actor, EInfusionSourceOption::Innate);
		}
		if (Loadout->IsEvolved())
		{
			AddSourceElement(Elements, *Executor, Actor, EInfusionSourceOption::Evolution);
		}
		break;
	default:
		break;
	}
	return Elements;
}

FText WoRLoadoutCosmetics::GetLookName(const UInfusionLookData *Look)
{
	if (!Look)
	{
		return LOCTEXT("DefaultLook", "Default");
	}
	return Look->DisplayName.IsEmpty() ? FText::FromString(Look->GetName()) : Look->DisplayName;
}

TArray<FLoadoutCosmeticRow> WoRLoadoutCosmetics::BuildRows(const UPoolSubsystem &Pool, FName CharacterKey, EInfusionLookKind Place, const TArray<FName> &LookKeys)
{
	TArray<FLoadoutCosmeticRow> Rows;
	for (const FName Key : LookKeys)
	{
		Rows.Add({Key, GetKeyName(Key), GetLookName(Pool.GetPickedInfusionLook(CharacterKey, Place, Key)), Pool.GetOwnedInfusionLooks(Place, Key).Num()});
	}
	return Rows;
}

TArray<FLoadoutCosmeticChoice> WoRLoadoutCosmetics::BuildChoices(const UPoolSubsystem &Pool, FName CharacterKey, EInfusionLookKind Place, FName LookKey)
{
	const UInfusionLookData *Worn = Pool.GetPickedInfusionLook(CharacterKey, Place, LookKey);
	TArray<FLoadoutCosmeticChoice> Choices;
	Choices.Add({FSoftObjectPath(), GetLookName(nullptr), Worn == nullptr});
	for (const UInfusionLookData *Look : Pool.GetOwnedInfusionLooks(Place, LookKey))
	{
		Choices.Add({FSoftObjectPath(Look), GetLookName(Look), Look == Worn});
	}
	return Choices;
}

bool WoRLoadoutCosmetics::PickChoice(UPoolSubsystem &Pool, FName CharacterKey, EInfusionLookKind Place, FName LookKey, const FLoadoutCosmeticChoice &Choice)
{
	const UInfusionLookData *Look = Choice.Look.IsNull() ? nullptr : Cast<UInfusionLookData>(Choice.Look.TryLoad());
	if (!Choice.Look.IsNull() && !Look)
	{
		return false; // the look's asset is gone
	}
	return Pool.PickInfusionLook(CharacterKey, Place, LookKey, Look);
}

UPoolSubsystem *WoRLoadoutCosmetics::FindPool(UWorld *World)
{
	UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
}

FString WoRLoadoutCosmetics::GetCosmeticsString(UWorld *World, const FLoadoutScreenMember &Member)
{
	const UPoolSubsystem *Pool = FindPool(World);
	FString Out = FString::Printf(TEXT("[Cosmetics] %s"), *Member.Name.ToString());
	if (!Pool)
	{
		return Out + TEXT(": no pool");
	}
	for (const EInfusionLookKind Place : GetPlaces())
	{
		const TArray<FLoadoutCosmeticRow> Rows = BuildRows(*Pool, Member.Key, Place, GetKeysForElements(GetSourceElements(World, Member, Place)));
		Out += FString::Printf(TEXT("\n  %s:%s"), *GetPlaceName(Place).ToString(), Rows.IsEmpty() ? TEXT(" (no element from this source)") : TEXT(""));
		for (const FLoadoutCosmeticRow &Row : Rows)
		{
			Out += FString::Printf(TEXT("\n    %s: %s (%d owned)"), *Row.Name.ToString(), *Row.Shown.ToString(), Row.OwnedCount);
		}
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE

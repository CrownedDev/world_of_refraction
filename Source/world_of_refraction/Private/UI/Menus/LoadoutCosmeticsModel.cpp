// LoadoutCosmeticsModel.cpp

#include "UI/Menus/LoadoutCosmeticsModel.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Infusion/InfusionLookData.h"
#include "Pool/PoolSubsystem.h"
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

FText WoRLoadoutCosmetics::GetLookName(const UInfusionLookData *Look)
{
	if (!Look)
	{
		return LOCTEXT("DefaultLook", "Default");
	}
	return Look->DisplayName.IsEmpty() ? FText::FromString(Look->GetName()) : Look->DisplayName;
}

TArray<FLoadoutCosmeticRow> WoRLoadoutCosmetics::BuildRows(const UPoolSubsystem &Pool, FName CharacterKey)
{
	TArray<FLoadoutCosmeticRow> Rows;
	for (const FName Key : GetLookKeys())
	{
		Rows.Add({Key, GetKeyName(Key), GetLookName(Pool.GetPickedInfusionLook(CharacterKey, Key)), Pool.GetOwnedInfusionLooks(Key).Num()});
	}
	return Rows;
}

TArray<FLoadoutCosmeticChoice> WoRLoadoutCosmetics::BuildChoices(const UPoolSubsystem &Pool, FName CharacterKey, FName LookKey)
{
	const UInfusionLookData *Worn = Pool.GetPickedInfusionLook(CharacterKey, LookKey);
	TArray<FLoadoutCosmeticChoice> Choices;
	Choices.Add({FSoftObjectPath(), GetLookName(nullptr), Worn == nullptr});
	for (const UInfusionLookData *Look : Pool.GetOwnedInfusionLooks(LookKey))
	{
		Choices.Add({FSoftObjectPath(Look), GetLookName(Look), Look == Worn});
	}
	return Choices;
}

bool WoRLoadoutCosmetics::PickChoice(UPoolSubsystem &Pool, FName CharacterKey, FName LookKey, const FLoadoutCosmeticChoice &Choice)
{
	const UInfusionLookData *Look = Choice.Look.IsNull() ? nullptr : Cast<UInfusionLookData>(Choice.Look.TryLoad());
	if (!Choice.Look.IsNull() && !Look)
	{
		return false; // the look's asset is gone
	}
	return Pool.PickInfusionLook(CharacterKey, LookKey, Look);
}

UPoolSubsystem *WoRLoadoutCosmetics::FindPool(UWorld *World)
{
	UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
}

FString WoRLoadoutCosmetics::GetCosmeticsString(const UPoolSubsystem &Pool, FName CharacterKey)
{
	FString Out = FString::Printf(TEXT("[Cosmetics] %s"), *CharacterKey.ToString());
	for (const FLoadoutCosmeticRow &Row : BuildRows(Pool, CharacterKey))
	{
		Out += FString::Printf(TEXT("\n  %s: %s (%d owned)"), *Row.Name.ToString(), *Row.Shown.ToString(), Row.OwnedCount);
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE

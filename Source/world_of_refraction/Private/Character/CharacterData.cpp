// Fill out your copyright notice in the Description page of Project Settings.

#include "Character/CharacterData.h"
#include "Debug/Character/CharacterDataDebug.h"
#include "Equipment/Rings/RingData.h"

#include "Character/StanceData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Weapons/EWeaponSlotType.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Character/StatConstants.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/SpellPoolConstants.h"
#include "Inventory/InventoryData.h"
#include "Combat/Resistance/ClassInnateResistanceTable.h"
#include "Combat/Resistance/ResistanceColumns.h"
#include "UObject/UnrealType.h"

void UCharacterData::RefreshResistanceProfileDisplay()
{
	const bool bAssetBrokenDarkness = bBrokenDarknessInnate;
	const ClassInnateResistanceTable::FResistanceRow Row =
		ClassInnateResistanceTable::ResolveRow(CharacterClass, GetElement(), bAssetBrokenDarkness);

	ResistanceProfile = ResistanceColumns::Convert<FResistanceProfileDisplay>(Row);
}

void UCharacterData::PostInitProperties()
{
	Super::PostInitProperties();
	RefreshResistanceProfileDisplay();
}

void UCharacterData::PostLoad()
{
	Super::PostLoad();

	RefreshResistanceProfileDisplay();
}

#if WITH_EDITOR
EDataValidationResult UCharacterData::IsDataValid(FDataValidationContext &Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    for (const FString &Problem : EnemyKitRules::CheckAlwaysHas(EnemyKit, CharacterClass))
    {
        Context.AddWarning(FText::FromString(FString::Printf(TEXT("Enemy kit: %s"), *Problem)));
    }

    if (Name.IsEmpty())
    {
        Context.AddError(FText::FromString(TEXT("Character must have a name")));
        Result = EDataValidationResult::Invalid;
    }

    if (CharacterClass == ECharacterClass::Caster && InnateElement == ESpellElement::Generic)
    {
        Context.AddWarning(FText::FromString(TEXT("Caster should have an innate element set")));
    }

    if (!Inventory)
    {
        Context.AddWarning(FText::FromString(TEXT("No Inventory assigned - character will have no equipment")));
    }
    else
    {
        for (const FString &Error : Inventory->GetValidationErrors(bBrokenDarknessInnate, GetAuthoredSpellDiscount()))
        {
            Context.AddWarning(FText::FromString(FString::Printf(TEXT("Inventory %s: %s"), *Inventory->GetName(), *Error)));
        }
    }

    if (!Cosmetics)
    {
        Context.AddError(FText::FromString(FString::Printf(
            TEXT("UCharacterData '%s' has no Cosmetics asset assigned. Assign a UCosmeticsData asset before using this character in combat."),
            *Name)));
        Result = EDataValidationResult::Invalid;
    }

    // Q-170h
    if (TurnSpeed != 0)
    {
        Context.AddWarning(FText::FromString(FString::Printf(
            TEXT("TurnSpeed = %d: Turn Speed is retired with action pips (B-170) and does nothing once they are on."), TurnSpeed)));
    }

    return Result;
}

void UCharacterData::PostEditChangeProperty(FPropertyChangedEvent &PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);

    const FName ChangedProp = PropertyChangedEvent.GetPropertyName();
    if (ChangedProp == GET_MEMBER_NAME_CHECKED(UCharacterData, CharacterClass) ||
        ChangedProp == GET_MEMBER_NAME_CHECKED(UCharacterData, InnateElement))
    {
        RefreshResistanceProfileDisplay();
    }
}
#endif

int32 UCharacterData::GetAuthoredSpellDiscount() const
{
    return SpellPoolConstants::SpellSlotDiscount(WorldMindLevel, WorldBodyLevel, WorldSpiritLevel);
}

void UCharacterData::PrintCharacterData()
{
    UCharacterDataDebug::LogCharacterStats(this);
}

void UCharacterData::PrintEnemyKit() const
{
    UE_LOG(LogTemp, Log, TEXT("[EnemyKit] %s: %s | innate budget now %d points"), *GetName(), *EnemyKitRules::GetEnemyKitString(EnemyKit, CharacterClass),
           EnemyKitRules::GetMostInnate(*this));
}

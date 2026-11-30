
#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Tests/AutomationCommon.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GAS/WoRAttributeSyncComponent.h"
#include "GAS/WoREffectMirrorComponent.h"
#include "GAS/WoRTurnEffectTracker.h"
#include "WoRLog.h"
#include "Combat/WoRFightSubsystem.h"

class UWeaponData;

// D-250
namespace WoRTestInventory
{
	constexpr int32 FULL_ITEMS = 20;
	constexpr int32 PAST_FULL_ITEMS = FULL_ITEMS + 1;
}

class FWoRTestWorld
{
public:
	bool Create()
	{
		if (Wrapper.CreateTestWorld(EWorldType::Game) && Wrapper.BeginPlayInTestWorld())
		{
			return true;
		}
		TArray<FString> Errors;
		Wrapper.AppendErrorMessages(Errors);
		for (const FString &Error : Errors)
		{
			UE_LOG(LogWoR, Error, TEXT("[WoRTestWorld] %s"), *Error);
		}
		return false;
	}

	UWorld *GetWorld() const { return Wrapper.GetTestWorld(); }

	template <class TSubsystem>
	TSubsystem *GetSubsystem() const
	{
		return WoRFight::Get<TSubsystem>(GetWorld());
	}

	void Tick(int32 Frames = 1)
	{
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Wrapper.TickTestWorld();
		}
	}

	static UCharacterData *NewCharacterData()
	{
		return NewObject<UCharacterData>(GetTransientPackage());
	}

	AActor *SpawnCombatant(UCharacterData *Data, bool bAIControlled = false)
	{
		UWorld *World = GetWorld();
		if (!World || !Data)
		{
			return nullptr;
		}

		AActor *Actor = bAIControlled ? World->SpawnActor<APawn>() : World->SpawnActor<AActor>();
		if (!Actor)
		{
			return nullptr;
		}

		UCharacterDataComponent *CharComp = NewObject<UCharacterDataComponent>(Actor);
		CharComp->CharacterData = Data;
		Actor->AddInstanceComponent(CharComp);
		CharComp->RegisterComponent();
		return Actor;
	}

	template <class TComponent>
	static TComponent *AddComponent(AActor *Actor)
	{
		TComponent *Component = NewObject<TComponent>(Actor);
		Actor->AddInstanceComponent(Component);
		Component->RegisterComponent();
		return Component;
	}

	static UWoREffectMirrorComponent *AddEffectMirror(AActor *Actor)
	{
		if (!Actor)
		{
			return nullptr;
		}
		if (!UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor))
		{
			AddComponent<UAbilitySystemComponent>(Actor)->InitAbilityActorInfo(Actor, Actor);
		}
		UWoRAttributeSyncComponent::PrepareAbilitySystem(Actor);
		if (!Actor->FindComponentByClass<UWoRTurnEffectTracker>())
		{
			AddComponent<UWoRTurnEffectTracker>(Actor);
		}
		return AddComponent<UWoREffectMirrorComponent>(Actor);
	}

	ULoadoutComponent *SpawnCombatantWithLoadout(UCharacterData *Data, UWeaponData *PrimaryWeapon = nullptr,
												 bool bAIControlled = false)
	{
		AActor *Actor = SpawnCombatant(Data, bAIControlled);
		if (!Actor)
		{
			return nullptr;
		}
		UInventoryComponent *Inventory = AddComponent<UInventoryComponent>(Actor);
		ULoadoutComponent *Loadout = AddComponent<ULoadoutComponent>(Actor);
		Loadout->InitializeFromCharacterData(Data, Inventory);
		if (PrimaryWeapon && !Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
		{
			UE_LOG(LogWoR, Warning, TEXT("[WoRTestWorld] No active saved loadout to hold the primary weapon"));
		}
		else if (PrimaryWeapon)
		{
			FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
			Active.PrimarySlotType = EPrimarySlotType::Weapon;
			Active.PrimaryWeapon.WeaponEntry.Weapon = PrimaryWeapon;
			Loadout->NotifyActiveWeaponChanged();
		}
		return Loadout;
	}

private:
	FTestWorldWrapper Wrapper;
};

#endif

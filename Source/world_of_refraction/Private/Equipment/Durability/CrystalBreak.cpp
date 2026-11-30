
#include "Equipment/Durability/CrystalBreak.h"
#include "GameFramework/Actor.h"
#include "Engine/GameInstance.h"
#include "Loadout/LoadoutComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/EAttachedItemKind.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/CurrencyWallet.h"
#include "Currency/EconomyService.h"
#include "Currency/EconomyYield.h"
#include "WoRGameNames.h"

namespace
{
	FString CrystalBreakDisplayName(const FEquippedCrystalSlot &Slot)
	{
		switch (Slot.Kind)
		{
		case EAttachedItemKind::Crystal:
			return ItemIdentity::GetDisplayName(Slot.CrystalId);
		case EAttachedItemKind::Evolution:
			return Slot.Item ? Slot.Item->GetFullItemName() : FString(TEXT("(null)"));
		default:
			return TEXT("(none)");
		}
	}

	FString CrystalBreakHolderDesc(const UObject *Holder)
	{
		if (const UWeaponData *Weapon = Cast<UWeaponData>(Holder))
		{
			return FString::Printf(TEXT("Weapon '%s'"), *Weapon->Name);
		}
		if (const URingData *Ring = Cast<URingData>(Holder))
		{
			return FString::Printf(TEXT("Ring '%s'"), *Ring->Name);
		}
		return FString();
	}

	FString CrystalBreakEssenceName(ECurrencyType Essence)
	{
		return WoRGameNames::GetCurrencyName(Essence).ToString();
	}

	// OBSOLETE (Q-159: evolutions are never lost to wear; unreachable): remove after Crown's PIE pass.
	void CrystalBreakDismantleEvolution(AActor *Actor, const FGuid &InstanceID)
	{
		if (!InstanceID.IsValid())
		{
			return;
		}
		UGameInstance *GameInstance = Actor->GetGameInstance();
		if (UEconomyService *Economy = GameInstance ? GameInstance->GetSubsystem<UEconomyService>() : nullptr)
		{
			Economy->DismantleEvolution(Actor, InstanceID);
		}
	}

	void CrystalBreakYieldGem(AActor *Actor, const FCrystalId &CrystalId, const FString &CrystalName)
	{
		UCurrencyComponent *Currency = CurrencyWallet::FindFor(Actor);
		if (!Currency)
		{
			return;
		}
		const ECurrencyType Essence = EconomyYield::GetCrystalEssence(CrystalId.Type);
		const int32 Yield = EconomyYield::GetTypedEssenceYieldForTier(CrystalId.Tier);
		Currency->Add(Essence, Yield);
		UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Broken crystal '%s' on %s dismantled -> %d %s"),
			   *CrystalName, *Actor->GetName(), Yield, *CrystalBreakEssenceName(Essence));
	}

	void CrystalBreakYieldFusion(AActor *Actor, const FRuntimeAttachedItem &Attachment)
	{
		UCurrencyComponent *Currency = CurrencyWallet::FindFor(Actor);
		if (!Currency)
		{
			return;
		}
		const FCrystalId Halves[2] = {Attachment.Fusion.Id.HalfA, Attachment.Fusion.Id.HalfB};
		for (const FCrystalId &Half : Halves)
		{
			if (!CrystalTypeHelpers::IsGemType(Half.Type))
			{
				continue;
			}
			const int32 FullYield = EconomyYield::GetTypedEssenceYieldForTier(Half.Tier);
			const int32 HalfYield = FMath::FloorToInt(FullYield * EconomyYield::Constants::FUSION_BREAK_ESSENCE_FRACTION);
			if (HalfYield <= 0)
			{
				continue;
			}
			const ECurrencyType Essence = EconomyYield::GetCrystalEssence(Half.Type);
			Currency->Add(Essence, HalfYield);
			UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Broken fusion gem '%s' on %s dismantled -> %d %s (half of %d)"),
				   *ItemIdentity::GetDisplayName(Half), *Actor->GetName(), HalfYield, *CrystalBreakEssenceName(Essence), FullYield);
		}
	}

	void CrystalBreakDismantle(AActor *Actor, const FEquippedCrystalSlot &Slot, const FRuntimeAttachedItem &Attachment,
							   const FString &CrystalName)
	{
		switch (Slot.Kind)
		{
		case EAttachedItemKind::Crystal:
			CrystalBreakYieldGem(Actor, Slot.CrystalId, CrystalName);
			break;
		case EAttachedItemKind::Evolution: // OBSOLETE: unreachable since Q-159 (CrystalBreakDestroySlot keeps evolutions)
			CrystalBreakDismantleEvolution(Actor, Attachment.Evolution.InstanceID);
			break;
		case EAttachedItemKind::Fusion:
			CrystalBreakYieldFusion(Actor, Attachment);
			break;
		default:
			break;
		}
	}

	bool CrystalBreakDestroySlot(AActor *Actor, ULoadoutComponent *Loadout, const FEquippedCrystalSlot &Slot)
	{
		if (Slot.Kind == EAttachedItemKind::None)
		{
			return false;
		}
		const FRuntimeAttachedItem Attachment = Loadout->GetCrystalEntryForSlot(Slot);
		if (!Attachment.IsBroken())
		{
			return false;
		}
		// Q-159
		if (Slot.Kind == EAttachedItemKind::Evolution)
		{
			UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Broken evolution '%s' on %s kept (Q-159)"),
				   *CrystalBreakDisplayName(Slot), *Actor->GetName());
			return false;
		}
		// D-231
		const UInventoryComponent *Inventory = Actor->FindComponentByClass<UInventoryComponent>();
		if (Inventory && Slot.Kind == EAttachedItemKind::Crystal && Slot.GearID.IsValid() && Inventory->IsCrystalFixedOn(Slot.GearID))
		{
			UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Broken locked crystal '%s' on %s kept (D-231)"),
				   *CrystalBreakDisplayName(Slot), *Actor->GetName());
			return false;
		}
		const FString HolderDesc = CrystalBreakHolderDesc(Slot.Holder);
		if (HolderDesc.IsEmpty())
		{
			return false;
		}

		const FString CrystalName = CrystalBreakDisplayName(Slot);
		Loadout->ResetCrystalEntryForSlot(Slot);
		CrystalBreakDismantle(Actor, Slot, Attachment, CrystalName);
		UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Destroyed broken crystal '%s' from %s on %s"),
			   *CrystalName, *HolderDesc, *Actor->GetName());
		return true;
	}

	// OBSOLETE (Q-159: evolutions are never lost to wear): remove after Crown's PIE pass.
	[[maybe_unused]] bool CrystalBreakDestroyPrimaryEvolution(AActor *Actor, ULoadoutComponent *Loadout)
	{
		const FGuid BrokenEvoInstance = Loadout->GetActivePrimaryEvolutionInstance();
		if (!Loadout->ClearBrokenPrimaryEvolution())
		{
			return false;
		}
		CrystalBreakDismantleEvolution(Actor, BrokenEvoInstance);
		UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Broke + dismantled primary evolution on %s"), *Actor->GetName());
		return true;
	}

	// Q-159c
	bool CrystalBreakRepairSlot(AActor *Actor, ULoadoutComponent *Loadout, const FEquippedCrystalSlot &Slot, int32 Amount)
	{
		if (Slot.Kind != EAttachedItemKind::Crystal && Slot.Kind != EAttachedItemKind::Evolution)
		{
			return false;
		}
		const FRuntimeAttachedItem Before = Loadout->GetCrystalEntryForSlot(Slot);
		if (Before.IsEmpty() || (Slot.Kind == EAttachedItemKind::Crystal && Before.IsBroken()))
		{
			return false;
		}
		const int32 BeforeDur = Before.GetCurrentDurability();
		const int32 NewDur = Loadout->RepairCrystalEntryForSlot(Slot, Amount);
		if (NewDur <= BeforeDur)
		{
			return false;
		}
		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Repaired '%s' on %s: %d -> %d / %d"),
			   *CrystalBreakDisplayName(Slot), *Actor->GetName(), BeforeDur, NewDur, Before.GetMaxDurability());
		return true;
	}
}

int32 CrystalBreak::DestroyBrokenOn(AActor *Actor)
{
	ULoadoutComponent *Loadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr;
	if (!Loadout)
	{
		return 0;
	}
	int32 Destroyed = 0;
	for (const FEquippedCrystalSlot &Slot : Loadout->GetEquippedCrystals())
	{
		Destroyed += CrystalBreakDestroySlot(Actor, Loadout, Slot) ? 1 : 0;
	}
	// Q-159
	return Destroyed;
}

int32 CrystalBreak::RepairOn(AActor *Actor, int32 Amount)
{
	ULoadoutComponent *Loadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr;
	if (!Loadout)
	{
		return 0;
	}
	int32 Repaired = 0;
	for (const FEquippedCrystalSlot &Slot : Loadout->GetEquippedCrystals())
	{
		Repaired += CrystalBreakRepairSlot(Actor, Loadout, Slot, Amount) ? 1 : 0;
	}
	const FEvolutionAttachment PrimaryBefore = Loadout->GetCharacterSlotEvolution();
	const int32 PrimaryRestored = Loadout->RepairActivePrimaryEvolution(Amount);
	if (PrimaryRestored > 0)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Repaired primary evolution '%s' on %s: %d -> %d"),
			   PrimaryBefore.Item ? *PrimaryBefore.Item->GetFullItemName() : TEXT("(null)"), *Actor->GetName(),
			   PrimaryBefore.CurrentDurability, PrimaryBefore.CurrentDurability + PrimaryRestored);
		++Repaired;
	}
	return Repaired;
}

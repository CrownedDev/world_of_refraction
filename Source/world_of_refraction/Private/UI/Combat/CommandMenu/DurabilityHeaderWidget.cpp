
#include "UI/Combat/CommandMenu/DurabilityHeaderWidget.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Equipment/Crystals/CrystalManager.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Equipment/FRuntimeAttachedItem.h"

namespace HeaderLabels
{
	constexpr const TCHAR* RingDur   = TEXT("AD");  // D-107
	constexpr const TCHAR* WeaponDur = TEXT("WD");
}

void UDurabilityHeaderWidget::NativeConstruct()
{
	Super::NativeConstruct();

	ClearFlags(RF_Transactional);

	HideSlot1();
	HideSlot2();
}

void UDurabilityHeaderWidget::BeginDestroy()
{
	UnbindCrystalManager();
	Super::BeginDestroy();
}

void UDurabilityHeaderWidget::Show()
{
	SetVisibility(ESlateVisibility::Visible);
}

void UDurabilityHeaderWidget::Hide()
{
	SetVisibility(ESlateVisibility::Collapsed);
}

void UDurabilityHeaderWidget::RefreshForActor(AActor *InActor)
{
	UnbindCrystalManager();

	if (!InActor)
	{
		Hide();
		return;
	}

	BoundActor = InActor;

	UCharacterDataComponent *CDC = InActor->FindComponentByClass<UCharacterDataComponent>();
	if (!CDC || !CDC->CharacterData)
	{
		Hide();
		return;
	}

	bool bHasRingResource = false;
	bool bHasWeaponResource = false;

	ULoadoutComponent *LC = InActor->FindComponentByClass<ULoadoutComponent>();
	if (LC)
	{
		const FCombatLoadout &Loadout = LC->GetActiveLoadout();

		auto RingIsUsable = [](const FRingLoadoutEntry &Entry)
		{
			return Entry.IsValid() &&
				   !Entry.RingEntry.AttachedItem.IsEmpty() &&
				   !Entry.RingEntry.AttachedItem.IsBroken();
		};

		for (const FRingLoadoutEntry &Entry : Loadout.RingLoadout)
		{
			if (RingIsUsable(Entry))
			{
				bHasRingResource = true;
				break;
			}
		}

		if (!bHasRingResource && Loadout.HasPrimaryRing() && RingIsUsable(Loadout.PrimaryRing))
		{
			bHasRingResource = true;
		}

		if (UWeaponData *ActiveWeapon = LC->GetActiveWeapon())
		{
			const FRuntimeAttachedItem WeaponAttachment = LC->GetCrystalEntryByHolder(ActiveWeapon);
			if (!WeaponAttachment.IsEmpty() && !WeaponAttachment.IsBroken())
			{
				bHasWeaponResource = true;
			}
		}
	}

	if (bHasRingResource || bHasWeaponResource)
	{
		if (UGameInstance *GI = GetGameInstance())
		{
			if (UCrystalManager *CrystalMgr = GI->GetSubsystem<UCrystalManager>())
			{
				BindCrystalManager(CrystalMgr);
			}
		}
	}

	if (bHasRingResource)
	{
		UpdateSlot1FromRing();
		if (bHasWeaponResource)
		{
			UpdateSlot2FromWeapon();
		}
		else
		{
			HideSlot2();
		}
	}
	else if (bHasWeaponResource)
	{
		UpdateSlot1FromWeapon();
		HideSlot2();
	}
	else
	{
		HideSlot1();
		HideSlot2();
	}

	const bool bAnyLineVisible = bHasRingResource || bHasWeaponResource;
	if (bAnyLineVisible)
	{
		Show();
	}
	else
	{
		Hide();
	}
}

void UDurabilityHeaderWidget::UpdateSlot1FromRing()
{
	if (!Slot1DurText)
		return;

	AActor *Actor = BoundActor.Get();
	if (!Actor)
	{
		Slot1DurText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	ULoadoutComponent *LC = Actor->FindComponentByClass<ULoadoutComponent>();
	URingData *ActiveRing = LC ? LC->GetActiveRing() : nullptr;
	const FRuntimeAttachedItem Attachment = (ActiveRing && LC) ? LC->GetCrystalEntryByHolder(ActiveRing) : FRuntimeAttachedItem();

	if (Attachment.IsEmpty())
	{
		Slot1DurText->SetText(FText::FromString(FString::Printf(TEXT("%s:0/0"), HeaderLabels::RingDur)));
		Slot1DurText->SetVisibility(ESlateVisibility::Visible);
		return;
	}

	const int32 Current = Attachment.GetCurrentDurability();
	const int32 Max = Attachment.GetMaxDurability();
	Slot1DurText->SetText(FText::FromString(FString::Printf(TEXT("%s:%d/%d"),
		HeaderLabels::RingDur, Current, Max)));
	Slot1DurText->SetVisibility(ESlateVisibility::Visible);
}

void UDurabilityHeaderWidget::UpdateSlot1FromWeapon()
{
	if (!Slot1DurText)
		return;

	AActor *Actor = BoundActor.Get();
	if (!Actor)
	{
		Slot1DurText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	ULoadoutComponent *LC = Actor->FindComponentByClass<ULoadoutComponent>();
	UWeaponData *ActiveWeapon = LC ? LC->GetActiveWeapon() : nullptr;
	const FRuntimeAttachedItem Attachment = (ActiveWeapon && LC) ? LC->GetCrystalEntryByHolder(ActiveWeapon) : FRuntimeAttachedItem();

	if (Attachment.IsEmpty())
	{
		Slot1DurText->SetText(FText::FromString(FString::Printf(TEXT("%s:0/0"), HeaderLabels::WeaponDur)));
		Slot1DurText->SetVisibility(ESlateVisibility::Visible);
		return;
	}

	const int32 Current = Attachment.GetCurrentDurability();
	const int32 Max = Attachment.GetMaxDurability();
	Slot1DurText->SetText(FText::FromString(FString::Printf(TEXT("%s:%d/%d"),
		HeaderLabels::WeaponDur, Current, Max)));
	Slot1DurText->SetVisibility(ESlateVisibility::Visible);
}

void UDurabilityHeaderWidget::UpdateSlot2FromWeapon()
{
	if (!Slot2DurText)
		return;

	AActor *Actor = BoundActor.Get();
	if (!Actor)
	{
		Slot2DurText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	ULoadoutComponent *LC = Actor->FindComponentByClass<ULoadoutComponent>();
	UWeaponData *ActiveWeapon = LC ? LC->GetActiveWeapon() : nullptr;
	const FRuntimeAttachedItem Attachment = (ActiveWeapon && LC) ? LC->GetCrystalEntryByHolder(ActiveWeapon) : FRuntimeAttachedItem();

	if (Attachment.IsEmpty())
	{
		Slot2DurText->SetText(FText::FromString(FString::Printf(TEXT("%s:0/0"), HeaderLabels::WeaponDur)));
		Slot2DurText->SetVisibility(ESlateVisibility::Visible);
		return;
	}

	const int32 Current = Attachment.GetCurrentDurability();
	const int32 Max = Attachment.GetMaxDurability();
	Slot2DurText->SetText(FText::FromString(FString::Printf(TEXT("%s:%d/%d"),
		HeaderLabels::WeaponDur, Current, Max)));
	Slot2DurText->SetVisibility(ESlateVisibility::Visible);
}

void UDurabilityHeaderWidget::HideSlot1()
{
	if (Slot1DurText)
	{
		Slot1DurText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UDurabilityHeaderWidget::HideSlot2()
{
	if (Slot2DurText)
	{
		Slot2DurText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UDurabilityHeaderWidget::BindCrystalManager(UCrystalManager *CrystalMgr)
{
	if (!CrystalMgr)
		return;

	BoundCrystalManager = CrystalMgr;
	CrystalMgr->OnCrystalDurabilityChanged.AddDynamic(this, &UDurabilityHeaderWidget::HandleCrystalDurabilityChanged);
	CrystalMgr->OnCrystalBroken.AddDynamic(this, &UDurabilityHeaderWidget::HandleCrystalBroken);
}

void UDurabilityHeaderWidget::UnbindCrystalManager()
{
	if (UCrystalManager *CrystalMgr = BoundCrystalManager.Get())
	{
		CrystalMgr->OnCrystalDurabilityChanged.RemoveDynamic(this, &UDurabilityHeaderWidget::HandleCrystalDurabilityChanged);
		CrystalMgr->OnCrystalBroken.RemoveDynamic(this, &UDurabilityHeaderWidget::HandleCrystalBroken);
	}

	BoundCrystalManager.Reset();
	BoundActor.Reset();
}

void UDurabilityHeaderWidget::HandleCrystalDurabilityChanged(AActor *Actor, UObject *Holder, int32 NewDurability, int32 MaxDurability)
{
	if (Actor != BoundActor.Get())
		return;

	if (Cast<URingData>(Holder))
	{
		UpdateSlot1FromRing();
		return;
	}

	if (!Cast<UWeaponData>(Holder))
	{
		return;
	}

	ULoadoutComponent *LC = Actor->FindComponentByClass<ULoadoutComponent>();
	bool bHasRingResource = false;
	if (LC)
	{
		const FCombatLoadout &Loadout = LC->GetActiveLoadout();
		auto RingIsUsable = [](const FRingLoadoutEntry &Entry)
		{
			return Entry.IsValid() &&
				   !Entry.RingEntry.AttachedItem.IsEmpty() &&
				   !Entry.RingEntry.AttachedItem.IsBroken();
		};

		for (const FRingLoadoutEntry &Entry : Loadout.RingLoadout)
		{
			if (RingIsUsable(Entry))
			{
				bHasRingResource = true;
				break;
			}
		}

		if (!bHasRingResource && Loadout.HasPrimaryRing() && RingIsUsable(Loadout.PrimaryRing))
		{
			bHasRingResource = true;
		}
	}

	if (bHasRingResource)
	{
		UpdateSlot2FromWeapon();
	}
	else
	{
		UpdateSlot1FromWeapon();
	}
}

void UDurabilityHeaderWidget::HandleCrystalBroken(AActor *Actor, UObject *Holder, FBrokenCrystalPayload Payload)
{
	if (Actor != BoundActor.Get())
		return;

	RefreshForActor(Actor);
}


#include "Debug/UI/LoadoutV6Debug.h"
#include "UI/Menus/LoadoutV6Model.h"
#include "UI/Menus/LoadoutV6SkillsModel.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/SpellPoolConstants.h"
#include "Skills/Definitions/SpellData.h"
#include "WoRLog.h"

namespace
{
	constexpr float LOADOUT_V6_SCREEN_SECONDS = 10.0f;

	// as wor.Loadout.Print (S-63): a party slot number or part of a member's name; empty picks everyone
	bool IsPicked(const FString &Pick, int32 Slot, const FLoadoutScreenMember &Member)
	{
		return Pick.IsEmpty() || (Pick.IsNumeric() ? FCString::Atoi(*Pick) == Slot : Member.Name.ToString().Contains(Pick));
	}

	USpellData *FindSpellAsset(const FString &Name, ESpellElement Element)
	{
		TArray<FAssetData> Assets;
		IAssetRegistry::GetChecked().GetAssetsByClass(USpellData::StaticClass()->GetClassPathName(), Assets, true);
		for (const FAssetData &Asset : Assets)
		{
			if (Asset.AssetName.ToString().Contains(Name))
			{
				USpellData *Spell = Cast<USpellData>(Asset.GetAsset());
				if (Spell && Spell->Element == Element)
				{
					return Spell;
				}
			}
		}
		return nullptr;
	}

	void AddBDPool(UWorld *World, const TArray<FString> &Args)
	{
		const UEnum *Elements = StaticEnum<ESpellElement>();
		const int64 ElementValue = Args.Num() > 0 ? Elements->GetValueByNameString(Args[0]) : INDEX_NONE;
		const ESpellElement Element = static_cast<ESpellElement>(ElementValue);
		if (ElementValue == INDEX_NONE || !UBrokenDarknessManager::CanAbsorbElement(Element) || Element == ESpellElement::Darkness)
		{
			UE_LOG(LogWoRUI, Display, TEXT("[BDAddPool] usage: wor.Debug.BDAddPool <Element> [spell asset name part] [party slot | part of a name]; Element: one a Broken Darkness can absorb, not Darkness"));
			return;
		}
		const FString Pick = Args.Num() > 2 ? Args[2] : FString();
		const TArray<FLoadoutScreenMember> Members = WoRLoadoutScreen::BuildMembers(World);
		for (int32 Slot = 0; Slot < Members.Num(); ++Slot)
		{
			UInventoryComponent *Inventory = nullptr;
			WoRLoadoutScreen::FindMemberLoadout(World, Members[Slot], Inventory);
			const UCharacterDataComponent *Character = Inventory ? Inventory->GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
			if (!IsPicked(Pick, Slot, Members[Slot]) || !Character || !Character->IsBrokenDarkness() || !Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
			{
				continue;
			}
			FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
			FBDElementSpellPool *Pool = Active.BDSpellPools.FindByPredicate([Element](const FBDElementSpellPool &Each) { return Each.Element == Element; });
			if (!Pool)
			{
				Pool = &Active.BDSpellPools.AddDefaulted_GetRef();
				Pool->Element = Element;
			}
			USpellData *Spell = Args.Num() > 1 ? FindSpellAsset(Args[1], Element) : nullptr;
			if (Spell && Pool->Spells.Num() < SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL)
			{
				Pool->Spells.AddUnique(Spell);
			}
			UE_LOG(LogWoRUI, Display, TEXT("[BDAddPool] %s: %s pool %d/%d%s"), *Members[Slot].Name.ToString(), *Elements->GetNameStringByValue(ElementValue), Pool->Spells.Num(),
				   SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL, Args.Num() > 1 && !Spell ? *FString::Printf(TEXT(" (no %s spell named like '%s')"), *Args[0], *Args[1]) : TEXT(""));
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GPrintLoadoutV6Cmd(
		TEXT("wor.Loadout.PrintV6"),
		TEXT("DEBUG (S-58): wor.Loadout.PrintV6 [party slot | part of a name] - each party member's v6 loadout overview as its model builds it (entries, each set, Items, the skills view's tabs, each skills view's grid)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World) { LoadoutV6Debug::PrintOverviews(World, FString::Join(Args, TEXT(" "))); }));

	FAutoConsoleCommandWithWorldAndArgs GBDAddPoolCmd(
		TEXT("wor.Debug.BDAddPool"),
		TEXT("TEST ONLY (S-58): wor.Debug.BDAddPool <Element> [spell asset name part] [party slot | part of a name] - give a Broken Darkness member's active loadout that element's pool (and the spell), to see the v6 pool tabs and D-301 copies."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World) { AddBDPool(World, Args); }));
}

void LoadoutV6Debug::PrintOverviews(UWorld *World, const FString &Pick)
{
	const TArray<FLoadoutScreenMember> Members = WoRLoadoutScreen::BuildMembers(World);
	if (Members.IsEmpty())
	{
		UE_LOG(LogWoRUI, Display, TEXT("[LoadoutV6] no party"));
	}
	for (int32 Slot = 0; Slot < Members.Num(); ++Slot)
	{
		if (!IsPicked(Pick, Slot, Members[Slot]))
		{
			continue;
		}
		const FLoadoutV6MemberPages Pages = WoRLoadoutV6::BuildMemberPages(World, Members[Slot]);
		FString Text = Pages.bFound ? WoRLoadoutV6::GetOverviewString(Pages.Loadout, Pages.Class, Pages.bBrokenDarkness, Pages.Weapons, Pages.Skills)
									: FString(TEXT("no loadout here"));
		// S-58 step 4: each skills view as the screen builds it: the innate list per school or pool, then each entry's list
		const int32 InnateTabs = Pages.bFound ? WoRLoadoutV6::BuildSkillTabs(Pages.Loadout, Pages.Class, Pages.bBrokenDarkness).Num() : 0;
		for (int32 Tab = 0; Tab < InnateTabs; ++Tab)
		{
			Text += TEXT("\nSkills view: ") + WoRLoadoutV6Skills::GetViewString(WoRLoadoutV6Skills::BuildView(World, Members[Slot], Pages, WoRLoadoutV6Skills::INNATE_ENTRY, Tab, 0));
		}
		for (int32 Entry = 0; Pages.bFound && Entry < Pages.Weapons.Entries.Num(); ++Entry)
		{
			if (Pages.Weapons.Entries[Entry].Kind != ELoadoutV2EntryKind::Evolution)
			{
				Text += TEXT("\nSkills view: ") + WoRLoadoutV6Skills::GetViewString(WoRLoadoutV6Skills::BuildView(World, Members[Slot], Pages, Entry, 0, 0));
			}
		}
		const FString Line = FString::Printf(TEXT("slot %d %s:\n%s"), Slot, *Members[Slot].Name.ToString(), *Text);
		UE_LOG(LogWoRUI, Display, TEXT("[LoadoutV6] %s"), *Line);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, LOADOUT_V6_SCREEN_SECONDS, FColor::Cyan, Line);
		}
	}
}

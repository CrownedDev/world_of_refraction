// S-33: the Gate's Starting equipment v5 (docs/Design/screen_mockups/run/gate/kit/v5/BUILD.md), step 1: the model, no UI yet.
// Draws today's start-kit rules (D-288, D-297) in Loadout v6's view structs, so the screen shares v6's look.
// TODO: S-33 later steps: cells buy starting gear, a set's off hand and augments, skills for the whole set (D-293.1).

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "UI/Menus/LoadoutV6Model.h"

namespace WoRGateKitV5
{
	/** Gear and its cells, the entries (a Generic's weapon, a Resonator's rings, a Caster's Innate first), + Add gear, Items with
	 *  their slots, the item rows ("x2 of max 3 · from your inventory"), and + Add item while a slot is free.
	 *  Owned: the member's pouch stacks (a picked item's count is capped by what it owns). InnateElement: a Caster's. */
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6Row> BuildOverviewRows(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick,
																	const TMap<FCrystalId, int32> &Owned);

	/** The lit entry's "In this set" pieces and numbered skills, and the right panel's numbers. Row: a row of BuildOverviewRows. */
	WORLD_OF_REFRACTION_API FLoadoutV6SetView BuildSetView(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick, const FLoadoutV6Row &Row);

	/** The cells the picked gear costs (D-287's gear costs; a start piece has no crystal yet), against LoadoutConstants::LOADOUT_TOTAL_BUDGET. */
	WORLD_OF_REFRACTION_API int32 GetCellsUsed(ECharacterClass Class, const FStartKitPick &Pick);

	/** How many of a picked item the run starts with: its tier cap (StartKitRules::GetStartItemCap), at most what is owned. */
	WORLD_OF_REFRACTION_API int32 GetItemCount(const FCrystalId &Item, const TMap<FCrystalId, int32> &Owned);

	/** S-33 step 2: the old row page's row (UGateKitWidget, WoRGateKit::GetRowKind) for a v5 row, so A lands on the same pick there. */
	WORLD_OF_REFRACTION_API int32 GetOldRow(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row);

	WORLD_OF_REFRACTION_API FString GetOverviewString(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick, const TMap<FCrystalId, int32> &Owned);
}

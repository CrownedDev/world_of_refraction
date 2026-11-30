// RestSpotMenuModel.h
// B-464 (D-182, D-183, D-185, D-186; UIScreens #22, mockups run/rest_spot/): what the rest spot's menu shows, with no
// widget in it, so the specs read it headless. The CommonUI screen that replaces URestSpotWidget draws it (B-464b).
// Short row labels ("Revive boss", "Invite", "Extract"), pending levels as "+1", a currency strip (GE, SE, EE, G, P),
// Extract only at a boss's rest spot. Resting needs no button: the menu opens on "The party is restored."

#pragma once

#include "CoreMinimal.h"

enum class ERestMenuRow : uint8
{
	LevelUp,
	Loadout,
	Inventory,
	ReviveBoss,
	Invite,
	HandOverHost,
	Extract
};

/** What the menu needs to know, copied from the run and the session by whoever opens it. */
struct FRestMenuInput
{
	/** Pillar levels banked and not yet placed, summed over the party (D-183: placing only, never buying). */
	int32 PendingLevels = 0;
	bool bCanReviveBoss = false;
	bool bIsHost = true;
	/** Another player is seated (Hand over host needs one). */
	bool bHasOtherPlayer = false;
	/** D-186: only a rest spot at a boss is an extract point. */
	bool bAtBossRestSpot = false;
};

struct FRestMenuRow
{
	ERestMenuRow Row = ERestMenuRow::LevelUp;
	FText Label;
	/** "+2" on Level up, empty on every other row and when nothing is pending. */
	FText Badge;
};

/** The currency strip, top right: Gear Essence, Skill Essence, Elemental Essence, Gold, Prisms (D-182). */
struct FRestMenuCurrencies
{
	int32 GearEssence = 0;
	int32 SkillEssence = 0;
	int32 ElementalEssence = 0;
	int32 Gold = 0;
	int32 Prisms = 0;
};

namespace WoRRestMenu
{
	/** The rows shown for Input, in display order. */
	TArray<FRestMenuRow> BuildRows(const FRestMenuInput &Input);

	/** "+N" for N > 0, else empty. */
	FText FormatPending(int32 Pending);

	/** The strip as one line: "GE 12  SE 3  EE 40  G 150  P 9". */
	FText BuildCurrencyStrip(const FRestMenuCurrencies &Currencies);

	/** Debug: the rows and the strip as one line, for logs and tests. */
	FString GetRestMenuString(const FRestMenuInput &Input, const FRestMenuCurrencies &Currencies);
}

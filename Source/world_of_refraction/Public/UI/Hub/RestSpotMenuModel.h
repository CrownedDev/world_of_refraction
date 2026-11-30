// D-182, D-183, D-185, D-186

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

struct FRestMenuInput
{
	// D-183
	int32 PendingLevels = 0;
	bool bCanReviveBoss = false;
	bool bIsHost = true;
	bool bHasOtherPlayer = false;
	// D-186
	bool bAtBossRestSpot = false;
};

struct FRestMenuRow
{
	ERestMenuRow Row = ERestMenuRow::LevelUp;
	FText Label;
	FText Badge;
};

// D-182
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
	TArray<FRestMenuRow> BuildRows(const FRestMenuInput &Input);

	FText FormatPending(int32 Pending);

	FText BuildCurrencyStrip(const FRestMenuCurrencies &Currencies);

	FString GetRestMenuString(const FRestMenuInput &Input, const FRestMenuCurrencies &Currencies);
}

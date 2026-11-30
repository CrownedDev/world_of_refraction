// D-200, D-181, Q-458, Q-628

#pragma once

#include "CoreMinimal.h"
#include "Combat/Grid/ECombatRow.h"

class UParty;
class UWorld;
struct FLoadoutV2SkillsPage;
struct FLoadoutV2WeaponsPage;

struct FPartyScreenMember
{
	FText Name;
	FText ClassName;
	FText PlayedBy;
	FText StartLine;
	FText StartValue;
	FText FieldSkillLine;
	FText GuardLine;
	int32 HP = 0;
	int32 MaxHP = 0;
	int32 EP = 0;
	int32 MaxEP = 0;
	int32 Mind = 0;
	int32 Body = 0;
	int32 Spirit = 0;
	FText Weapon;
	bool bLeader = false;
	bool bAISeat = false;
	bool bFallen = false;
	bool bHasCell = false;
	ECombatRow Row = ECombatRow::Middle;
	int32 Column = 0;
};

struct FPartyScreenPage
{
	FText Title;
	FText Subtitle;
	TArray<FPartyScreenMember> Members;
	// Q-628
	FText InviteStatus;
};

struct FPartyScreenLoadoutEntry
{
	FText Name;
	FText TypeLine;
	FText SkillsLine;
};

struct FPartyScreenLoadout
{
	FText Title;
	TArray<FPartyScreenLoadoutEntry> Entries;
};

namespace WoRPartyScreen
{
	WORLD_OF_REFRACTION_API FPartyScreenPage BuildPage(const UParty *Party, bool bHosting);

	WORLD_OF_REFRACTION_API FPartyScreenPage BuildPage(UWorld *World);

	WORLD_OF_REFRACTION_API void GetNextCell(bool bHasCell, ECombatRow Row, int32 Column, ECombatRow &OutRow, int32 &OutColumn);

	WORLD_OF_REFRACTION_API FText ToggleSeat(UWorld *World, int32 SlotIndex);

	WORLD_OF_REFRACTION_API void MoveOnGrid(UWorld *World, int32 SlotIndex);

	WORLD_OF_REFRACTION_API FPartyScreenLoadout BuildLoadout(const FText &Title, const FLoadoutV2WeaponsPage &Weapons, const FLoadoutV2SkillsPage &Skills);

	WORLD_OF_REFRACTION_API FPartyScreenLoadout BuildLoadout(UWorld *World, int32 SlotIndex);

	WORLD_OF_REFRACTION_API FText Dismiss(UWorld *World, int32 SlotIndex);

	WORLD_OF_REFRACTION_API FString GetPartyScreenString(UWorld *World);
}

// RecruitCard.h
// B-471 (D-179; UIScreens.md #29, mockup hub/hud/3_recruit_card.png), first part: the recruit card's model. A character
// met in a trial offers to join for this run; the card says who they are, the rule in one line, who plays them (NPC or
// Player) and, with a full party, which NPC can step out. A real player is never swapped out; if every other slot is a
// player the offer is refused. The leader's slot (yours) never steps out. The card's widget is B-471b.

#pragma once

#include "CoreMinimal.h"

struct FPartyMember;
class UCharacterData;

enum class ERecruitPlayedBy : uint8
{
	NPC,
	Player
};

struct FRecruitStepOutChoice
{
	int32 SlotIndex = INDEX_NONE;
	FText Name;
};

struct FRecruitCard
{
	FText Name;
	FText ClassName;
	// D-026
	FText RuleLine;
	// D-150
	ERecruitPlayedBy PlayedBy = ERecruitPlayedBy::NPC;
	FText PlayedByText;
	bool bPartyFull = false;
	TArray<FRecruitStepOutChoice> StepOut;
	FText Refusal;
};

namespace WoRRecruitCard
{
	WORLD_OF_REFRACTION_API FText GetPlayedByText(ERecruitPlayedBy PlayedBy);

	WORLD_OF_REFRACTION_API FRecruitCard Build(const UCharacterData *Recruit, const TArray<FPartyMember> &Members,
											   TFunctionRef<bool(int32 SlotIndex)> IsPlayerSlot);

	WORLD_OF_REFRACTION_API FString GetCardString(const FRecruitCard &Card);
}

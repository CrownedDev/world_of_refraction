// D-179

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

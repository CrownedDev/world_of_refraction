
#pragma once

#include "CoreMinimal.h"
#include "Combat/Actions/ActionPipsRules.h"

// Q-170b
enum class EActionCostState : uint8
{
	Affordable,
	NeedsMore,
	AboveMax
};

namespace ActionPipsText
{
	constexpr int32 MAX_PIPS_SHOWN = 8;

	WORLD_OF_REFRACTION_API EActionCostState GetCostState(int32 Cost, int32 CurrentActions, int32 MaxActions);

	WORLD_OF_REFRACTION_API FText GetCostRefusedReason(int32 Cost, int32 CurrentActions, int32 MaxActions);

	WORLD_OF_REFRACTION_API FText WithCost(const FText &Label, int32 Cost);

	WORLD_OF_REFRACTION_API FText MakePips(int32 CurrentActions, int32 MaxActions);

	WORLD_OF_REFRACTION_API int32 GetBonusActions(int32 CurrentActions, int32 MaxActions);

	// D-282
	// OBSOLETE and ignored (kept so callers stay until PIE).
	WORLD_OF_REFRACTION_API FText MakeMaxActionsText(int32 MaxActions, int32 ActionPointProgress);

	// D-282
	WORLD_OF_REFRACTION_API FText MakeMaxActionsSourceText(int32 MaxActionsBase, int32 Capacity, int32 ReflexPoints);

	// D-254
	WORLD_OF_REFRACTION_API FText MakeActionsLine(int32 CurrentActions, int32 MaxActions, int32 ActionPointProgress, int32 SkillsUsed = 0);

	// D-254, D-259, Q-170j
	WORLD_OF_REFRACTION_API FText MakeCardActionsLine(int32 CurrentActions, int32 MaxActions, int32 SkillsUsed = 0);

	// Q-170j
	WORLD_OF_REFRACTION_API FText MakeSkillsUsedText(int32 SkillsUsed);

	// D-282
	WORLD_OF_REFRACTION_API FText MakeUtilityUsedText(int32 UtilityUsed);

	WORLD_OF_REFRACTION_API FText MakeActTabLine(int32 CurrentActions, int32 MaxActions, int32 StoneTurnsCounted = 0, int32 StoneEveryTurns = 0);

	// D-282
	WORLD_OF_REFRACTION_API FText GetCategoryRefusedReason(EWoRActionCategory Category, const FWoRTurnActionUse &Use);

	// D-282
	WORLD_OF_REFRACTION_API FText GetPositionRefusedReason(const FWoRTurnActionUse &Use);

	// D-282
	WORLD_OF_REFRACTION_API FText GetActionRefusedReason(EWoRActionCategory Category, bool bFlee, int32 Cost, int32 CurrentActions,
														 int32 MaxActions, const FWoRTurnActionUse &Use);

	// D-282
	WORLD_OF_REFRACTION_API FText GetFleeRefusedReason(int32 CurrentActions, int32 MaxActions);

	// D-282
	WORLD_OF_REFRACTION_API FText GetDefendEndsTurnText();

	WORLD_OF_REFRACTION_API FText GetEndTurnDescription();

	WORLD_OF_REFRACTION_API bool ShouldShowEndTurnButton(const UObject *Context);
}

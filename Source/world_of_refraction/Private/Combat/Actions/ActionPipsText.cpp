// ActionPipsText.cpp

#include "Combat/Actions/ActionPipsText.h"

#include "Combat/Actions/ActionPipsRules.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Save/SaveSubsystem.h"
#include "Equipment/Crystals/CrystalType.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "ActionPips"

EActionCostState ActionPipsText::GetCostState(int32 Cost, int32 CurrentActions, int32 MaxActions)
{
	if (ActionPipsRules::IsCostAboveMax(Cost, MaxActions))
	{
		return EActionCostState::AboveMax;
	}
	if (!ActionPipsRules::CanAfford(Cost, CurrentActions))
	{
		return EActionCostState::NeedsMore;
	}
	return EActionCostState::Affordable;
}

FText ActionPipsText::GetCostRefusedReason(int32 Cost, int32 CurrentActions, int32 MaxActions)
{
	switch (GetCostState(Cost, CurrentActions, MaxActions))
	{
	case EActionCostState::AboveMax:
		return LOCTEXT("CostAboveMax", "Costs more actions than you can hold.");
	case EActionCostState::NeedsMore:
		return FText::Format(LOCTEXT("CostNeeds", "Needs {0} {0}|plural(one=action,other=actions)."), Cost);
	default:
		return FText::GetEmpty();
	}
}

FText ActionPipsText::WithCost(const FText &Label, int32 Cost)
{
	if (Cost <= 0)
	{
		return Label;
	}
	return FText::Format(LOCTEXT("LabelWithCost", "{0} ({1} {1}|plural(one=action,other=actions))"), Label, Cost);
}

FText ActionPipsText::MakePips(int32 CurrentActions, int32 MaxActions)
{
	const int32 Filled = FMath::Max(0, CurrentActions);
	const int32 Slots = FMath::Max(Filled, FMath::Max(0, MaxActions));
	if (Slots > MAX_PIPS_SHOWN)
	{
		return FText::GetEmpty();
	}
	// Symbols, not words: nothing to translate.
	const FText FilledPip = FText::AsCultureInvariant(TEXT("●"));
	const FText EmptyPip = FText::AsCultureInvariant(TEXT("○"));
	const FText BonusPip = FText::AsCultureInvariant(TEXT("◆"));
	const int32 BankedUpToMax = Filled - GetBonusActions(CurrentActions, MaxActions);
	TArray<FText> Pips;
	for (int32 Index = 0; Index < Slots; ++Index)
	{
		Pips.Add(Index < BankedUpToMax ? FilledPip : Index < Filled ? BonusPip : EmptyPip);
	}
	return FText::Join(FText::GetEmpty(), Pips);
}

int32 ActionPipsText::GetBonusActions(int32 CurrentActions, int32 MaxActions)
{
	return FMath::Max(0, CurrentActions - FMath::Max(0, MaxActions));
}

FText ActionPipsText::MakeMaxActionsText(int32 MaxActions, int32 /*ActionPointProgress: OBSOLETE, B-645*/)
{
	return FText::Format(LOCTEXT("MaxAtCap", "Max {0}"), FText::AsNumber(MaxActions));
}

FText ActionPipsText::MakeMaxActionsSourceText(int32 MaxActionsBase, int32 Capacity, int32 ReflexPoints)
{
	const int32 Next = ActionPipsRules::NextReflexThreshold(ReflexPoints);
	if (MaxActionsBase < Capacity && Next != INDEX_NONE)
	{
		return FText::Format(LOCTEXT("MaxActionsSourceFilling", "Actions {0}/{1} (Reflex {2}/{3} to the next)"), FText::AsNumber(MaxActionsBase),
							 FText::AsNumber(Capacity), FText::AsNumber(ReflexPoints), FText::AsNumber(Next));
	}
	return FText::Format(LOCTEXT("MaxActionsSourceFull", "Actions {0}/{1}"), FText::AsNumber(MaxActionsBase), FText::AsNumber(Capacity));
}

FText ActionPipsText::MakeSkillsUsedText(int32 SkillsUsed)
{
	return FText::Format(LOCTEXT("SkillsUsed", "Skills {0}/{1}"), FText::AsNumber(FMath::Max(0, SkillsUsed)),
						 FText::AsNumber(ActionPipsConstants::SKILLS_PER_TURN_MAX));
}

FText ActionPipsText::MakeActionsLine(int32 CurrentActions, int32 MaxActions, int32 ActionPointProgress, int32 SkillsUsed)
{
	const FText Pips = MakePips(CurrentActions, MaxActions);
	const FText MaxText = MakeMaxActionsText(MaxActions, ActionPointProgress);
	const FText Count = FText::AsNumber(FMath::Max(0, CurrentActions));
	const FText BaseLine = Pips.IsEmpty()
						   ? FText::Format(LOCTEXT("ActionsLineNoPips", "{0} {1} · {2}"), WoRGameNames::GetActionsWord(), Count, MaxText)
						   : FText::Format(LOCTEXT("ActionsLine", "{0} {1} {2} · {3}"), WoRGameNames::GetActionsWord(), Pips, Count, MaxText);
	const FText Line = SkillsUsed > 0 ? FText::Format(LOCTEXT("ActionsLineSkills", "{0} · {1}"), BaseLine, MakeSkillsUsedText(SkillsUsed)) : BaseLine;
	const int32 Bonus = GetBonusActions(CurrentActions, MaxActions);
	if (Bonus == 0)
	{
		return Line;
	}
	return FText::Format(LOCTEXT("ActionsLineBonus", "{0} · {1} bonus, lost at turn end"), Line, FText::AsNumber(Bonus));
}

FText ActionPipsText::MakeCardActionsLine(int32 CurrentActions, int32 MaxActions, int32 SkillsUsed)
{
	const FText Pips = MakePips(CurrentActions, MaxActions);
	const FText BaseLine = Pips.IsEmpty() ? FText::Format(LOCTEXT("CardActionsNumber", "Act: {0}/{1}"), FText::AsNumber(FMath::Max(0, CurrentActions)),
														  FText::AsNumber(FMath::Max(0, MaxActions)))
										  : FText::Format(LOCTEXT("CardActionsPips", "Act: {0}"), Pips);
	return SkillsUsed > 0 ? FText::Format(LOCTEXT("ActionsLineSkills", "{0} · {1}"), BaseLine, MakeSkillsUsedText(SkillsUsed)) : BaseLine;
}

FText ActionPipsText::MakeUtilityUsedText(int32 UtilityUsed)
{
	return FText::Format(LOCTEXT("UtilityUsed", "Utility {0}/{1}"), FText::AsNumber(FMath::Max(0, UtilityUsed)),
						 FText::AsNumber(ActionPipsConstants::UTILITY_PER_TURN_MAX));
}

FText ActionPipsText::MakeActTabLine(int32 CurrentActions, int32 MaxActions, const FWoRTurnActionUse &Use, int32 StoneTurnsCounted,
									 int32 StoneEveryTurns)
{
	const FText Pips = MakePips(CurrentActions, MaxActions);
	const FText Count = FText::Format(LOCTEXT("ActTabCount", "{0}/{1}"), FText::AsNumber(FMath::Max(0, CurrentActions)),
									  FText::AsNumber(FMath::Max(0, MaxActions)));
	const FText Bank = Pips.IsEmpty() ? FText::Format(LOCTEXT("ActTabBankNumber", "Act: {0}"), Count)
									  : FText::Format(LOCTEXT("ActTabBank", "Act: {0} {1}"), Pips, Count);
	const FText Line = FText::Format(LOCTEXT("ActTabLine", "{0} · {1} · {2}"), Bank, MakeSkillsUsedText(Use.Skills),
									 MakeUtilityUsedText(Use.Utility));
	if (StoneEveryTurns <= 0)
	{
		return Line;
	}
	return FText::Format(LOCTEXT("ActTabStone", "{0} · {1} {2}/{3}"), Line, WoRGameNames::GetCrystalTypeName(ECrystalType::ActionStone),
						 FText::AsNumber(FMath::Clamp(StoneTurnsCounted, 0, StoneEveryTurns)), FText::AsNumber(StoneEveryTurns));
}

FText ActionPipsText::GetCategoryRefusedReason(EWoRActionCategory Category, const FWoRTurnActionUse &Use)
{
	if (ActionPipsRules::CanUseCategory(Category, Use))
	{
		return FText::GetEmpty();
	}
	switch (Category)
	{
	case EWoRActionCategory::Skill:
		return FText::Format(LOCTEXT("SkillsLimit", "{0} used this turn."), MakeSkillsUsedText(Use.Skills));
	case EWoRActionCategory::Utility:
		return FText::Format(LOCTEXT("UtilityLimit", "{0} used this turn."), MakeUtilityUsedText(Use.Utility));
	case EWoRActionCategory::Defend:
		return LOCTEXT("DefendLimit", "Defend is once a turn.");
	default:
		return FText::GetEmpty();
	}
}

FText ActionPipsText::GetActionRefusedReason(EWoRActionCategory Category, bool bFlee, int32 Cost, int32 CurrentActions,
											 int32 MaxActions, const FWoRTurnActionUse &Use)
{
	FText Reason = GetCategoryRefusedReason(Category, Use);
	if (Reason.IsEmpty() && bFlee)
	{
		Reason = GetFleeRefusedReason(CurrentActions, MaxActions);
	}
	return Reason.IsEmpty() ? GetCostRefusedReason(Cost, CurrentActions, MaxActions) : Reason;
}

FText ActionPipsText::GetPositionRefusedReason(const FWoRTurnActionUse &Use)
{
	if (Use.bMoved)
	{
		return LOCTEXT("PositionLimit", "Already moved this turn.");
	}
	return GetCategoryRefusedReason(EWoRActionCategory::Utility, Use);
}

FText ActionPipsText::GetFleeRefusedReason(int32 CurrentActions, int32 MaxActions)
{
	if (ActionPipsRules::CanFlee(CurrentActions, MaxActions))
	{
		return FText::GetEmpty();
	}
	return FText::Format(LOCTEXT("FleeNeedsFullBank", "Flee needs a full bank ({0}/{1})."), FText::AsNumber(FMath::Max(0, CurrentActions)),
						 FText::AsNumber(FMath::Max(0, MaxActions)));
}

FText ActionPipsText::GetDefendEndsTurnText()
{
	return FText::Format(LOCTEXT("DefendCostOnceATurn", "Costs {0} {0}|plural(one=action,other=actions), once a turn; your turn ends only at 0 actions."),
						 ActionPipsConstants::DEFEND_COST);
}

FText ActionPipsText::GetEndTurnDescription()
{
	return LOCTEXT("EndTurnDescriptionUpToMax", "Ends your turn; the actions left stay banked, up to Max.");
}

bool ActionPipsText::ShouldShowEndTurnButton(const UObject *Context)
{
	const UWorld *World = Context ? Context->GetWorld() : nullptr;
	const UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	const USaveSubsystem *Save = GameInstance ? GameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
	return !Save || !Save->IsEndTurnButtonHidden();
}

#undef LOCTEXT_NAMESPACE

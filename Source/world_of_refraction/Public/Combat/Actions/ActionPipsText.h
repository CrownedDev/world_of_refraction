// ActionPipsText.h
// B-170e (ActionPips.md §3.5, Q-170e2): what the player sees of banked actions, as FText from plain numbers, so specs
// check it headless (WoR.Combat.ActionPipsText). The placeholder battle HUD's party cards (UBattleHUDWidget) show the
// pips and Max Actions line; the command menu (UCombatCommandMenuSubsystem) shows each skill, spell and item's cost
// and greys one the character can't pay; the orchestrator refuses with the same reason (GetActionCostRefusedReason).
// The numbers themselves are ActionPipsRules (B-170a / B-170c).

#pragma once

#include "CoreMinimal.h"
#include "Combat/Actions/ActionPipsRules.h"

/** Whether a character can pay an action cost now (B-170c's two refusals, Q-170b). */
enum class EActionCostState : uint8
{
	Affordable,
	/** Above the bank now; banking more turns pays it. */
	NeedsMore,
	/** Above Max Actions: never payable, so the skill is unusable. */
	AboveMax
};

namespace ActionPipsText
{
	/** Pips drawn on one line at most; a bank past it (gains past Max) shows the number only. A display bound,
	 *  not a rule: Max Actions stops at ActionPipsConstants::MAX_ACTIONS_CAP. */
	constexpr int32 MAX_PIPS_SHOWN = 8;

	/** AboveMax first (it can never be paid), then NeedsMore, else Affordable. A cost of 0 is always Affordable. */
	WORLD_OF_REFRACTION_API EActionCostState GetCostState(int32 Cost, int32 CurrentActions, int32 MaxActions);

	/** The greyed button's reason, empty when Affordable: "Costs more actions than you can hold." or
	 *  "Needs 2 actions.". */
	WORLD_OF_REFRACTION_API FText GetCostRefusedReason(int32 Cost, int32 CurrentActions, int32 MaxActions);

	/** "Fireball (2 actions)": a skill, spell or item button's label with its cost (Expedition 33 shows every
	 *  skill's AP cost). Label alone for a cost of 0. */
	WORLD_OF_REFRACTION_API FText WithCost(const FText &Label, int32 Cost);

	/** Filled pips for the bank, empty ones up to Max: 2 of 3 -> "●●○". Actions past Max (a gain, or a lowered Max)
	 *  are bonus pips, drawn apart because they are lost at the end of the holder's turn (Q-170f2, Q-170f3, Crown):
	 *  4 with Max 3 -> "●●●◆". Empty when either side passes MAX_PIPS_SHOWN. */
	WORLD_OF_REFRACTION_API FText MakePips(int32 CurrentActions, int32 MaxActions);

	/** How many banked actions are bonus actions (above Max, lost at the holder's turn end); 0 at or below Max. */
	WORLD_OF_REFRACTION_API int32 GetBonusActions(int32 CurrentActions, int32 MaxActions);

	/** "Max 4". B-645 (D-282): Reflex sets Max, so the action-point progress is no longer shown; ActionPointProgress is
	 *  OBSOLETE and ignored (kept so callers stay until PIE). */
	WORLD_OF_REFRACTION_API FText MakeMaxActionsText(int32 MaxActions, int32 ActionPointProgress);

	/** B-645 (D-282 final): where Max comes from, for inspect and the character sheet: "Actions 2/4 (Reflex 14/20 to
	 *  the next)": Max before buffs / the Body capacity, and the Reflex points / the next threshold while Max is below
	 *  the capacity; "Actions 4/4" at the capacity. */
	WORLD_OF_REFRACTION_API FText MakeMaxActionsSourceText(int32 MaxActionsBase, int32 Capacity, int32 ReflexPoints);

	/** The full line, shown when a party card is inspected (D-254; it was the card's line until B-581):
	 *  "Actions ●●○ 2 · Max 3 (+75/100)" (the pips, then the number, as the deckbuilder's "ACT 2"). With bonus actions
	 *  it says they expire: "Actions ●●●◆ 4 · Max 3 (+75/100) · 1 bonus, lost at turn end". */
	WORLD_OF_REFRACTION_API FText MakeActionsLine(int32 CurrentActions, int32 MaxActions, int32 ActionPointProgress, int32 SkillsUsed = 0);

	/** D-254 / D-259: the fight card's short line, pips and no numbers (MakePips): "Act: ●●○"; one ◆ per action above
	 *  Max (Q-170f3): "Act: ●●●◆". Too many pips to draw (MAX_PIPS_SHOWN): the number, "Act: 9/3". Once a skill is used
	 *  the limit joins it (Q-170j): "Act: ●○○ · Skills 2/3". The rest is MakeActionsLine, in inspect. */
	WORLD_OF_REFRACTION_API FText MakeCardActionsLine(int32 CurrentActions, int32 MaxActions, int32 SkillsUsed = 0);

	/** Q-170j (Crown, 2026-11-12): "Skills 2/3", the turn's skills against SKILLS_PER_TURN_MAX. The card line adds it
	 *  while the holder has used one this turn (the limit is shown, never hidden). */
	WORLD_OF_REFRACTION_API FText MakeSkillsUsedText(int32 SkillsUsed);

	/** B-645 (D-282): "Utility 1/2", the turn's Utility actions against UTILITY_PER_TURN_MAX. */
	WORLD_OF_REFRACTION_API FText MakeUtilityUsedText(int32 UtilityUsed);

	/** B-651 (Crown): the Act tab's line, the actions only: "Act 2/4" (have / max), and with an Action Stone in hand
	 *  its countdown, " · Action Stone 1/3" (StoneEveryTurns 0: none). The Skills / Utility limits show in the
	 *  refusals (GetCategoryRefusedReason) and Intel, not here (was B-645's "· Skills 1/2 · Utility 0/2"). */
	WORLD_OF_REFRACTION_API FText MakeActTabLine(int32 CurrentActions, int32 MaxActions, int32 StoneTurnsCounted = 0, int32 StoneEveryTurns = 0);

	/** B-645 (D-282): why a greyed row can't be used this turn, empty when its category still fits:
	 *  "Skills 2/2 used this turn.", "Utility 2/2 used this turn.", "Defend is once a turn.". */
	WORLD_OF_REFRACTION_API FText GetCategoryRefusedReason(EWoRActionCategory Category, const FWoRTurnActionUse &Use);

	/** B-645 (D-282): Position (a row move): "Already moved this turn." or the Utility limit; empty when it fits. */
	WORLD_OF_REFRACTION_API FText GetPositionRefusedReason(const FWoRTurnActionUse &Use);

	/** B-645 (D-282): the one reason an action is refused or its row greyed, empty when it can go: the category's
	 *  limit first, then Flee's full bank, then the cost (GetCostRefusedReason). The orchestrator refuses with it and the
	 *  command menu greys with it. */
	WORLD_OF_REFRACTION_API FText GetActionRefusedReason(EWoRActionCategory Category, bool bFlee, int32 Cost, int32 CurrentActions,
														 int32 MaxActions, const FWoRTurnActionUse &Use);

	/** B-645 (D-282): "Flee needs a full bank (2/4).", empty at a full bank. */
	WORLD_OF_REFRACTION_API FText GetFleeRefusedReason(int32 CurrentActions, int32 MaxActions);

	/** Defend's tooltip (B-645, D-282): "Costs 1 action, once a turn; your turn ends only at 0 actions." */
	WORLD_OF_REFRACTION_API FText GetDefendEndsTurnText();

	/** End Turn's tooltip: "Ends your turn; the actions left stay banked, up to Max." (B-645: bonus actions above Max
	 *  are lost at turn end). */
	WORLD_OF_REFRACTION_API FText GetEndTurnDescription();

	/** B-170e (Crown, 2026-11-12): the main menu shows End Turn unless this machine's player hid it
	 *  (USaveSubsystem::IsEndTurnButtonHidden, default shown). Hidden, the turn still ends at 0 actions and on Defend.
	 *  B-170h2: every fight banks actions (the old speed timeline is gone). */
	WORLD_OF_REFRACTION_API bool ShouldShowEndTurnButton(const UObject *Context);
}

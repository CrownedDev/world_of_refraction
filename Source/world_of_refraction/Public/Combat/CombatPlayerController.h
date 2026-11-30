// CombatPlayerController.h
// Player controller for turn-based combat. Owns the REAL-TIME defense input
// (block / parry / dodge) via Enhanced Input. Turn-based action selection is
// handled by UCombatCommandMenuSubsystem + the orchestrator.
//
// B-229 (co-op): the controller is where a player's inputs reach the server. A defense press
// and a confirmed menu pick (with its infusion commit) go through RequestDefenseInput /
// RequestMenuPick: on authority (host, standalone) they run HandleDefenseInput / HandleMenuPick
// directly, as before; on a client they are sent by Server RPC and the server runs the same
// Handle function, which checks the sender controls the character (ControlsActor).
// Debug: GetInputDebugString, `wor.Net.PrintInputs`.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "UI/Combat/PieMenuButtonData.h"
#include "Combat/Actions/CombatPickRequest.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/EDefenseDirection.h"
#include "Combat/Grid/ECombatRow.h"
#include "CombatPlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
struct FInputActionInstance;
class UDefenseSystem;
class ACombatOrchestrator;
class UBattleHUDWidget;
class UBattleCommandMenuWidget;
class UCombatCommandMenuSubsystem;

/** B-229: what the server did with one player input. */
UENUM()
enum class ECombatInputVerdict : uint8
{
	Accepted,
	/** The pick names no character, or no defense window is open for a player-driven character. */
	NoActor,
	/** The sender doesn't control that character (ACombatPlayerController::ControlsActor). */
	NotControlled,
	/** No fight in progress. */
	NoCombat,
	/** The character doesn't have the turn. */
	NotTheirTurn,
	/** An action is still running. */
	Busy,
	/** B-229 review: a client picked a spell or ability its character's loadout doesn't offer. */
	NotOffered
};

/** B-232c: a free command-menu step (no turn spent): the server runs it for the member it is about. */
UENUM()
enum class ECombatFreeCommand : uint8
{
	SwitchWeapon,
	SwitchAdapter,
	MoveRowForward, // OBSOLETE (B-588): the menu sends MoveTo* now; kept until PIE
	MoveRowBack,	// OBSOLETE (B-588)
	/** D-026: the member goes to the AI for the rest of the fight. */
	HandToAI,
	/** B-588 (D-263): Position: move to that row. */
	MoveToFront,
	MoveToMiddle,
	MoveToBack,
	MAX UMETA(Hidden)
};

namespace CombatFreeCommands
{
	/** B-588: the Position command that moves to Row. */
	inline ECombatFreeCommand MoveTo(ECombatRow Row)
	{
		return Row == ECombatRow::Front ? ECombatFreeCommand::MoveToFront
			   : Row == ECombatRow::Back ? ECombatFreeCommand::MoveToBack
										 : ECombatFreeCommand::MoveToMiddle;
	}

	/** B-588: the row a Position command moves to; false for any other command. */
	inline bool GetMoveToRow(ECombatFreeCommand Command, ECombatRow &OutRow)
	{
		switch (Command)
		{
		case ECombatFreeCommand::MoveToFront:
			OutRow = ECombatRow::Front;
			return true;
		case ECombatFreeCommand::MoveToMiddle:
			OutRow = ECombatRow::Middle;
			return true;
		case ECombatFreeCommand::MoveToBack:
			OutRow = ECombatRow::Back;
			return true;
		default:
			return false;
		}
	}
}

/** B-229: one input the server handled, for the debug log. */
struct FCombatInputRecord
{
	FString Description;
	ECombatInputVerdict Verdict = ECombatInputVerdict::Accepted;
	/** Arrived by Server RPC (a client's input), not from this machine. */
	bool bFromClient = false;
	double ServerTime = 0.0;
};

/** B-093 / B-391: one combat menu key, built in code with fixed keys (D-063; one row each in docs/Design/InputMap.md).
 *  It presses the menu button of its category (UCombatCommandMenuSubsystem::PressMenuKey). */
struct FCombatMenuKey
{
	FName ActionName;
	EPieMenuCategory Category = EPieMenuCategory::None;
	FKey Keyboard;
	/** EKeys::Invalid: keyboard only. */
	FKey Gamepad;
};

/** B-582c (D-269): what a battle-menu navigation key does to the new HUD's UBattleCommandMenuWidget. */
enum class EBattleMenuNav : uint8
{
	RowUp,
	RowDown,
	Forward, // E since D-281 (was D)
	Left,	 // B-644 (D-281): A, along a chip line or the field's targets
	Right,	 // B-644 (D-281): D
	TargetSide, // B-436d (Q-436d): F / RT, in an Anyone skill's single-target pick only: enemies <-> allies
	// B-657 (Q-657): the pad, past the main menu and the Position picker only (there the D-pad and A are their keys).
	PadRowUp,	// D-pad / left stick Up: RowUp (in a single-target pick the previous target, as D-270's D-pad Up was)
	PadRowDown, // D-pad / left stick Down
	PadLeft,	// D-pad Left: Left
	PadRight,	// D-pad Right: Right
	PadAccept,	// A: Forward; on the main menu and in the Position picker, the Attack key (Attack, Front row)
};

UCLASS()
class WORLD_OF_REFRACTION_API ACombatPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** B-582c (D-269): a fight never takes move input, so WASD (the menu keys) can't walk the possessed leader or its
	 *  camera, whatever its pawn Blueprint maps. An override, as possession resets the ignore counter (ClientRestart). */
	virtual bool IsMoveInputIgnored() const override { return true; }

	/** B-582c QA (D-270): after the engine's handling, a left click on the game view picks the fighter under the
	 *  pointer (UBattleHUDWidget::PickFighterUnderPointer). */
	virtual bool InputKey(const FInputKeyEventArgs &Params) override;

	/** Debug (wor.Debug.HitUnderCursor): what Point (viewport pixels; null: the pointer) hits, by the engine's trace and
	 *  by the battle HUD's screen pick. */
	FString GetPointerHitString(const FVector2D *Point) const;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ========================================
	// INPUT ASSETS (assign in Blueprint / editor)
	// ========================================

	/** Combat input mapping context — added at priority 0 in BeginPlay. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> CombatMappingContext;

	/** The Guard input (D-084, D-135). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Defense")
	TObjectPtr<UInputAction> BlockAction;

	/** OBSOLETE (B-343, D-135): no longer bound; kept so the Blueprint default isn't lost before the editor step
	 *  removes IA_Parry. Delete in the D-124 sweep. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Defense")
	TObjectPtr<UInputAction> ParryAction;

	/** The Dodge input (D-135: one Dodge; the property keeps its old name so the Blueprint default stays).
	 *  TODO: rename DodgeLeftAction to DodgeAction in the D-124 sweep (an editor step: the Blueprint default moves with it). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Defense")
	TObjectPtr<UInputAction> DodgeLeftAction;

	/** OBSOLETE (B-343, D-135): no longer bound (no left / right split). Delete in the D-124 sweep. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Defense")
	TObjectPtr<UInputAction> DodgeRightAction;

	// ========================================
	// MENU KEYS (B-093, Q-093) — built in code, fixed keys (D-063)
	// ========================================
	// Defend, the infusion source and the infusion level press the command menu's own
	// buttons (UCombatCommandMenuSubsystem::PressMenuKey), so they follow the menu's rules.

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MenuKeysContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DefendAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InfusionAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InfusionLevelAction;

	/** B-391: the main-menu category keys (Attack, Skills, Spells, Items, Flee, switches); CategoryKeyCategories[i] is
	 *  what CategoryKeyActions[i] presses. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> CategoryKeyActions;

	TArray<EPieMenuCategory> CategoryKeyCategories;


	/** B-406b (Q-406b): skips a boss cinematic on this machine (Tab / Menu). */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SkipCinematicAction;

	/** B-586 (D-261): Intel open / close (V / R3) and its tabs (Q / E, LB / RB), in the same context. */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> IntelDetailsAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> IntelTabPrevAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> IntelTabNextAction;

	/** B-582b (D-267): Enter and Space, confirming the highlighted target in a target picker. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> ConfirmActions;
	void OnConfirmKey(const FInputActionValue &Value);

	/** B-582c (D-269): W / S move the lit row, D presses it (forward); MenuNavKinds[i] is what MenuNavActions[i] does.
	 *  A (back) is a Back row in GetMenuKeys. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> MenuNavActions;
	TArray<EBattleMenuNav> MenuNavKinds;
	void OnMenuNavKey(const FInputActionInstance &Instance);

	/** Creates the menu-key actions (and the cinematic skip) and their mapping context once. */
	void BuildMenuKeys();

	void OnIntelDetailsPressed(const FInputActionValue &Value);
	void OnIntelDetailsReleased(const FInputActionValue &Value);
	void OnIntelDetailsHeld();

	/** B-587 (D-262): tells a tap of V / R3 from a hold, which closes Intel. */
	FTimerHandle IntelHoldTimer;
	bool bIntelHoldFired = false;
	void OnIntelTabPrev(const FInputActionValue &Value);
	void OnIntelTabNext(const FInputActionValue &Value);

	/** B-586: this machine's new battle HUD in the running fight; null with the old HUD or no fight. */
	UBattleHUDWidget *FindBattleHUD() const;

	// ========================================
	// DEFENSE INPUT HANDLERS
	// ========================================

	void OnBlock(const FInputActionValue &Value);
	void OnDodge(const FInputActionValue &Value);

	void OnDefend(const FInputActionValue &Value);
	void OnInfusion(const FInputActionValue &Value);
	void OnInfusionLevel(const FInputActionValue &Value);
	void OnSkipCinematic(const FInputActionValue &Value);

	/** B-391: any category key; the pressed action says which category. */
	void OnCategoryKey(const FInputActionInstance &Instance);

	/** Routes a menu key to the command menu; only the local player's keys count. */
	void PressMenuKey(EPieMenuCategory Category);

public:
	/** Debug: each menu key's action, keyboard key and gamepad button. */
	static FString GetMenuKeysString();

	/** B-391: every combat menu key (the HUD's command menu prints their hints from this one list). */
	static const TArray<FCombatMenuKey> &GetMenuKeys();
	/** B-657 (Q-657): what a battle-menu navigation key does to the new HUD's MenuView once it is let through (Intel and a
	 *  Guard / Dodge window stand it down first, OnMenuNavKey). False when nothing happened. */
	static bool PressMenuNav(UBattleCommandMenuWidget *MenuView, UCombatCommandMenuSubsystem *Menu, EBattleMenuNav Nav);
	/** B-657: the pad button BuildMenuKeys maps on Binding's action; invalid for none. The Attack row's A is its hint only:
	 *  the pad's A is IA_Combat_MenuForwardPad, so one press is one action. */
	static FKey GetMappedGamepad(const FCombatMenuKey &Binding);
	/** B-406b (Q-406b): ends the boss cinematic playing in WorldContext's fight on this machine (the director's
	 *  FinishBossCinematic: HUD back, then turn 1 or the held request goes on). True if one was playing. Local only:
	 *  on a co-op client it ends the local view, and the server's hold ends on its own end or the cap. */
	static bool SkipBossCinematic(const UObject *WorldContext);

	// ========================================
	// CO-OP INPUT ROUTING (B-229)
	// ========================================

	/** The one entry for a confirmed command-menu pick. Authority: HandleMenuPick here; client: Server_SubmitMenuPick. */
	void RequestMenuPick(const FCombatPickRequest &Pick);

	/** The one entry for a Guard / Dodge press. Authority: HandleDefenseInput here (stamped now); client:
	 *  Server_SubmitDefenseInput, stamped with the replicated server clock so the server judges the real press time. */
	void RequestDefenseInput(EDefenseType DefenseType, EDefenseDirection Direction);

	/** B-232c: the one entry for a free menu step (weapon / adapter switch, a row step, hand to the AI).
	 *  Authority: HandleFreeCommand here; client: Server_SubmitFreeCommand, and on acceptance the client's own copy
	 *  of the member follows (Client_FreeCommandApplied) so its menu redraws from the same loadout. */
	void RequestFreeCommand(AActor *Actor, ECombatFreeCommand Command);

	/** B-232c server side (also the authority path): the same checks as a pick (the sender controls Actor, a fight,
	 *  Actor's turn, nothing running), then the step itself; NotOffered when the step is refused (no second weapon,
	 *  the switch used, no row to step to). */
	ECombatInputVerdict HandleFreeCommand(AActor *Actor, ECombatFreeCommand Command, bool bFromClient = false);

	/** Server side of a pick (also the authority path): the sender must control Pick.Actor and it must have the
	 *  turn, then the orchestrator runs it. */
	ECombatInputVerdict HandleMenuPick(const FCombatPickRequest &Pick, bool bFromClient = false);

	/** Server side of a defense press: the open-window player defender, if the sender controls it. PressServerTime
	 *  0 stamps now (the local path); a client's time is clamped to [now - MAX latency, now]. */
	ECombatInputVerdict HandleDefenseInput(EDefenseType DefenseType, EDefenseDirection Direction, double PressServerTime,
										   bool bFromClient = false);

	/** Does Sender command Actor? Its own pawn, an actor it owns, or, for a member of the side's roster, the seat rule
	 *  (B-232, Q-21-audit, URunStateComponent::IsCommandedBy): its own characters, an unclaimed member when the
	 *  rotation is on Sender, never an AI seat. Off the roster (no GameState run state, a test actor) the old rule
	 *  stays: any player-driven combatant, and a non-pawn combatant only for a pick made on this machine (bFromClient
	 *  false, B-229). A bot-driven pawn (enemy) is never controlled. */
	static bool ControlsActor(const AController *Sender, const AActor *Actor, bool bFromClient = false);

	/** This machine's combat player controller (the first local player's), or null (headless, other PC class). */
	static ACombatPlayerController *FindLocal(const UObject *WorldContext);

	/** The last inputs this controller handled on the server, oldest first (up to MAX_RECENT_INPUTS). */
	const TArray<FCombatInputRecord> &GetRecentInputs() const { return RecentInputs; }

	/** Debug: the recent inputs, one per line with verdict and origin. */
	FString GetInputDebugString() const;

protected:

	// ========================================
	// HELPERS
	// ========================================

	/** DefenseSystem subsystem (GameInstance). Mirrors the GI-subsystem getter pattern. */
	UDefenseSystem *GetDefenseSystem() const;

	// ========================================
	// SERVER RPCS (B-229)
	// ========================================

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_SubmitMenuPick(const FCombatPickRequest &Pick);

	/** B-232b (review): the server refused this client's menu pick; the client reopens its menu for the same turn. */
	UFUNCTION(Client, Reliable)
	void Client_MenuPickRefused(ECombatInputVerdict Verdict);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_SubmitDefenseInput(EDefenseType DefenseType, EDefenseDirection Direction, double PressServerTime);

	/** B-232c */
	UFUNCTION(Server, Reliable, WithValidation)
	void Server_SubmitFreeCommand(AActor *Actor, ECombatFreeCommand Command);

	/** B-232c: the server ran the step; the client's copy of Actor does the same (its loadout is not replicated) and
	 *  its menu redraws. */
	UFUNCTION(Client, Reliable)
	void Client_FreeCommandApplied(AActor *Actor, ECombatFreeCommand Command);

private:
	/** The fight in progress in this world, or null. */
	ACombatOrchestrator *FindActiveOrchestrator() const;

	void RecordInput(const FString &Description, ECombatInputVerdict Verdict, bool bFromClient);

	/** B-232c: runs Command on Actor on this machine (the server's step, or a client following it). */
	static bool ApplyFreeCommand(ACombatOrchestrator *Orchestrator, AActor *Actor, ECombatFreeCommand Command);

	TArray<FCombatInputRecord> RecentInputs;
};

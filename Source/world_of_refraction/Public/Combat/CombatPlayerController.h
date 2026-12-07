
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

/** What the server did with one player input. */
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

/** A free command-menu step (no turn spent): the server runs it for the member it is about. */
UENUM()
enum class ECombatFreeCommand : uint8
{
	SwitchWeapon,
	SwitchAdapter,
	MoveRowForward, // OBSOLETE (B-588): the menu sends MoveTo* now; kept until PIE
	MoveRowBack,	// OBSOLETE (B-588)
	/** The member goes to the AI for the rest of the fight. (D-026) */
	HandToAI,
	/** Position: move to that row. (D-263) */
	MoveToFront,
	MoveToMiddle,
	MoveToBack,
	MAX UMETA(Hidden)
};

namespace CombatFreeCommands
{
	inline ECombatFreeCommand MoveTo(ECombatRow Row)
	{
		return Row == ECombatRow::Front ? ECombatFreeCommand::MoveToFront
			   : Row == ECombatRow::Back ? ECombatFreeCommand::MoveToBack
										 : ECombatFreeCommand::MoveToMiddle;
	}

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

struct FCombatInputRecord
{
	FString Description;
	ECombatInputVerdict Verdict = ECombatInputVerdict::Accepted;
	bool bFromClient = false;
	double ServerTime = 0.0;
};

// D-063
struct FCombatMenuKey
{
	FName ActionName;
	EPieMenuCategory Category = EPieMenuCategory::None;
	FKey Keyboard;
	FKey Gamepad;
};

// D-269
enum class EBattleMenuNav : uint8
{
	RowUp,
	RowDown,
	Forward,  // D-281
	Left,  // D-281
	Right,  // D-281
	TargetSide,  // Q-436d
	// Q-657
	PadRowUp,  // D-270
	PadRowDown,
	PadLeft,
	PadRight,
	PadAccept,
	TabPrev,  // S-70 (D-302): a list's equipment tabs
	TabNext,
};

UCLASS()
class WORLD_OF_REFRACTION_API ACombatPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	// D-269
	virtual bool IsMoveInputIgnored() const override { return true; }

	// D-270
	virtual bool InputKey(const FInputKeyEventArgs &Params) override;

	FString GetPointerHitString(const FVector2D *Point) const;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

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

	// Q-093, D-063

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MenuKeysContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DefendAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InfusionAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InfusionLevelAction;

	/** The main-menu category keys (Attack, Skills, Spells, Items, Flee, switches); CategoryKeyCategories[i] is what CategoryKeyActions[i] presses. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> CategoryKeyActions;

	TArray<EPieMenuCategory> CategoryKeyCategories;


	/** Skips a boss cinematic on this machine (Tab / Menu). (Q-406b) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SkipCinematicAction;

	/** Intel open / close (V / R3) and its tabs (Q / E, LB / RB), in the same context. (D-261) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> IntelDetailsAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> IntelTabPrevAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> IntelTabNextAction;

	/** Enter and Space, confirming the highlighted target in a target picker. (D-267) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> ConfirmActions;
	void OnConfirmKey(const FInputActionValue &Value);

	/** W / S move the lit row, D presses it (forward); MenuNavKinds[i] is what MenuNavActions[i] does. A (back) is a Back row in GetMenuKeys. (D-269) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> MenuNavActions;
	TArray<EBattleMenuNav> MenuNavKinds;
	void OnMenuNavKey(const FInputActionInstance &Instance);

	void BuildMenuKeys();

	void OnIntelDetailsPressed(const FInputActionValue &Value);
	void OnIntelDetailsReleased(const FInputActionValue &Value);
	void OnIntelDetailsHeld();

	// D-262
	FTimerHandle IntelHoldTimer;
	bool bIntelHoldFired = false;
	void OnIntelTabPrev(const FInputActionValue &Value);
	void OnIntelTabNext(const FInputActionValue &Value);

	UBattleHUDWidget *FindBattleHUD() const;

	void OnBlock(const FInputActionValue &Value);
	void OnDodge(const FInputActionValue &Value);

	void OnDefend(const FInputActionValue &Value);
	void OnInfusion(const FInputActionValue &Value);
	void OnInfusionLevel(const FInputActionValue &Value);
	void OnSkipCinematic(const FInputActionValue &Value);

	void OnCategoryKey(const FInputActionInstance &Instance);

	void PressMenuKey(EPieMenuCategory Category);

public:
	static FString GetMenuKeysString();

	static const TArray<FCombatMenuKey> &GetMenuKeys();
	// Q-657
	static bool PressMenuNav(UBattleCommandMenuWidget *MenuView, UCombatCommandMenuSubsystem *Menu, EBattleMenuNav Nav);
	// D-267, S-89: Enter / Space press the lit row in a list, else confirm the highlighted target
	static bool PressConfirm(UBattleCommandMenuWidget *MenuView, UCombatCommandMenuSubsystem *Menu);
	/** The key of a menu move on this device (S-70: the tab keys' hint). */
	static FKey GetMenuNavKey(EBattleMenuNav Nav, bool bGamepad);
	static FKey GetMappedGamepad(const FCombatMenuKey &Binding);
	// Q-406b
	static bool SkipBossCinematic(const UObject *WorldContext);

	void RequestMenuPick(const FCombatPickRequest &Pick);

	void RequestDefenseInput(EDefenseType DefenseType, EDefenseDirection Direction);

	void RequestFreeCommand(AActor *Actor, ECombatFreeCommand Command);

	ECombatInputVerdict HandleFreeCommand(AActor *Actor, ECombatFreeCommand Command, bool bFromClient = false);

	ECombatInputVerdict HandleMenuPick(const FCombatPickRequest &Pick, bool bFromClient = false);

	ECombatInputVerdict HandleDefenseInput(EDefenseType DefenseType, EDefenseDirection Direction, double PressServerTime,
										   bool bFromClient = false);

	// Q-21
	static bool ControlsActor(const AController *Sender, const AActor *Actor, bool bFromClient = false);

	static ACombatPlayerController *FindLocal(const UObject *WorldContext);

	const TArray<FCombatInputRecord> &GetRecentInputs() const { return RecentInputs; }

	FString GetInputDebugString() const;

protected:

	UDefenseSystem *GetDefenseSystem() const;

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_SubmitMenuPick(const FCombatPickRequest &Pick);

	/** The server refused this client's menu pick; the client reopens its menu for the same turn. */
	UFUNCTION(Client, Reliable)
	void Client_MenuPickRefused(ECombatInputVerdict Verdict);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_SubmitDefenseInput(EDefenseType DefenseType, EDefenseDirection Direction, double PressServerTime);

	/** B-232c */
	UFUNCTION(Server, Reliable, WithValidation)
	void Server_SubmitFreeCommand(AActor *Actor, ECombatFreeCommand Command);

	/** The server ran the step; the client's copy of Actor does the same (its loadout is not replicated) and its menu redraws. */
	UFUNCTION(Client, Reliable)
	void Client_FreeCommandApplied(AActor *Actor, ECombatFreeCommand Command);

private:
	ACombatOrchestrator *FindActiveOrchestrator() const;

	void RecordInput(const FString &Description, ECombatInputVerdict Verdict, bool bFromClient);

	static bool ApplyFreeCommand(ACombatOrchestrator *Orchestrator, AActor *Actor, ECombatFreeCommand Command);

	TArray<FCombatInputRecord> RecentInputs;
};


#include "Combat/CombatPlayerController.h"
#include "Player/RunStateComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/EDefenseDirection.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "UI/Combat/CombatHUD.h"
#include "UI/Combat/Battle/BattleCommandMenuWidget.h"
#include "UI/Combat/Battle/BattleHUDWidget.h"
#include "Combat/CombatControl.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Camera/CombatCameraDirector.h"
#include "Combat/WoRFightSubsystem.h"
#include "Player/InputPriorities.h"
#include "Player/TurnStateComponent.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "WoRAuthority.h"
#include "WoRLog.h"

namespace CombatMenuKeys
{
	// Q-406b, D-063
	constexpr const TCHAR *SKIP_CINEMATIC_ACTION_NAME = TEXT("IA_Combat_SkipCinematic");
	FKey GetSkipCinematicKeyboard() { return EKeys::Tab; }
	FKey GetSkipCinematicGamepad() { return EKeys::Gamepad_Special_Right; }

	// D-261
	constexpr const TCHAR *INTEL_DETAILS_ACTION_NAME = TEXT("IA_UI_Details");
	constexpr const TCHAR *INTEL_TAB_PREV_ACTION_NAME = TEXT("IA_UI_TabPrev");
	constexpr const TCHAR *INTEL_TAB_NEXT_ACTION_NAME = TEXT("IA_UI_TabNext");
	FKey GetIntelDetailsKeyboard() { return EKeys::V; }
	FKey GetIntelDetailsGamepad() { return EKeys::Gamepad_RightThumbstick; }
	FKey GetIntelTabPrevKeyboard() { return EKeys::Q; }
	FKey GetIntelTabPrevGamepad() { return EKeys::Gamepad_LeftShoulder; }
	FKey GetIntelTabNextKeyboard() { return EKeys::E; }
	FKey GetIntelTabNextGamepad() { return EKeys::Gamepad_RightShoulder; }
	constexpr int32 INTEL_TAB_PREV = -1;
	constexpr int32 INTEL_TAB_NEXT = 1;
	// D-267, D-063
	constexpr const TCHAR *CONFIRM_ACTION_NAME = TEXT("IA_Combat_MenuConfirm");
	constexpr const TCHAR *CONFIRM_SPACE_ACTION_NAME = TEXT("IA_Combat_MenuConfirmSpace");
	FKey GetConfirmKeyboard() { return EKeys::Enter; }
	FKey GetConfirmSpaceKeyboard() { return EKeys::SpaceBar; }

	// D-269, D-063, D-270, D-281
	constexpr const TCHAR *BACK_Q_ACTION_NAME = TEXT("IA_Combat_MenuBackQ");
	struct FMenuNavKey
	{
		const TCHAR *ActionName;
		FKey Key;
		EBattleMenuNav Nav;
		const TCHAR *What;
	};
	const TArray<FMenuNavKey> &GetMenuNavKeys()
	{
		static const TArray<FMenuNavKey> Keys = {
			{TEXT("IA_Combat_MenuRowUp"), EKeys::W, EBattleMenuNav::RowUp, TEXT("light the row above, wrapping; in a target pick, the previous target")},
			{TEXT("IA_Combat_MenuRowDown"), EKeys::S, EBattleMenuNav::RowDown, TEXT("light the row below, wrapping; in a target pick, the next target")},
			{TEXT("IA_Combat_MenuForward"), EKeys::E, EBattleMenuNav::Forward, TEXT("open the lit row; in a target pick, pick the marked target")},
			{TEXT("IA_Combat_MenuLeft"), EKeys::A, EBattleMenuNav::Left, TEXT("the previous chip of the lit chip line, wrapping; on the field, the previous target")},
			{TEXT("IA_Combat_MenuRight"), EKeys::D, EBattleMenuNav::Right, TEXT("the next chip of the lit chip line, wrapping; on the field, the next target")},
			// S-92: the arrows match W / A / S / D (after them, so the key hints still show the letters)
			{TEXT("IA_Combat_MenuRowUpArrow"), EKeys::Up, EBattleMenuNav::RowUp, TEXT("as W")},
			{TEXT("IA_Combat_MenuRowDownArrow"), EKeys::Down, EBattleMenuNav::RowDown, TEXT("as S")},
			{TEXT("IA_Combat_MenuLeftArrow"), EKeys::Left, EBattleMenuNav::Left, TEXT("as A")},
			{TEXT("IA_Combat_MenuRightArrow"), EKeys::Right, EBattleMenuNav::Right, TEXT("as D")},
			// Q-657, D-270, D-255
			{TEXT("IA_Combat_MenuRowUpPad"), EKeys::Gamepad_DPad_Up, EBattleMenuNav::PadRowUp, TEXT("past the main menu, as W")},
			{TEXT("IA_Combat_MenuRowDownPad"), EKeys::Gamepad_DPad_Down, EBattleMenuNav::PadRowDown, TEXT("past the main menu, as S")},
			{TEXT("IA_Combat_MenuRowUpStick"), EKeys::Gamepad_LeftStick_Up, EBattleMenuNav::PadRowUp, TEXT("past the main menu, as W")},
			{TEXT("IA_Combat_MenuRowDownStick"), EKeys::Gamepad_LeftStick_Down, EBattleMenuNav::PadRowDown, TEXT("past the main menu, as S")},
			{TEXT("IA_Combat_MenuLeftPad"), EKeys::Gamepad_DPad_Left, EBattleMenuNav::PadLeft, TEXT("past the main menu, as A")},
			{TEXT("IA_Combat_MenuRightPad"), EKeys::Gamepad_DPad_Right, EBattleMenuNav::PadRight, TEXT("past the main menu, as D")},
			{TEXT("IA_Combat_MenuForwardPad"), EKeys::Gamepad_FaceButton_Bottom, EBattleMenuNav::PadAccept, TEXT("past the main menu, as E; on it and in the Position picker, the Attack key")},
			// Q-436d
			{TEXT("IA_Combat_MenuTargetSide"), EKeys::F, EBattleMenuNav::TargetSide, TEXT("flip an Anyone skill's targets between enemies and allies")},
			{TEXT("IA_Combat_MenuTargetSidePad"), EKeys::Gamepad_RightTrigger, EBattleMenuNav::TargetSide, TEXT("flip an Anyone skill's targets between enemies and allies")},
			// S-70 (D-302): LB / RB share the pad keys of Defend (main menu) and the infusion (target screen); tabs act only in a list
			{TEXT("IA_Combat_MenuTabPrev"), EKeys::Z, EBattleMenuNav::TabPrev, TEXT("a list's previous equipment tab, wrapping")},
			{TEXT("IA_Combat_MenuTabNext"), EKeys::C, EBattleMenuNav::TabNext, TEXT("a list's next equipment tab, wrapping")},
			{TEXT("IA_Combat_MenuTabPrevPad"), EKeys::Gamepad_LeftShoulder, EBattleMenuNav::TabPrev, TEXT("as Z")},
			{TEXT("IA_Combat_MenuTabNextPad"), EKeys::Gamepad_RightShoulder, EBattleMenuNav::TabNext, TEXT("as C")},
		};
		return Keys;
	}
	constexpr int32 ROW_PREVIOUS = -1;
	constexpr int32 ROW_NEXT = 1;

	// D-262
	constexpr float INTEL_HOLD_SECONDS = 0.5f; // TODO: tune in PIE

	FAutoConsoleCommand GPrintMenuKeysCmd(
		TEXT("wor.Input.MenuKeys"),
		TEXT("DEBUG: the combat menu keys (B-093): action, keyboard key, gamepad button."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			UE_LOG(LogTemp, Display, TEXT("%s"), *ACombatPlayerController::GetMenuKeysString());
		}));
}

namespace CombatInputRouting
{
	constexpr double MAX_DEFENSE_INPUT_LATENCY_SECONDS = 0.5; // TODO: tune in 2-player PIE over a real connection
	// D-135
	constexpr EDefenseDirection DODGE_MONTAGE_DIRECTION = EDefenseDirection::Left;

	constexpr int32 MAX_RECENT_INPUTS = 8;

	constexpr double STAMP_NOW = 0.0;

	FAutoConsoleCommandWithWorld GPrintInputsCmd(
		TEXT("wor.Net.PrintInputs"),
		TEXT("DEBUG (B-229): each combat player controller's last inputs handled on this machine (menu picks, defense presses), with verdict and origin. Run on the host to see a client's."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
		{
			int32 Count = 0;
			for (TActorIterator<ACombatPlayerController> It(World); It; ++It)
			{
				UE_LOG(LogWoR, Log, TEXT("%s"), *It->GetInputDebugString());
				++Count;
			}
			if (Count == 0)
			{
				UE_LOG(LogWoR, Log, TEXT("[CombatInput] no combat player controller in this world"));
			}
		}));

	FAutoConsoleCommandWithWorld GSendDefendPickCmd(
		TEXT("wor.Net.SendDefendPick"),
		TEXT("DEBUG (B-229): pick Defend for the replicated current actor through this machine's combat controller (a client sends it to the server)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
		{
			ACombatPlayerController *Controller = ACombatPlayerController::FindLocal(World);
			const UTurnStateComponent *TurnState = UTurnStateComponent::Find(World);
			AActor *CurrentActor = TurnState ? TurnState->GetCurrentActor() : nullptr;
			if (!Controller || !CurrentActor)
			{
				UE_LOG(LogWoR, Warning, TEXT("[CombatInput] wor.Net.SendDefendPick: needs a combat controller (%s) and a current actor in the turn state (%s)"),
					   Controller ? TEXT("ok") : TEXT("none"), *GetNameSafe(CurrentActor));
				return;
			}
			FAction Defend;
			Defend.ActionType = EActionType::Defend;
			Controller->RequestMenuPick(FCombatPickRequest::FromAction(CurrentActor, Defend));
		}));

	FAutoConsoleCommandWithWorldAndArgs GHitUnderCursorCmd(
		TEXT("wor.Debug.HitUnderCursor"),
		TEXT("DEBUG (B-582c): what the pointer, or the viewport-pixel point X Y, hits: the engine's hover / click trace and the battle HUD's screen pick, with each offered fighter's screen box."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World)
		{
			const ACombatPlayerController *Controller = ACombatPlayerController::FindLocal(World);
			if (!Controller)
			{
				UE_LOG(LogWoR, Warning, TEXT("[CombatInput] wor.Debug.HitUnderCursor: no combat controller"));
				return;
			}
			const FVector2D Point(Args.Num() >= 2 ? FCString::Atof(*Args[0]) : 0.0, Args.Num() >= 2 ? FCString::Atof(*Args[1]) : 0.0);
			UE_LOG(LogWoR, Log, TEXT("[CombatInput] wor.Debug.HitUnderCursor\n%s"), *Controller->GetPointerHitString(Args.Num() >= 2 ? &Point : nullptr));
		}));
}

void ACombatPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// D-270
	bEnableMouseOverEvents = true;
	bEnableClickEvents = true;
	DefaultClickTraceChannel = ECC_Pawn;
	CurrentClickTraceChannel = ECC_Pawn;

	if (UEnhancedInputLocalPlayerSubsystem *Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (CombatMappingContext)
		{
			Subsystem->AddMappingContext(CombatMappingContext, WoRInputPriority::COMBAT);
			UE_LOG(LogTemp, Log, TEXT("[CombatPlayerController] Added Combat Mapping Context"));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[CombatPlayerController] CombatMappingContext not assigned!"));
		}
		BuildMenuKeys();
		Subsystem->AddMappingContext(MenuKeysContext, WoRInputPriority::COMBAT_MENU_KEYS);
	}
}

void ACombatPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEnhancedInputLocalPlayerSubsystem *Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (CombatMappingContext)
		{
			Subsystem->RemoveMappingContext(CombatMappingContext);
		}
		if (MenuKeysContext)
		{
			Subsystem->RemoveMappingContext(MenuKeysContext);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void ACombatPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent *EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		return;
	}

	// D-135
	if (BlockAction)
	{
		EnhancedInput->BindAction(BlockAction, ETriggerEvent::Started, this, &ACombatPlayerController::OnBlock);
	}
	if (DodgeLeftAction)
	{
		EnhancedInput->BindAction(DodgeLeftAction, ETriggerEvent::Started, this, &ACombatPlayerController::OnDodge);
	}

	BuildMenuKeys();
	EnhancedInput->BindAction(DefendAction, ETriggerEvent::Started, this, &ACombatPlayerController::OnDefend);
	EnhancedInput->BindAction(InfusionAction, ETriggerEvent::Started, this, &ACombatPlayerController::OnInfusion);
	EnhancedInput->BindAction(InfusionLevelAction, ETriggerEvent::Started, this, &ACombatPlayerController::OnInfusionLevel);
	for (const TObjectPtr<UInputAction> &CategoryAction : CategoryKeyActions)
	{
		EnhancedInput->BindAction(CategoryAction.Get(), ETriggerEvent::Started, this, &ACombatPlayerController::OnCategoryKey);
	}
	EnhancedInput->BindAction(SkipCinematicAction, ETriggerEvent::Started, this, &ACombatPlayerController::OnSkipCinematic);
	EnhancedInput->BindAction(IntelDetailsAction, ETriggerEvent::Started, this, &ACombatPlayerController::OnIntelDetailsPressed);
	EnhancedInput->BindAction(IntelDetailsAction, ETriggerEvent::Completed, this, &ACombatPlayerController::OnIntelDetailsReleased);
	EnhancedInput->BindAction(IntelTabPrevAction, ETriggerEvent::Started, this, &ACombatPlayerController::OnIntelTabPrev);
	EnhancedInput->BindAction(IntelTabNextAction, ETriggerEvent::Started, this, &ACombatPlayerController::OnIntelTabNext);
	for (const TObjectPtr<UInputAction> &ConfirmAction : ConfirmActions)
	{
		EnhancedInput->BindAction(ConfirmAction.Get(), ETriggerEvent::Started, this, &ACombatPlayerController::OnConfirmKey);
	}
	for (const TObjectPtr<UInputAction> &NavAction : MenuNavActions)
	{
		EnhancedInput->BindAction(NavAction.Get(), ETriggerEvent::Started, this, &ACombatPlayerController::OnMenuNavKey);
	}

	UE_LOG(LogTemp, Log, TEXT("[CombatPlayerController] Defense input bindings complete"));
}

void ACombatPlayerController::OnBlock(const FInputActionValue &Value)
{
	UE_LOG(LogTemp, Log, TEXT("[CombatPC] Guard pressed"));
	if (const UDefenseSystem *Defense = GetDefenseSystem(); Defense && Defense->GetActiveDefenderForLocalPlayer())
	{
		WoRFightPerf::NotePress(TEXT("Guard"));  // S-94: only in a defend window, where the press plays a guard / dodge
	}
	RequestDefenseInput(EDefenseType::Block, EDefenseDirection::None);
}

void ACombatPlayerController::OnDodge(const FInputActionValue &Value)
{
	UE_LOG(LogTemp, Log, TEXT("[CombatPC] Dodge pressed"));
	if (const UDefenseSystem *Defense = GetDefenseSystem(); Defense && Defense->GetActiveDefenderForLocalPlayer())
	{
		WoRFightPerf::NotePress(TEXT("Dodge"));  // S-94: only in a defend window, where the press plays a guard / dodge
	}
	// D-135
	RequestDefenseInput(EDefenseType::Dodge, CombatInputRouting::DODGE_MONTAGE_DIRECTION);
}

void ACombatPlayerController::RequestDefenseInput(EDefenseType DefenseType, EDefenseDirection Direction)
{
	if (WoRAuthority::HasAuthority(this))
	{
		HandleDefenseInput(DefenseType, Direction, CombatInputRouting::STAMP_NOW);
		return;
	}
	const UWorld *World = GetWorld();
	const AGameStateBase *GameState = World ? World->GetGameState() : nullptr;
	const double PressServerTime = GameState ? GameState->GetServerWorldTimeSeconds() : CombatInputRouting::STAMP_NOW;
	Server_SubmitDefenseInput(DefenseType, Direction, PressServerTime);
}

ECombatInputVerdict ACombatPlayerController::HandleDefenseInput(EDefenseType DefenseType, EDefenseDirection Direction,
																double PressServerTime, bool bFromClient)
{
	const FString Description = FString::Printf(TEXT("Defense %s %s"), *UEnum::GetValueAsString(DefenseType),
												*UEnum::GetValueAsString(Direction));
	UDefenseSystem *DefenseSys = GetDefenseSystem();
	// TODO(B-232): the defender this sender controls, not the first open-window player defender.
	AActor *Defender = DefenseSys ? DefenseSys->GetActiveDefenderForLocalPlayer() : nullptr;
	if (!Defender)
	{
		RecordInput(Description + TEXT(" (no guard window open, ignored)"), ECombatInputVerdict::NoActor, bFromClient);  // S-90
		return ECombatInputVerdict::NoActor;
	}
	const FString ForDefender = FString::Printf(TEXT("%s for %s"), *Description, *Defender->GetName());
	if (!ControlsActor(this, Defender))
	{
		RecordInput(ForDefender, ECombatInputVerdict::NotControlled, bFromClient);
		return ECombatInputVerdict::NotControlled;
	}

	double InputTime = CombatInputRouting::STAMP_NOW;
	if (PressServerTime != CombatInputRouting::STAMP_NOW)
	{
		const double Now = UDefenseSystem::GetDefenseClockSeconds(this);
		// TODO: B-231 judges remote presses on the server clock).
		InputTime = FMath::Clamp(PressServerTime, Now - CombatInputRouting::MAX_DEFENSE_INPUT_LATENCY_SECONDS, Now);
	}
	DefenseSys->SubmitDefenseInput(Defender, DefenseType, Direction, InputTime);
	RecordInput(ForDefender, ECombatInputVerdict::Accepted, bFromClient);
	return ECombatInputVerdict::Accepted;
}

bool ACombatPlayerController::Server_SubmitDefenseInput_Validate(EDefenseType DefenseType, EDefenseDirection Direction,
																 double PressServerTime)
{
	const UEnum *TypeEnum = StaticEnum<EDefenseType>();
	const UEnum *DirectionEnum = StaticEnum<EDefenseDirection>();
	return TypeEnum && TypeEnum->IsValidEnumValue(static_cast<int64>(DefenseType)) &&
		   static_cast<int64>(DefenseType) < TypeEnum->GetMaxEnumValue() && DirectionEnum &&
		   DirectionEnum->IsValidEnumValue(static_cast<int64>(Direction)) &&
		   static_cast<int64>(Direction) < DirectionEnum->GetMaxEnumValue() && FMath::IsFinite(PressServerTime);
}

void ACombatPlayerController::Server_SubmitDefenseInput_Implementation(EDefenseType DefenseType,
																	   EDefenseDirection Direction,
																	   double PressServerTime)
{
	HandleDefenseInput(DefenseType, Direction, PressServerTime, true);
}

void ACombatPlayerController::RequestMenuPick(const FCombatPickRequest &Pick)
{
	if (WoRAuthority::HasAuthority(this))
	{
		HandleMenuPick(Pick);
		return;
	}
	UE_LOG(LogWoR, Verbose, TEXT("[CombatInput] sending pick to the server: %s"), *Pick.GetDebugString());
	Server_SubmitMenuPick(Pick);
}

namespace
{
	bool OffersPickedSkill(const FCombatPickRequest &Pick)
	{
		const ULoadoutComponent *Loadout = Pick.Actor ? Pick.Actor->FindComponentByClass<ULoadoutComponent>() : nullptr;
		if (!Loadout)
		{
			return true;
		}
		if (Pick.ActionType == EActionType::Spell)
		{
			return Pick.SpellData && Loadout->GetAvailableSpells().Contains(Pick.SpellData.Get());
		}
		if (Pick.ActionType == EActionType::Ability && Pick.SkillData)
		{
			const USkillDataBase *Skill = Pick.SkillData.Get();
			// D-207
			const auto Lists = [Skill](const TArray<UAbilityData *> &Abilities) { return Abilities.ContainsByPredicate([Skill](const UAbilityData *Each) { return Each == Skill; }); };
			return Lists(Loadout->GetAvailableAbilities()) || Lists(Loadout->GetOtherWeaponSkills()) ||
				   Loadout->GetAllWeaponAttacks().Contains(const_cast<USkillDataBase *>(Skill));
		}
		return true;
	}
}

ECombatInputVerdict ACombatPlayerController::HandleMenuPick(const FCombatPickRequest &Pick, bool bFromClient)
{
	ECombatInputVerdict Verdict = ECombatInputVerdict::Accepted;
	ACombatOrchestrator *Orchestrator = nullptr;
	if (!Pick.Actor)
	{
		Verdict = ECombatInputVerdict::NoActor;
	}
	else if (!ControlsActor(this, Pick.Actor, bFromClient))
	{
		Verdict = ECombatInputVerdict::NotControlled;
	}
	else
	{
		Orchestrator = FindActiveOrchestrator();
		if (!Orchestrator)
		{
			Verdict = ECombatInputVerdict::NoCombat;
		}
		else if (!Orchestrator->IsActorsTurn(Pick.Actor))
		{
			Verdict = ECombatInputVerdict::NotTheirTurn;
		}
		else if (Orchestrator->IsWaitingForAsyncAction())
		{
			Verdict = ECombatInputVerdict::Busy;
		}
		else if (bFromClient && !OffersPickedSkill(Pick))
		{
			Verdict = ECombatInputVerdict::NotOffered;
		}
	}

	RecordInput(TEXT("Pick ") + Pick.GetDebugString(), Verdict, bFromClient);
	if (Verdict == ECombatInputVerdict::Accepted)
	{
		Orchestrator->SubmitActionAsync(Pick.ToAction());
	}
	return Verdict;
}

void ACombatPlayerController::RequestFreeCommand(AActor *Actor, ECombatFreeCommand Command)
{
	if (WoRAuthority::HasAuthority(this))
	{
		HandleFreeCommand(Actor, Command);
		return;
	}
	UE_LOG(LogWoR, Verbose, TEXT("[CombatInput] sending %s for %s to the server"), *UEnum::GetValueAsString(Command), *GetNameSafe(Actor));
	Server_SubmitFreeCommand(Actor, Command);
}

ECombatInputVerdict ACombatPlayerController::HandleFreeCommand(AActor *Actor, ECombatFreeCommand Command, bool bFromClient)
{
	ECombatInputVerdict Verdict = ECombatInputVerdict::Accepted;
	ACombatOrchestrator *Orchestrator = nullptr;
	if (!Actor)
	{
		Verdict = ECombatInputVerdict::NoActor;
	}
	else if (!ControlsActor(this, Actor, bFromClient))
	{
		Verdict = ECombatInputVerdict::NotControlled;
	}
	else
	{
		Orchestrator = FindActiveOrchestrator();
		if (!Orchestrator)
		{
			Verdict = ECombatInputVerdict::NoCombat;
		}
		else if (!Orchestrator->IsActorsTurn(Actor))
		{
			Verdict = ECombatInputVerdict::NotTheirTurn;
		}
		else if (Orchestrator->IsWaitingForAsyncAction())
		{
			Verdict = ECombatInputVerdict::Busy;
		}
		else if (!ApplyFreeCommand(Orchestrator, Actor, Command))
		{
			Verdict = ECombatInputVerdict::NotOffered;
		}
	}
	RecordInput(FString::Printf(TEXT("%s for %s"), *UEnum::GetValueAsString(Command), *GetNameSafe(Actor)), Verdict, bFromClient);
	return Verdict;
}

bool ACombatPlayerController::ApplyFreeCommand(ACombatOrchestrator *Orchestrator, AActor *Actor, ECombatFreeCommand Command)
{
	if (Orchestrator)
	{
		Orchestrator->NoteTurnActivity();
	}
	FText Refusal;
	ULoadoutComponent *Loadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr;
	switch (Command)
	{
	case ECombatFreeCommand::SwitchWeapon:
		return Loadout && Loadout->TrySwitchActiveSlot(EGearKind::Weapon, Refusal);
	case ECombatFreeCommand::SwitchAdapter:
		return Loadout && Loadout->TrySwitchActiveSlot(EGearKind::Adapter, Refusal);
	case ECombatFreeCommand::MoveRowForward:
	case ECombatFreeCommand::MoveRowBack:
		return Orchestrator && Orchestrator->TryMoveRow(Actor, Command == ECombatFreeCommand::MoveRowForward, Refusal);
	case ECombatFreeCommand::HandToAI:
		return Orchestrator && Orchestrator->SwitchMemberControl(Actor);
	default:
	{
		ECombatRow Row;
		return CombatFreeCommands::GetMoveToRow(Command, Row) && Orchestrator && Orchestrator->TryMoveToRow(Actor, Row, Refusal);
	}
	}
}

bool ACombatPlayerController::Server_SubmitFreeCommand_Validate(AActor *Actor, ECombatFreeCommand Command)
{
	return Command < ECombatFreeCommand::MAX;
}

void ACombatPlayerController::Server_SubmitFreeCommand_Implementation(AActor *Actor, ECombatFreeCommand Command)
{
	const ECombatInputVerdict Verdict = HandleFreeCommand(Actor, Command, true);
	if (Verdict == ECombatInputVerdict::Accepted)
	{
		Client_FreeCommandApplied(Actor, Command);
	}
	else if (Command == ECombatFreeCommand::HandToAI)
	{
		Client_MenuPickRefused(Verdict);
	}
}

void ACombatPlayerController::Client_FreeCommandApplied_Implementation(AActor *Actor, ECombatFreeCommand Command)
{
	if (Command == ECombatFreeCommand::SwitchWeapon || Command == ECombatFreeCommand::SwitchAdapter)
	{
		if (ULoadoutComponent *Loadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr)
		{
			Loadout->ResetTurnSwitch();
		}
		if (!ApplyFreeCommand(nullptr, Actor, Command))
		{
			UE_LOG(LogWoRCombat, Warning, TEXT("[Net] Client copy refused a switch the server applied for %s: the loadouts differ"),
				   *GetNameSafe(Actor));
		}
	}
	if (UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this))
	{
		Menu->HandleFreeCommandApplied(Actor, Command);
	}
}

bool ACombatPlayerController::Server_SubmitMenuPick_Validate(const FCombatPickRequest &Pick)
{
	return Pick.HasValidEnums();
}

void ACombatPlayerController::Server_SubmitMenuPick_Implementation(const FCombatPickRequest &Pick)
{
	const ECombatInputVerdict Verdict = HandleMenuPick(Pick, true);
	if (Verdict != ECombatInputVerdict::Accepted)
	{
		Client_MenuPickRefused(Verdict);
	}
}

void ACombatPlayerController::Client_MenuPickRefused_Implementation(ECombatInputVerdict Verdict)
{
	UE_LOG(LogTemp, Log, TEXT("[CombatPlayerController] The server refused the menu pick (%s); reopening the menu"),
		   *UEnum::GetValueAsString(Verdict));
	if (UTurnStateComponent *TurnState = UTurnStateComponent::Find(this))
	{
		TurnState->ReopenClientCommandMenu();
	}
}

bool ACombatPlayerController::ControlsActor(const AController *Sender, const AActor *Actor, bool bFromClient)
{
	if (!Sender || !Actor)
	{
		return false;
	}
	if (Sender->GetPawn() == Actor || Actor->GetOwner() == Sender)
	{
		return true;
	}
	// Q-21, Q-229b
	if (const URunStateComponent *Run = URunStateComponent::Find(Sender); Run && Run->FindRosterEntry(Actor))
	{
		return Run->IsCommandedBy(Actor, Sender);
	}
	const APawn *Pawn = Cast<APawn>(Actor);
	return Pawn ? CombatControl::IsPlayerDriven(Pawn) : !bFromClient;
}

ACombatPlayerController *ACombatPlayerController::FindLocal(const UObject *WorldContext)
{
	UWorld *World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	return GI ? Cast<ACombatPlayerController>(GI->GetFirstLocalPlayerController(World)) : nullptr;
}

ACombatOrchestrator *ACombatPlayerController::FindActiveOrchestrator() const
{
	for (TActorIterator<ACombatOrchestrator> It(GetWorld()); It; ++It)
	{
		if (It->GetCombatState() == ECombatState::InProgress)
		{
			return *It;
		}
	}
	return nullptr;
}

void ACombatPlayerController::RecordInput(const FString &Description, ECombatInputVerdict Verdict, bool bFromClient)
{
	FCombatInputRecord Record;
	Record.Description = Description;
	Record.Verdict = Verdict;
	Record.bFromClient = bFromClient;
	Record.ServerTime = UDefenseSystem::GetDefenseClockSeconds(this);
	if (RecentInputs.Num() >= CombatInputRouting::MAX_RECENT_INPUTS)
	{
		RecentInputs.RemoveAt(0);
	}
	RecentInputs.Add(Record);
	UE_LOG(LogWoR, Log, TEXT("[CombatInput] %s %s %s: %s"), *GetName(),
		   bFromClient ? TEXT("client RPC") : TEXT("local"), *Description, *UEnum::GetValueAsString(Verdict));
}

FString ACombatPlayerController::GetInputDebugString() const
{
	FString Out = FString::Printf(TEXT("[CombatInput] %s (%s), %d recent input(s)"), *GetName(),
								  IsLocalController() ? TEXT("local") : TEXT("remote"), RecentInputs.Num());
	for (const FCombatInputRecord &Record : RecentInputs)
	{
		Out += FString::Printf(TEXT("\n  %.2fs %s %s -> %s"), Record.ServerTime,
							   Record.bFromClient ? TEXT("[client]") : TEXT("[local]"), *Record.Description,
							   *UEnum::GetValueAsString(Record.Verdict));
	}
	return Out;
}

void ACombatPlayerController::BuildMenuKeys()
{
	if (MenuKeysContext)
	{
		return;
	}
	MenuKeysContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Combat_MenuKeys"));
	for (const FCombatMenuKey &Binding : GetMenuKeys())
	{
		UInputAction *Action = NewObject<UInputAction>(this, Binding.ActionName);
		Action->ValueType = EInputActionValueType::Boolean;
		// Don't eat the key: the context stays mapped all fight, and a defense key sharing it (priority 0) must still reach the defense window on an enemy's turn.
		Action->bConsumeInput = false;
		MenuKeysContext->MapKey(Action, Binding.Keyboard);
		if (const FKey Gamepad = GetMappedGamepad(Binding); Gamepad.IsValid())
		{
			MenuKeysContext->MapKey(Action, Gamepad);
		}
		switch (Binding.Category)
		{
		case EPieMenuCategory::Defend:
			DefendAction = Action;
			break;
		case EPieMenuCategory::CycleSource:
			InfusionAction = Action;
			break;
		case EPieMenuCategory::CycleLevel:
			InfusionLevelAction = Action;
			break;
		default:
			check(Binding.Category == EPieMenuCategory::Back || CommandMenuRules::IsMainMenuKey(Binding.Category));
			CategoryKeyActions.Add(Action);
			CategoryKeyCategories.Add(Binding.Category);
			break;
		}
	}

	SkipCinematicAction = NewObject<UInputAction>(this, CombatMenuKeys::SKIP_CINEMATIC_ACTION_NAME);
	SkipCinematicAction->ValueType = EInputActionValueType::Boolean;
	SkipCinematicAction->bConsumeInput = false;
	MenuKeysContext->MapKey(SkipCinematicAction, CombatMenuKeys::GetSkipCinematicKeyboard());
	MenuKeysContext->MapKey(SkipCinematicAction, CombatMenuKeys::GetSkipCinematicGamepad());

	const auto MakeIntelAction = [this](const TCHAR *Name, const FKey &Keyboard, const FKey &Gamepad)
	{
		UInputAction *Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = EInputActionValueType::Boolean;
		Action->bConsumeInput = false;
		MenuKeysContext->MapKey(Action, Keyboard);
		MenuKeysContext->MapKey(Action, Gamepad);
		return Action;
	};
	IntelDetailsAction = MakeIntelAction(CombatMenuKeys::INTEL_DETAILS_ACTION_NAME, CombatMenuKeys::GetIntelDetailsKeyboard(),
										 CombatMenuKeys::GetIntelDetailsGamepad());
	IntelTabPrevAction = MakeIntelAction(CombatMenuKeys::INTEL_TAB_PREV_ACTION_NAME, CombatMenuKeys::GetIntelTabPrevKeyboard(),
										 CombatMenuKeys::GetIntelTabPrevGamepad());
	IntelTabNextAction = MakeIntelAction(CombatMenuKeys::INTEL_TAB_NEXT_ACTION_NAME, CombatMenuKeys::GetIntelTabNextKeyboard(),
										 CombatMenuKeys::GetIntelTabNextGamepad());

	for (const TPair<const TCHAR *, FKey> &Confirm : {TPair<const TCHAR *, FKey>(CombatMenuKeys::CONFIRM_ACTION_NAME, CombatMenuKeys::GetConfirmKeyboard()),
													  TPair<const TCHAR *, FKey>(CombatMenuKeys::CONFIRM_SPACE_ACTION_NAME, CombatMenuKeys::GetConfirmSpaceKeyboard())})
	{
		UInputAction *Action = NewObject<UInputAction>(this, Confirm.Key);
		Action->ValueType = EInputActionValueType::Boolean;
		Action->bConsumeInput = false;
		MenuKeysContext->MapKey(Action, Confirm.Value);
		ConfirmActions.Add(Action);
	}

	for (const CombatMenuKeys::FMenuNavKey &Nav : CombatMenuKeys::GetMenuNavKeys())
	{
		UInputAction *Action = NewObject<UInputAction>(this, Nav.ActionName);
		Action->ValueType = EInputActionValueType::Boolean;
		Action->bConsumeInput = false;
		MenuKeysContext->MapKey(Action, Nav.Key);
		MenuNavActions.Add(Action);
		MenuNavKinds.Add(Nav.Nav);
	}
}

void ACombatPlayerController::OnMenuNavKey(const FInputActionInstance &Instance)
{
	// D-269
	if (!IsLocalController() || !UCombatHUD::WantsNewHUD())
	{
		return;
	}
	if (const UDefenseSystem *Defense = GetDefenseSystem(); Defense && Defense->GetActiveDefenderForLocalPlayer())
	{
		return;
	}
	UBattleHUDWidget *HUD = FindBattleHUD();
	UBattleCommandMenuWidget *MenuView = HUD ? HUD->GetCommandMenu() : nullptr;
	if (!MenuView || HUD->IsIntelOpen())
	{
		return;
	}
	const UInputAction *Pressed = Instance.GetSourceAction();
	const int32 Index = MenuNavActions.IndexOfByPredicate([Pressed](const TObjectPtr<UInputAction> &Action) { return Action.Get() == Pressed; });
	if (MenuNavKinds.IsValidIndex(Index))
	{
		PressMenuNav(MenuView, WoRFight::Get<UCombatCommandMenuSubsystem>(GetGameInstance()), MenuNavKinds[Index]);
	}
}

FKey ACombatPlayerController::GetMappedGamepad(const FCombatMenuKey &Binding)
{
	// Q-657
	return Binding.Category == EPieMenuCategory::Attack ? FKey() : Binding.Gamepad;
}

FKey ACombatPlayerController::GetMenuNavKey(EBattleMenuNav Nav, bool bGamepad)
{
	const CombatMenuKeys::FMenuNavKey *Found = CombatMenuKeys::GetMenuNavKeys().FindByPredicate(
		[Nav, bGamepad](const CombatMenuKeys::FMenuNavKey &Each) { return Each.Nav == Nav && Each.Key.IsGamepadKey() == bGamepad; });
	return Found ? Found->Key : FKey();
}

bool ACombatPlayerController::PressMenuNav(UBattleCommandMenuWidget *MenuView, UCombatCommandMenuSubsystem *Menu, EBattleMenuNav Nav)
{
	if (!MenuView)
	{
		return false;
	}
	// Q-657, D-263
	const bool bPadKeysAreMenuKeys = !Menu || Menu->IsAtMainMenu() || Menu->IsPositionPickerOpen();
	switch (Nav)
	{
	case EBattleMenuNav::PadAccept:
		if (bPadKeysAreMenuKeys)
		{
			if (Menu && Menu->PressMenuKey(EPieMenuCategory::Attack))
			{
				return true;
			}
			MenuView->ShowRefusalForKey(EPieMenuCategory::Attack);
			return false;
		}
		return MenuView->PressLitRow();  // D-266
	case EBattleMenuNav::Forward:
		return MenuView->PressLitRow();
	case EBattleMenuNav::PadRowUp:
	case EBattleMenuNav::PadRowDown:
	case EBattleMenuNav::PadLeft:
	case EBattleMenuNav::PadRight:
		if (bPadKeysAreMenuKeys)
		{
			return false;
		}
		break;
	case EBattleMenuNav::TargetSide:
		return Menu && Menu->FlipTargetSide();
	case EBattleMenuNav::TabPrev:
		return Menu && Menu->SwitchTab(CombatMenuKeys::ROW_PREVIOUS);
	case EBattleMenuNav::TabNext:
		return Menu && Menu->SwitchTab(CombatMenuKeys::ROW_NEXT);
	default:
		break;
	}
	switch (Nav)
	{
	case EBattleMenuNav::RowUp:
	case EBattleMenuNav::PadRowUp:
		MenuView->MoveLitRow(CombatMenuKeys::ROW_PREVIOUS);
		return true;
	case EBattleMenuNav::RowDown:
	case EBattleMenuNav::PadRowDown:
		MenuView->MoveLitRow(CombatMenuKeys::ROW_NEXT);
		return true;
	case EBattleMenuNav::Left:
	case EBattleMenuNav::PadLeft:
		MenuView->MoveAcross(CombatMenuKeys::ROW_PREVIOUS);
		return true;
	case EBattleMenuNav::Right:
	case EBattleMenuNav::PadRight:
		MenuView->MoveAcross(CombatMenuKeys::ROW_NEXT);
		return true;
	default:
		return false;
	}
}

void ACombatPlayerController::OnConfirmKey(const FInputActionValue &Value)
{
	// D-267
	if (!UCombatHUD::WantsNewHUD())
	{
		return;
	}
	if (const UDefenseSystem *Defense = GetDefenseSystem(); Defense && Defense->GetActiveDefenderForLocalPlayer())
	{
		return;
	}
	UCombatCommandMenuSubsystem *Menu = IsLocalController() ? WoRFight::Get<UCombatCommandMenuSubsystem>(GetGameInstance()) : nullptr;
	UBattleHUDWidget *HUD = FindBattleHUD();
	if (Menu && Menu->IsListOpen() && !(HUD && HUD->IsIntelOpen()))
	{
		if (PressConfirm(HUD ? HUD->GetCommandMenu() : nullptr, Menu))  // S-89
		{
			WoRFightPerf::NotePress(TEXT("Confirm"));  // S-94: only a press the menu took, so a dead key is no unanswered press
			WoRFightPerf::NoteResponse(TEXT("menu"));
		}
		return;
	}
	if (Menu && !(HUD && HUD->IsIntelOpen()))
	{
		WoRFightPerf::NotePress(TEXT("Confirm"));  // S-94: PressMenuKey answers it (a change or a refusal)
	}
	PressMenuKey(EPieMenuCategory::Target);
}

bool ACombatPlayerController::PressConfirm(UBattleCommandMenuWidget *MenuView, UCombatCommandMenuSubsystem *Menu)
{
	if (Menu && Menu->IsListOpen())
	{
		return MenuView && MenuView->PressLitRow();
	}
	return Menu && Menu->PressMenuKey(EPieMenuCategory::Target);
}

bool ACombatPlayerController::InputKey(const FInputKeyEventArgs &Params)
{
	const bool bHandled = Super::InputKey(Params);
	// D-270
	if (Params.Key == EKeys::LeftMouseButton && Params.Event == IE_Pressed)
	{
		if (UBattleHUDWidget *HUD = FindBattleHUD())
		{
			HUD->PickFighterUnderPointer();
		}
	}
	return bHandled;
}

FString ACombatPlayerController::GetPointerHitString(const FVector2D *Point) const
{
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	const bool bPointer = GetMousePosition(MouseX, MouseY);
	const FVector2D At = Point ? *Point : FVector2D(MouseX, MouseY);
	FString Out = FString::Printf(TEXT("pointer (viewport pixels): %s; checking %.0f,%.0f\n"),
								  bPointer ? *FString::Printf(TEXT("%.0f,%.0f"), MouseX, MouseY) : TEXT("none"), At.X, At.Y);
	const ULocalPlayer *LocalPlayer = GetLocalPlayer();
	Out += FString::Printf(TEXT("engine: mouse-over %s, click events %s, trace channel %d (Pawn %d), game view topmost under the pointer: %s\n"),
						   bEnableMouseOverEvents ? TEXT("on") : TEXT("off"), bEnableClickEvents ? TEXT("on") : TEXT("off"),
						   static_cast<int32>(CurrentClickTraceChannel.GetValue()), static_cast<int32>(ECC_Pawn),
						   LocalPlayer && IsInViewportClient(LocalPlayer->ViewportClient) ? TEXT("yes") : TEXT("no"));
	FHitResult Hit;
	const bool bHit = GetHitResultAtScreenPosition(At, CurrentClickTraceChannel, true, Hit);
	Out += FString::Printf(TEXT("engine trace at the point: %s; hovered now: %s\n"),
						   bHit ? *FString::Printf(TEXT("%s (%s)"), *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent())) : TEXT("nothing"),
						   *GetNameSafe(CurrentClickablePrimitive.IsValid() ? CurrentClickablePrimitive->GetOwner() : nullptr));
	if (const UBattleHUDWidget *HUD = FindBattleHUD())
	{
		Out += FString::Printf(TEXT("screen pick (what a click picks): %s\n%s"), *GetNameSafe(HUD->GetOfferedFighterAt(At)),
							   *HUD->GetOfferedFighterBoxesString());
	}
	else
	{
		Out += TEXT("screen pick: no new battle HUD\n");
	}
	return Out;
}

UBattleHUDWidget *ACombatPlayerController::FindBattleHUD() const
{
	UWorld *World = GetWorld();
	if (!World || !UCombatHUD::WantsNewHUD())
	{
		return nullptr;
	}
	for (TActorIterator<ACombatOrchestrator> It(World); It; ++It)
	{
		if (UCombatHUD *HUD = It->GetCombatHUD())
		{
			if (UBattleHUDWidget *BattleHUD = HUD->GetBattleHUD())
			{
				return BattleHUD;
			}
		}
	}
	return nullptr;
}

void ACombatPlayerController::OnIntelDetailsPressed(const FInputActionValue &Value)
{
	// D-262
	bIntelHoldFired = false;
	GetWorldTimerManager().SetTimer(IntelHoldTimer, this, &ACombatPlayerController::OnIntelDetailsHeld, CombatMenuKeys::INTEL_HOLD_SECONDS, false);
}

void ACombatPlayerController::OnIntelDetailsReleased(const FInputActionValue &Value)
{
	GetWorldTimerManager().ClearTimer(IntelHoldTimer);
	if (bIntelHoldFired)
	{
		return;
	}
	if (UBattleHUDWidget *HUD = IsLocalController() ? FindBattleHUD() : nullptr)
	{
		HUD->PressIntelKey();
	}
}

void ACombatPlayerController::OnIntelDetailsHeld()
{
	bIntelHoldFired = true;
	if (UBattleHUDWidget *HUD = IsLocalController() ? FindBattleHUD() : nullptr)
	{
		HUD->CloseIntel();
	}
}

void ACombatPlayerController::OnIntelTabPrev(const FInputActionValue &Value)
{
	if (UBattleHUDWidget *HUD = IsLocalController() ? FindBattleHUD() : nullptr)
	{
		HUD->StepIntelTab(CombatMenuKeys::INTEL_TAB_PREV);
	}
}

void ACombatPlayerController::OnIntelTabNext(const FInputActionValue &Value)
{
	if (UBattleHUDWidget *HUD = IsLocalController() ? FindBattleHUD() : nullptr)
	{
		HUD->StepIntelTab(CombatMenuKeys::INTEL_TAB_NEXT);
	}
}

void ACombatPlayerController::OnSkipCinematic(const FInputActionValue &Value)
{
	if (!IsLocalController())
	{
		return;
	}
	SkipBossCinematic(this);
}

bool ACombatPlayerController::SkipBossCinematic(const UObject *WorldContext)
{
	UWorld *World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	for (TActorIterator<ACombatOrchestrator> It(World); It; ++It)
	{
		UCombatCameraDirector *Director = It->GetCameraDirector();
		if (It->GetCombatState() == ECombatState::InProgress && Director && Director->IsBossCinematicPlaying())
		{
			// Q-406b
			UE_LOG(LogWoRCombat, Log, TEXT("[CombatPC] Boss cinematic skipped (%s)"),
				   *UEnum::GetValueAsString(Director->GetBossCinematicKind()));
			Director->FinishBossCinematic();
			return true;
		}
	}
	return false;
}

void ACombatPlayerController::OnCategoryKey(const FInputActionInstance &Instance)
{
	if (!UCombatHUD::WantsNewHUD())
	{
		return;
	}
	const UInputAction *Pressed = Instance.GetSourceAction();
	// D-281
	if (const UBattleHUDWidget *HUD = FindBattleHUD(); Pressed && Pressed->GetFName() == CombatMenuKeys::BACK_Q_ACTION_NAME && HUD && HUD->IsIntelOpen())
	{
		return;
	}
	const int32 Index = CategoryKeyActions.IndexOfByPredicate([Pressed](const TObjectPtr<UInputAction> &Action)
															  { return Action.Get() == Pressed; });
	if (CategoryKeyCategories.IsValidIndex(Index))
	{
		PressMenuKey(CategoryKeyCategories[Index]);
	}
}

void ACombatPlayerController::OnDefend(const FInputActionValue &Value) { PressMenuKey(EPieMenuCategory::Defend); }

void ACombatPlayerController::OnInfusion(const FInputActionValue &Value) { PressMenuKey(EPieMenuCategory::CycleSource); }

void ACombatPlayerController::OnInfusionLevel(const FInputActionValue &Value) { PressMenuKey(EPieMenuCategory::CycleLevel); }

void ACombatPlayerController::PressMenuKey(EPieMenuCategory Category)
{
	if (!IsLocalController())
	{
		return;
	}
	// D-261
	if (UBattleHUDWidget *HUD = FindBattleHUD(); HUD && HUD->IsIntelOpen())
	{
		if (Category == EPieMenuCategory::Back)
		{
			HUD->CloseIntel();
		}
		return;
	}
	UGameInstance *GI = GetGameInstance();
	UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(GI);
	const bool bTaken = Menu && Menu->PressMenuKey(Category);
	if (Menu)
	{
		WoRFightPerf::NoteResponse(bTaken ? TEXT("menu") : TEXT("refusal"));  // S-94: either shows at once
	}
	if (Menu && !bTaken)
	{
		UBattleHUDWidget *HUD = FindBattleHUD();
		if (UBattleCommandMenuWidget *CommandMenu = HUD ? HUD->GetCommandMenu() : nullptr)
		{
			CommandMenu->ShowRefusalForKey(Category);
		}
	}
}

FString ACombatPlayerController::GetMenuKeysString()
{
	FString Out = TEXT("[CombatPC] Menu keys");
	for (const FCombatMenuKey &Binding : GetMenuKeys())
	{
		Out += FString::Printf(TEXT("\n  %s (%s): %s / %s"), *Binding.ActionName.ToString(),
							   *UEnum::GetValueAsString(Binding.Category), *Binding.Keyboard.GetDisplayName().ToString(),
							   Binding.Gamepad.IsValid() ? *Binding.Gamepad.GetDisplayName().ToString() : TEXT("-"));
	}
	Out += FString::Printf(TEXT("\n  %s (skip boss cinematic, B-406b): %s / %s"), CombatMenuKeys::SKIP_CINEMATIC_ACTION_NAME,
						   *CombatMenuKeys::GetSkipCinematicKeyboard().GetDisplayName().ToString(),
						   *CombatMenuKeys::GetSkipCinematicGamepad().GetDisplayName().ToString());
	const auto AddIntelKey = [&Out](const TCHAR *Name, const TCHAR *What, const FKey &Keyboard, const FKey &Gamepad)
	{
		Out += FString::Printf(TEXT("\n  %s (%s, B-586): %s / %s"), Name, What, *Keyboard.GetDisplayName().ToString(),
							   *Gamepad.GetDisplayName().ToString());
	};
	AddIntelKey(CombatMenuKeys::INTEL_DETAILS_ACTION_NAME, TEXT("Intel: tap cycles party, enemies, close (or opens / closes, per the setting); hold closes"), CombatMenuKeys::GetIntelDetailsKeyboard(),
				CombatMenuKeys::GetIntelDetailsGamepad());
	AddIntelKey(CombatMenuKeys::INTEL_TAB_PREV_ACTION_NAME, TEXT("Intel previous tab"), CombatMenuKeys::GetIntelTabPrevKeyboard(),
				CombatMenuKeys::GetIntelTabPrevGamepad());
	AddIntelKey(CombatMenuKeys::INTEL_TAB_NEXT_ACTION_NAME, TEXT("Intel next tab"), CombatMenuKeys::GetIntelTabNextKeyboard(),
				CombatMenuKeys::GetIntelTabNextGamepad());
	for (const TCHAR *Name : {CombatMenuKeys::CONFIRM_ACTION_NAME, CombatMenuKeys::CONFIRM_SPACE_ACTION_NAME})
	{
		const FKey Key = Name == CombatMenuKeys::CONFIRM_ACTION_NAME ? CombatMenuKeys::GetConfirmKeyboard() : CombatMenuKeys::GetConfirmSpaceKeyboard();
		Out += FString::Printf(TEXT("\n  %s (press the lit row in a list, else confirm the highlighted target, B-582b, S-89): %s / -"), Name, *Key.GetDisplayName().ToString());
	}
	for (const CombatMenuKeys::FMenuNavKey &Nav : CombatMenuKeys::GetMenuNavKeys())
	{
		Out += FString::Printf(TEXT("\n  %s (%s, B-582c): %s"), Nav.ActionName, Nav.What, *Nav.Key.GetDisplayName().ToString());
	}
	return Out;
}

const TArray<FCombatMenuKey> &ACombatPlayerController::GetMenuKeys()
{
	// Q-093, Q-391, D-063, D-258
	static const TArray<FCombatMenuKey> Keys = {
		{TEXT("IA_Combat_MenuDefend"), EPieMenuCategory::Defend, EKeys::R, EKeys::Gamepad_RightShoulder},
		{TEXT("IA_Combat_MenuInfusionSource"), EPieMenuCategory::CycleSource, EKeys::R, EKeys::Gamepad_LeftShoulder},
		{TEXT("IA_Combat_MenuInfusionLevel"), EPieMenuCategory::CycleLevel, EKeys::T, EKeys::Gamepad_RightShoulder},
		{TEXT("IA_Combat_MenuAttack"), EPieMenuCategory::Attack, EKeys::One, EKeys::Gamepad_FaceButton_Bottom},
		{TEXT("IA_Combat_MenuSkills"), EPieMenuCategory::Skills, EKeys::Two, EKeys::Gamepad_FaceButton_Left},
		{TEXT("IA_Combat_MenuItems"), EPieMenuCategory::Items, EKeys::Three, EKeys::Gamepad_FaceButton_Top},
		{TEXT("IA_Combat_MenuBack"), EPieMenuCategory::Back, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right},
		{TEXT("IA_Combat_MenuBackEscape"), EPieMenuCategory::Back, EKeys::Escape, EKeys::Invalid},
		// D-281
		{CombatMenuKeys::BACK_Q_ACTION_NAME, EPieMenuCategory::Back, EKeys::Q, EKeys::Invalid},
		{TEXT("IA_Combat_MenuFlee"), EPieMenuCategory::Flee, EKeys::Five, EKeys::Gamepad_DPad_Down},
		// D-207
		{TEXT("IA_Combat_MenuSwitchWeapon"), EPieMenuCategory::SwitchWeapon, EKeys::Six, EKeys::Gamepad_LeftThumbstick},
		{TEXT("IA_Combat_MenuChangeRing"), EPieMenuCategory::ChangeRing, EKeys::Seven, EKeys::Gamepad_DPad_Right},
		// D-263, D-258
		{TEXT("IA_Combat_MenuPosition"), EPieMenuCategory::MoveRow, EKeys::Four, EKeys::Gamepad_DPad_Up},
		{TEXT("IA_Combat_MenuEndTurn"), EPieMenuCategory::EndTurn, EKeys::G, EKeys::Gamepad_DPad_Left},
	};
	return Keys;
}

UDefenseSystem *ACombatPlayerController::GetDefenseSystem() const
{
	if (UGameInstance *GI = GetGameInstance())
	{
		return WoRFight::Get<UDefenseSystem>(GI);
	}
	return nullptr;
}


#include "UI/Combat/Battle/BattleHUDWidget.h"

#include "Save/SaveSubsystem.h"
#include "Character/PlayerBuild.h"
#include "WoRGameNames.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/CombatConstants.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Camera/CombatCameraDirector.h"
#include "EngineUtils.h"
#include "Combat/CombatPresentationComponent.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Tier/CombatTier.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/StatusBarStateComponent.h"
#include "Combat/Actions/ActionPipsText.h"
#include "Combat/TurnManager.h"
#include "Combat/WoRFightSubsystem.h"
#include "GAS/Abilities/WoRSkillAbilities.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GAS/WoREffectMirrorComponent.h"
#include "HAL/IConsoleManager.h"
#include "Loadout/LoadoutComponent.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"
#include "Player/TurnStateComponent.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "UI/Combat/Battle/BattleCommandMenuWidget.h"
#include "UI/Combat/Battle/BattleIntelWidget.h"
#include "UI/Combat/Battle/TurnHexWidget.h"
#include "Trial/TrialRunSubsystem.h"
#include "Widgets/Layout/Anchors.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "BattleHUD"

namespace BattleHUDStyle
{
	// TODO: style pass (placeholder until the CommonUI screens, D-024).
	using namespace BattleCardStyle;
	constexpr float ScreenMargin = 24.0f;
	constexpr float StatusPanelWidth = 640.0f;

	const FLinearColor PanelColor(0.0f, 0.0f, 0.0f, 0.85f);

	// D-254
	const FVector2D RightColumnAnchor(1.0f, 0.0f);
	const FVector2D PartyAnchor(0.0f, 1.0f);
	const FVector2D StatusPanelAnchor(0.5f, 0.5f);
	constexpr float CardGap = 8.0f;
	constexpr float RightColumnGap = 16.0f;
	// shortcut: the command menu sits a fixed height above the bottom margin, not the featured card's real height, upgrade to the card's measured height if its lines outgrow this.
	// TODO: tune in PIE.
	// OBSOLETE (B-436g): FeaturedCardReserve only; the menu stacks on the card in the party column (MenuCardGap); used only by GetCommandMenuOffset.
	constexpr float FeaturedCardReserve = 250.0f;
	// D-260
	constexpr float MenuCardGap = 10.0f;
	const FVector2D MenuHintsAnchor(1.0f, 1.0f);  // D-258

	const FVector2D DamageNumberAlignment(0.5f, 1.0f);

	// D-263
	const FVector2D TargetMarkerAlignment(0.5f, 1.0f);
	constexpr float TargetMarkerLift = 40.0f;		  // cm above the head. TODO: tune in PIE
	constexpr float TargetMarkerStepSeconds = 0.033f;
}

namespace BattleHUDBuild
{
	using BattleHUDCard::AddText;

	USizeBox *MakeTurnHex(UWidgetTree *Tree)
	{
		USizeBox *Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetContent(Tree->ConstructWidget<UTurnHexWidget>(UTurnHexWidget::StaticClass()));
		Box->SetVisibility(ESlateVisibility::Collapsed);
		return Box;
	}

	void PushTurnHexes(UPanelWidget *Strip, const TArray<FBattleTurnHex> &Hexes, int32 KeptSlots, bool bShown)
	{
		if (!Strip)
		{
			return;
		}
		Strip->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		for (int32 Index = 0; Index < Strip->GetChildrenCount(); ++Index)
		{
			USizeBox *Box = Cast<USizeBox>(Strip->GetChildAt(Index));
			UTurnHexWidget *Hex = Box ? Cast<UTurnHexWidget>(Box->GetContent()) : nullptr;
			if (!Hex)
			{
				continue;
			}
			if (!Hexes.IsValidIndex(Index))
			{
				const float Size = Index == 0 ? BattleHUDView::CURRENT_TURN_HEX_SIZE : BattleHUDView::NEXT_TURN_HEX_SIZE;
				Box->SetWidthOverride(Size);
				Box->SetHeightOverride(Size);
				Box->SetVisibility(Index < KeptSlots ? ESlateVisibility::Hidden : ESlateVisibility::Collapsed);
				continue;
			}
			const FBattleTurnHex &Data = Hexes[Index];
			Box->SetWidthOverride(Data.Size);
			Box->SetHeightOverride(Data.Size);
			Hex->SetHex(Data.Portrait.Get(), Data.Border, Data.bCurrent ? BattleHUDView::CURRENT_TURN_HEX_BORDER : BattleHUDView::NEXT_TURN_HEX_BORDER);
			Box->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}

	UCanvasPanelSlot *Place(UCanvasPanel *Canvas, UWidget *Widget, const FVector2D &Anchor, const FVector2D &Offset)
	{
		UCanvasPanelSlot *CanvasSlot = Canvas->AddChildToCanvas(Widget);
		if (CanvasSlot)
		{
			CanvasSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
			CanvasSlot->SetAlignment(Anchor);
			CanvasSlot->SetPosition(Offset);
			CanvasSlot->SetAutoSize(true);
		}
		return CanvasSlot;
	}

	FVector2D Inset(const FVector2D &Anchor)
	{
		const float X = Anchor.X < 0.5f ? BattleHUDStyle::ScreenMargin : (Anchor.X > 0.5f ? -BattleHUDStyle::ScreenMargin : 0.0f);
		const float Y = Anchor.Y < 0.5f ? BattleHUDStyle::ScreenMargin : (Anchor.Y > 0.5f ? -BattleHUDStyle::ScreenMargin : 0.0f);
		return FVector2D(X, Y);
	}

	void SetTextSafe(UTextBlock *Text, const FText &Value)
	{
		if (Text)
		{
			Text->SetText(Value);
		}
	}
}

void UBattleHUDWidget::Initialise(const TArray<AActor *> &Party, const TArray<AActor *> &Enemies)
{
	if (bBound)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleHUD] Initialise called twice; ignoring"));
		return;
	}
	ClearFlags(RF_Transactional);
	EnsureDamageNumberPool();
	BoundBuildup = WoRFight::Get<UStatusBuildupManager>(this);

	for (AActor *Actor : Party)
	{
		AddCard(Actor, /*bParty=*/true);
	}
	for (AActor *Actor : Enemies)
	{
		AddCard(Actor, /*bParty=*/false);
	}
	// Q-590
	for (const FBattleHUDCard &Card : Cards)
	{
		FindFace(Card.Actor.Get());
		if (AActor *Fighter = Card.Actor.Get())  // D-270
		{
			Fighter->OnBeginCursorOver.AddUniqueDynamic(this, &UBattleHUDWidget::HandleFighterCursorOver);
			Fighter->OnClicked.AddUniqueDynamic(this, &UBattleHUDWidget::HandleFighterClicked);
		}
	}

	if (USkillEffectManager *Effects = WoRFight::Get<USkillEffectManager>(this))
	{
		BoundEffects = Effects;
		Effects->OnEffectApplied.AddDynamic(this, &UBattleHUDWidget::HandleEffectApplied);
		Effects->OnEffectReapplied.AddDynamic(this, &UBattleHUDWidget::HandleEffectApplied);  // S-149c: a re-cast floats the name too
		Effects->OnEffectRemoved.AddDynamic(this, &UBattleHUDWidget::HandleEffectChanged);
		Effects->OnEffectStacksChanged.AddDynamic(this, &UBattleHUDWidget::HandleEffectCountChanged);
		Effects->OnEffectDurationChanged.AddDynamic(this, &UBattleHUDWidget::HandleEffectCountChanged);
	}
	if (UStatusBuildupManager *Buildup = BoundBuildup.Get())
	{
		Buildup->OnStatusBuildupChanged.AddDynamic(this, &UBattleHUDWidget::HandleBuildupChanged);
	}

	if (UTurnStateComponent *TurnState = UTurnStateComponent::Find(this))
	{
		BoundTurnState = TurnState;
		TurnState->OnTurnStateChanged.AddDynamic(this, &UBattleHUDWidget::HandleTurnStateChanged);
	}
	else if (UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(this))
	{
		BoundTurnManager = TurnManager;
		TurnManager->OnTurnStarted.AddDynamic(this, &UBattleHUDWidget::HandleTurnStarted);
	}
	CurrentTurnNumber = BattleHUDView::ReadTurnNumber(this);
	LastTurnActor = BoundTurnState.IsValid() ? BoundTurnState->GetCurrentActor() : BoundTurnManager.IsValid() ? BoundTurnManager->GetCurrentActor() : nullptr;

	if (UDefenseSystem *Defense = WoRFight::Get<UDefenseSystem>(this))
	{
		BoundDefense = Defense;
		Defense->OnDefenseCueTriggered.AddDynamic(this, &UBattleHUDWidget::HandleDefenseCue);
		Defense->OnDefenseWindowOpened.AddDynamic(this, &UBattleHUDWidget::HandleDefenseWindowOpened);
		// shortcut: server/solo only (the guest's HUD hears no defence events), until the co-op HUD replicates them
		Defense->OnDefenseResolved.AddDynamic(this, &UBattleHUDWidget::HandleDefenseResolved);
		Defense->OnDefenseAttemptResolved.AddDynamic(this, &UBattleHUDWidget::HandleDefenseAttempt);
	}
	// shortcut: server/solo only, as the defence events above, until the co-op HUD replicates them
	if (UActionExecutor *Executor = WoRFight::Get<UActionExecutor>(this))
	{
		BoundExecutor = Executor;
		Executor->OnActionDeferredArmed.AddDynamic(this, &UBattleHUDWidget::HandleActionArmed);
	}
	if (ACombatOrchestrator *Orchestrator = ACombatOrchestrator::FindCurrent(GetWorld()))  // S-91
	{
		BoundOrchestrator = Orchestrator;
		Orchestrator->OnCombatStateChanged.AddDynamic(this, &UBattleHUDWidget::HandleCombatStateChanged);
	}
	// D-263
	if (UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this))
	{
		BoundMenu = Menu;
		Menu->OnTargetHighlighted.AddDynamic(this, &UBattleHUDWidget::HandleTargetHighlighted);
		Menu->OnCommandMenuClosed.AddDynamic(this, &UBattleHUDWidget::HandleCommandMenuClosed);
		Menu->OnCommandMenuReady.AddDynamic(this, &UBattleHUDWidget::HandleCommandMenuReady);
		MarkedTarget = Menu->GetHighlightedTarget();
	}
	else
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleHUD] No command menu subsystem: no target marker, so no enemy HP shows"));
	}

	bBound = true;
	RefreshPools();
	RefreshStatuses();
	RefreshTurnStrip();
	RefreshGear();
	UE_LOG(LogWoRUI, Log, TEXT("[BattleHUD] Initialised: %d party, %d enemy card(s)"), Party.Num(), Enemies.Num());
}

void UBattleHUDWidget::AddCard(AActor *Actor, bool bParty)
{
	if (!Actor)
	{
		return;
	}
	FBattleHUDCard &Card = Cards.AddDefaulted_GetRef();
	Card.Actor = Actor;
	Card.bParty = bParty;
	Card.Name = BattleHUDView::GetCombatantName(Actor);
	if (!bParty)
	{
		Card.TierLine = WoRCombatTier::GetCombatTierText(WoRCombatTier::GetCombatTier(Actor));
	}

	UCharacterDataComponent *CharData = Actor->FindComponentByClass<UCharacterDataComponent>();
	Card.CharData = CharData;
	// D-254
	if (CharData)
	{
		CharData->OnHPChanged.AddDynamic(this, &UBattleHUDWidget::HandlePoolChanged);
		CharData->OnEPChanged.AddDynamic(this, &UBattleHUDWidget::HandlePoolChanged);
		CharData->OnDied.AddDynamic(this, &UBattleHUDWidget::HandleLifeChanged);
		CharData->OnResurrected.AddDynamic(this, &UBattleHUDWidget::HandleLifeChanged);
		// S-24 (Crown, 2026-12-01): EP on every party card. HasUsableEPTarget is the Resonator's gain rule; it hid a Refractor's EP (innate spells, no weapon).
		Card.bShowEP = bParty;
		if (bParty)
		{
			CharData->OnActionsChanged.AddDynamic(this, &UBattleHUDWidget::HandlePoolChanged);
		}
	}
	else
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleHUD] %s has no CharacterDataComponent: its card shows a name only"), *Actor->GetName());
		Card.bShowEP = false;
	}
	if (UWoREffectMirrorComponent *Mirror = Actor->FindComponentByClass<UWoREffectMirrorComponent>())
	{
		BoundMirrors.Add(Mirror);
		Mirror->OnHeldSnapshotChanged.AddDynamic(this, &UBattleHUDWidget::HandleHeldSnapshotChanged);
	}
	if (UCombatPresentationComponent *Presentation = UCombatPresentationComponent::Find(Actor))
	{
		BoundPresentations.Add(Presentation);
		Presentation->OnHitDetailShown.AddDynamic(this, &UBattleHUDWidget::HandleHitShown);
	}

	const UWorld *World = GetWorld();
	const bool bGuest = World && World->GetNetMode() == NM_Client;
	UStatusBarStateComponent *BarState = Actor->FindComponentByClass<UStatusBarStateComponent>();
	const UStatusBuildupManager *Buildup = BoundBuildup.Get();
	if (!bGuest && Buildup)
	{
		SetCardBuildup(Card, Buildup->GetStatusBarBuildup(Actor), CombatConstants::STATUS_EFFECT_THRESHOLD,
					   Buildup->GetPendingElement(Actor), /*Source=*/nullptr);
	}
	else if (BarState && BarState->GetBar().Max > 0.0f)
	{
		const FReplicatedStatusBar &Bar = BarState->GetBar();
		SetCardBuildup(Card, Bar.Current, Bar.Max, Bar.PendingElement, Bar.Source);
	}
	else
	{
		SetCardBuildup(Card, 0.0f, CombatConstants::STATUS_EFFECT_THRESHOLD, ESpellElement::None, /*Source=*/nullptr);
	}
	if (bGuest && BarState)
	{
		BoundBarStates.Add(BarState);
		BarState->OnBarChanged.AddDynamic(this, &UBattleHUDWidget::HandleBuildupChanged);
	}

	if (ULoadoutComponent *Loadout = bParty ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr)
	{
		Card.Loadout = Loadout;
		Loadout->OnLoadoutChanged.AddDynamic(this, &UBattleHUDWidget::HandleLoadoutChanged);
		Loadout->OnActiveWeaponChanged.AddDynamic(this, &UBattleHUDWidget::HandleActiveWeaponChanged);
	}
}

void UBattleHUDWidget::Teardown()
{
	if (!bBound)
	{
		return;
	}
	IntelCameraSubject.Reset();
	FaceCaptures.Reset();
	FaceTargets.Reset();
	for (const FBattleHUDCard &Card : Cards)
	{
		if (AActor *Fighter = Card.Actor.Get())
		{
			Fighter->OnBeginCursorOver.RemoveDynamic(this, &UBattleHUDWidget::HandleFighterCursorOver);
			Fighter->OnClicked.RemoveDynamic(this, &UBattleHUDWidget::HandleFighterClicked);
		}
		if (UCharacterDataComponent *CharData = Card.CharData.Get())
		{
			CharData->OnHPChanged.RemoveDynamic(this, &UBattleHUDWidget::HandlePoolChanged);
			CharData->OnEPChanged.RemoveDynamic(this, &UBattleHUDWidget::HandlePoolChanged);
			CharData->OnActionsChanged.RemoveDynamic(this, &UBattleHUDWidget::HandlePoolChanged);
			CharData->OnDied.RemoveDynamic(this, &UBattleHUDWidget::HandleLifeChanged);
			CharData->OnResurrected.RemoveDynamic(this, &UBattleHUDWidget::HandleLifeChanged);
		}
		if (ULoadoutComponent *Loadout = Card.Loadout.Get())
		{
			Loadout->OnLoadoutChanged.RemoveDynamic(this, &UBattleHUDWidget::HandleLoadoutChanged);
			Loadout->OnActiveWeaponChanged.RemoveDynamic(this, &UBattleHUDWidget::HandleActiveWeaponChanged);
		}
	}
	for (const TWeakObjectPtr<UStatusBarStateComponent> &BarStateRef : BoundBarStates)
	{
		if (UStatusBarStateComponent *BarState = BarStateRef.Get())
		{
			BarState->OnBarChanged.RemoveDynamic(this, &UBattleHUDWidget::HandleBuildupChanged);
		}
	}
	BoundBarStates.Reset();
	if (UStatusBuildupManager *Buildup = BoundBuildup.Get())
	{
		Buildup->OnStatusBuildupChanged.RemoveDynamic(this, &UBattleHUDWidget::HandleBuildupChanged);
	}
	BoundBuildup.Reset();
	for (const TWeakObjectPtr<UWoREffectMirrorComponent> &MirrorRef : BoundMirrors)
	{
		if (UWoREffectMirrorComponent *Mirror = MirrorRef.Get())
		{
			Mirror->OnHeldSnapshotChanged.RemoveDynamic(this, &UBattleHUDWidget::HandleHeldSnapshotChanged);
		}
	}
	BoundMirrors.Reset();
	for (const TWeakObjectPtr<UCombatPresentationComponent> &PresentationRef : BoundPresentations)
	{
		if (UCombatPresentationComponent *Presentation = PresentationRef.Get())
		{
			Presentation->OnHitDetailShown.RemoveDynamic(this, &UBattleHUDWidget::HandleHitShown);
		}
	}
	BoundPresentations.Reset();
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DamageNumberTimer);
	}
	for (FBattleDamageNumber &Number : DamageNumbers)
	{
		HideDamageNumber(Number);
	}
	if (USkillEffectManager *Effects = BoundEffects.Get())
	{
		Effects->OnEffectApplied.RemoveDynamic(this, &UBattleHUDWidget::HandleEffectApplied);
		Effects->OnEffectReapplied.RemoveDynamic(this, &UBattleHUDWidget::HandleEffectApplied);  // S-149c: a re-cast floats the name too
		Effects->OnEffectRemoved.RemoveDynamic(this, &UBattleHUDWidget::HandleEffectChanged);
		Effects->OnEffectStacksChanged.RemoveDynamic(this, &UBattleHUDWidget::HandleEffectCountChanged);
		Effects->OnEffectDurationChanged.RemoveDynamic(this, &UBattleHUDWidget::HandleEffectCountChanged);
	}
	BoundEffects.Reset();
	if (UTurnStateComponent *TurnState = BoundTurnState.Get())
	{
		TurnState->OnTurnStateChanged.RemoveDynamic(this, &UBattleHUDWidget::HandleTurnStateChanged);
	}
	BoundTurnState.Reset();
	if (UTurnManager *TurnManager = BoundTurnManager.Get())
	{
		TurnManager->OnTurnStarted.RemoveDynamic(this, &UBattleHUDWidget::HandleTurnStarted);
	}
	BoundTurnManager.Reset();
	if (UDefenseSystem *Defense = BoundDefense.Get())
	{
		Defense->OnDefenseCueTriggered.RemoveDynamic(this, &UBattleHUDWidget::HandleDefenseCue);
		Defense->OnDefenseWindowOpened.RemoveDynamic(this, &UBattleHUDWidget::HandleDefenseWindowOpened);
		Defense->OnDefenseResolved.RemoveDynamic(this, &UBattleHUDWidget::HandleDefenseResolved);
		Defense->OnDefenseAttemptResolved.RemoveDynamic(this, &UBattleHUDWidget::HandleDefenseAttempt);
	}
	BoundDefense.Reset();
	if (UActionExecutor *Executor = BoundExecutor.Get())
	{
		Executor->OnActionDeferredArmed.RemoveDynamic(this, &UBattleHUDWidget::HandleActionArmed);
	}
	BoundExecutor.Reset();
	if (ACombatOrchestrator *Orchestrator = BoundOrchestrator.Get())
	{
		Orchestrator->OnCombatStateChanged.RemoveDynamic(this, &UBattleHUDWidget::HandleCombatStateChanged);
	}
	BoundOrchestrator.Reset();
	if (UCombatCommandMenuSubsystem *Menu = BoundMenu.Get())
	{
		Menu->OnTargetHighlighted.RemoveDynamic(this, &UBattleHUDWidget::HandleTargetHighlighted);
		Menu->OnCommandMenuClosed.RemoveDynamic(this, &UBattleHUDWidget::HandleCommandMenuClosed);
		Menu->OnCommandMenuReady.RemoveDynamic(this, &UBattleHUDWidget::HandleCommandMenuReady);
	}
	BoundMenu.Reset();
	MarkedTarget.Reset();
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TargetMarkerTimer);
		World->GetTimerManager().ClearTimer(LowHPPulseTimer);
	}
	bBound = false;
}

void UBattleHUDWidget::HandleTargetHighlighted(AActor *Actor, AActor *Target, int32 TargetCount)
{
	SetMarkedTarget(Target);
}

void UBattleHUDWidget::HandleCommandMenuClosed()
{
	SetMarkedTarget(nullptr);
	RefreshHPGhost();
}

void UBattleHUDWidget::HandleCommandMenuReady(const TArray<FPieMenuButtonData> &Buttons)
{
	RefreshHPGhost();
}

void UBattleHUDWidget::RefreshHPGhost()
{
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	const FInfusionCostPreview Cost = Menu ? Menu->GetTargetStepCostPreview() : FInfusionCostPreview();
	const AActor *Caster = Menu ? Menu->GetCurrentActor() : nullptr;
	bool bChanged = false;
	for (FBattleHUDCard &Card : Cards)
	{
		const UCharacterDataComponent *CharData = Card.CharData.Get();
		const bool bShows = Card.bParty && Caster && Card.Actor.Get() == Caster && CharData && Cost.HP > 0;
		const float Fraction = bShows ? BattleHUDView::PoolFraction(Cost.HP, CharData->MaxHP) : 0.0f;
		const bool bKills = bShows && Cost.bWouldKill;
		bChanged |= Fraction != Card.HPGhostFraction || bKills != Card.bHPGhostKills;
		Card.HPGhostFraction = Fraction;
		Card.bHPGhostKills = bKills;
	}
	if (bChanged)
	{
		PushToWidgets();
		UpdateLowHPPulse();
	}
}

int32 UBattleHUDWidget::GetMarkedCardIndex() const
{
	const AActor *Target = MarkedTarget.Get();
	return Target ? Cards.IndexOfByPredicate([Target](const FBattleHUDCard &Card) { return !Card.bParty && Card.Actor.Get() == Target; })
				  : INDEX_NONE;
}

void UBattleHUDWidget::SetMarkedTarget(AActor *Target)
{
	MarkedTarget = Target;
	const int32 Marked = GetMarkedCardIndex();
	for (int32 Index = 0; Index < Cards.Num(); ++Index)
	{
		FBattleHUDCard &Card = Cards[Index];
		if (!Card.bParty && Card.Frame)
		{
			Card.Frame->SetVisibility(Index == Marked ? ESlateVisibility::Hidden : ESlateVisibility::Collapsed);
		}
		// S-57: a lit ally has no marker over its head (GetMarkedCardIndex is enemies only), so its party card lights
		const bool bTargeted = Card.bParty && Target && Card.Actor.Get() == Target;
		if (bTargeted != Card.bTargeted)
		{
			Card.bTargeted = bTargeted;
			BattleHUDCard::Push(Card);
		}
	}
	UWorld *World = GetWorld();
	if (!World)
	{
		return;
	}
	const UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this);
	if (Marked == INDEX_NONE && !(Menu && Menu->IsSingleTargetPickerOpen()))
	{
		World->GetTimerManager().ClearTimer(TargetMarkerTimer);
		LastHoverPointer.Reset();
		return;
	}
	PlaceTargetMarker();
	if (!World->GetTimerManager().IsTimerActive(TargetMarkerTimer))
	{
		World->GetTimerManager().SetTimer(TargetMarkerTimer, this, &UBattleHUDWidget::PlaceTargetMarker, BattleHUDStyle::TargetMarkerStepSeconds,
										  /*bLoop=*/true);
	}
}

void UBattleHUDWidget::PlaceTargetMarker()
{
	HoverFighterUnderPointer();
	const int32 Marked = GetMarkedCardIndex();
	UBorder *Frame = Cards.IsValidIndex(Marked) ? Cards[Marked].Frame.Get() : nullptr;
	APlayerController *PC = GetOwningPlayer();
	if (!Frame || bIntelOpen)
	{
		return;
	}
	if (!PC)
	{
		Frame->SetVisibility(ESlateVisibility::Visible);
		return;
	}
	FVector Feet;
	float Height = 0.0f;
	UCombatCameraDirector::GetTargetShape(Cards[Marked].Actor.Get(), Feet, Height);
	FVector2D Point;
	const FVector Head = Feet + FVector::UpVector * (Height + BattleHUDStyle::TargetMarkerLift);
	if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Head, Point, /*bPlayerViewportRelative=*/false))
	{
		Frame->SetVisibility(ESlateVisibility::Hidden);
		return;
	}
	if (UCanvasPanelSlot *MarkerSlot = Cast<UCanvasPanelSlot>(Frame->Slot))
	{
		MarkerSlot->SetPosition(Point);
	}
	Frame->SetVisibility(ESlateVisibility::Visible);
}

void UBattleHUDWidget::CloseIntelForFight(const TCHAR *Why)
{
	if (!bIntelOpen)
	{
		return;
	}
	UE_LOG(LogWoRUI, Log, TEXT("[BattleHUD] Intel closes: %s"), Why);
	CloseIntel();
}

void UBattleHUDWidget::HandleDefenseCue(AActor *Defender, float TimeUntilWindow)
{
	if (Cards.ContainsByPredicate([Defender](const FBattleHUDCard &Card) { return Card.bParty && Card.Actor.Get() == Defender; }))
	{
		CloseIntelForFight(TEXT("a guard prompt"));
	}
}

void UBattleHUDWidget::HandleDefenseWindowOpened(AActor *Defender, float AttackSize, float WindowDuration)
{
	HandleDefenseCue(Defender, 0.0f);
}

void UBattleHUDWidget::HandleDefenseResolved(AActor *Defender, AActor *Attacker, EDefenseType DefenseType, bool bPerfect,
											 int32 ImpactIndex, float AttackEnergyCost)
{
	// S-10: a party member's own guard has its prompt word (DefensePromptWidget); an enemy's showed nothing
	const bool bParty = Cards.ContainsByPredicate([Defender](const FBattleHUDCard &Card) { return Card.bParty && Card.Actor.Get() == Defender; });
	if (bParty || DefenseType == EDefenseType::None)
	{
		return;
	}
	ShowFloatingText(Defender, FCombatHitShown(), DamageNumberView::MakeDefendedStyle(DefenseType, bPerfect));
}

void UBattleHUDWidget::HandleDefenseAttempt(AActor *Defender, AActor *Attacker, EDefenseAttemptResult Result, int32 ImpactIndex,
											float TimingSeconds)
{
	// enemies keep S-10's words for what they stopped (HandleDefenseResolved); the party sees every attempt (S-118)
	const bool bParty = Cards.ContainsByPredicate([Defender](const FBattleHUDCard &Card) { return Card.bParty && Card.Actor.Get() == Defender; });
	if (bParty)
	{
		FDamageNumberStyle Style = DamageNumberView::MakeAttemptStyle(Result);
		if (const UDefenseSystem *Defense = BoundDefense.Get())
		{
			Style.Text = Defense->GetShownAttemptName(Defender, Result);  // S-152: Guarding while Defend holds
		}
		ShowFloatingText(Defender, FCombatHitShown(), Style);
	}
}

void UBattleHUDWidget::HandleActionArmed(AActor *Caster, const FAction &Action, int32 DelayTurns)
{
	const USkillDataBase *Skill = WoRSkillAbilities::GetActionSkill(Action);
	if (!Caster || !Skill)
	{
		return;
	}
	ShowFloatingText(Caster, FCombatHitShown(), DamageNumberView::MakeGatheringStyle(FText::FromString(Skill->Name)));
	UE_LOG(LogWoRCombat, Log, TEXT("[BattleHUD] %s gathers %s: it lands in %d turn(s)"), *GetNameSafe(Caster), *Skill->Name, DelayTurns);
}

void UBattleHUDWidget::HandleCombatStateChanged(ECombatState NewState)
{
	if (NewState != ECombatState::InProgress && NewState != ECombatState::Initializing)
	{
		CloseIntelForFight(TEXT("the fight ended"));
	}
}

void UBattleHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	PushToWidgets();
	SetMarkedTarget(MarkedTarget.Get());
}

void UBattleHUDWidget::NativeDestruct()
{
	Teardown();
	Super::NativeDestruct();
}

TSharedRef<SWidget> UBattleHUDWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel *Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		WidgetTree->RootWidget = Canvas;

		// D-263
		UCanvasPanel *Markers = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TargetMarkers"));
		Markers->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		EnemyColumn = Markers;
		if (UCanvasPanelSlot *MarkersSlot = Canvas->AddChildToCanvas(Markers))
		{
			MarkersSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			MarkersSlot->SetOffsets(FMargin(0.0f));
		}

		UVerticalBox *RightColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RightColumn"));
		RightColumn->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		// D-264
		UHorizontalBox *RowStrip = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TurnOrderRow"));
		UVerticalBox *ColumnStrip = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TurnOrderColumn"));
		for (int32 Index = 0; Index < BattleHUDView::MAX_TURNS_SHOWN; ++Index)
		{
			const float Gap = Index == 0 ? 0.0f : BattleHUDView::TURN_HEX_GAP;
			if (UHorizontalBoxSlot *HexSlot = RowStrip->AddChildToHorizontalBox(BattleHUDBuild::MakeTurnHex(WidgetTree)))
			{
				HexSlot->SetVerticalAlignment(VAlign_Center);
				HexSlot->SetPadding(FMargin(Gap, 0.0f, 0.0f, 0.0f));
			}
			if (UVerticalBoxSlot *HexSlot = ColumnStrip->AddChildToVerticalBox(BattleHUDBuild::MakeTurnHex(WidgetTree)))
			{
				HexSlot->SetHorizontalAlignment(HAlign_Center);
				HexSlot->SetPadding(FMargin(0.0f, Gap, 0.0f, 0.0f));
			}
		}
		for (UPanelWidget *Strip : {static_cast<UPanelWidget *>(RowStrip), static_cast<UPanelWidget *>(ColumnStrip)})
		{
			if (UVerticalBoxSlot *TurnSlot = RightColumn->AddChildToVerticalBox(Strip))
			{
				TurnSlot->SetHorizontalAlignment(HAlign_Right);
				TurnSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BattleHUDStyle::RightColumnGap));
			}
		}
		TurnRow = RowStrip;
		TurnColumn = ColumnStrip;
		BattleHUDBuild::Place(Canvas, RightColumn, BattleHUDStyle::RightColumnAnchor, BattleHUDBuild::Inset(BattleHUDStyle::RightColumnAnchor));

		// D-260
		UVerticalBox *PartyColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PartyColumn"));
		PartyColumn->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (CommandMenu)
		{
			UOverlay *Holder = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("CommandMenuHolder"));
			Holder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			Holder->AddChild(CommandMenu);
			MenuHolder = Holder;
			if (UVerticalBoxSlot *MenuSlot = PartyColumn->AddChildToVerticalBox(Holder))
			{
				MenuSlot->SetHorizontalAlignment(HAlign_Left);
				MenuSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BattleHUDStyle::MenuCardGap));
			}
		}
		UOverlay *PartyRow = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("PartyCards"));
		PartyRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (UVerticalBoxSlot *RowSlot = PartyColumn->AddChildToVerticalBox(PartyRow))
		{
			RowSlot->SetHorizontalAlignment(HAlign_Left);
		}
		BattleHUDBuild::Place(Canvas, PartyColumn, BattleHUDStyle::PartyAnchor, BattleHUDBuild::Inset(BattleHUDStyle::PartyAnchor));
		if (UWidget *Hints = CommandMenu ? CommandMenu->GetHintsWidget() : nullptr)
		{
			UOverlay *Holder = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("CornerHints"));
			Holder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			Holder->AddChild(Hints);
			BattleHUDBuild::Place(Canvas, Holder, BattleHUDStyle::MenuHintsAnchor, BattleHUDBuild::Inset(BattleHUDStyle::MenuHintsAnchor));
			CornerHints = Holder;
		}

		for (FBattleHUDCard &Card : Cards)
		{
			UBorder *Frame = BattleHUDCard::Build(WidgetTree, Card, EBattleCardLevel::Battle);
			Frame->SetVisibility(ESlateVisibility::Visible);  // D-261
			Frame->OnMouseButtonDownEvent.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UBattleHUDWidget, HandleCardMouseDown));
			if (Card.bParty)
			{
				if (UOverlaySlot *CardSlot = PartyRow->AddChildToOverlay(Frame))
				{
					CardSlot->SetHorizontalAlignment(HAlign_Left);
					CardSlot->SetVerticalAlignment(VAlign_Bottom);
				}
			}
			else if (UCanvasPanelSlot *MarkerSlot = Markers->AddChildToCanvas(Frame))
			{
				MarkerSlot->SetAnchors(FAnchors(0.0f, 0.0f));
				MarkerSlot->SetAlignment(BattleHUDStyle::TargetMarkerAlignment);
				MarkerSlot->SetAutoSize(true);
				Frame->SetVisibility(ESlateVisibility::Collapsed);
			}
		}

		// OBSOLETE (D-265): the all-status panel has no way to open in play now; kept until the B-591 PIE pass.
		StatusPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StatusPanel"));
		StatusPanel->SetBrushColor(BattleHUDStyle::PanelColor);
		StatusPanel->SetPadding(FMargin(BattleHUDStyle::CardPadding));
		USizeBox *PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		PanelSize->SetWidthOverride(BattleHUDStyle::StatusPanelWidth);
		UVerticalBox *PanelRows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		PanelSize->AddChild(PanelRows);
		StatusPanel->SetContent(PanelSize);
		StatusPanelBody = BattleHUDBuild::AddText(WidgetTree, PanelRows, BattleHUDStyle::LineFontSize);
		BattleHUDBuild::Place(Canvas, StatusPanel, BattleHUDStyle::StatusPanelAnchor, FVector2D::ZeroVector);

		// D-261
		IntelPanel = WidgetTree->ConstructWidget<UBattleIntelWidget>(UBattleIntelWidget::StaticClass(), TEXT("Intel"));
		IntelPanel->SetVisibility(ESlateVisibility::Collapsed);
		IntelPanel->OnStepClicked.BindUObject(this, &UBattleHUDWidget::HandleIntelStepClicked);
		if (UVerticalBoxSlot *IntelSlot = RightColumn->AddChildToVerticalBox(IntelPanel))
		{
			IntelSlot->SetHorizontalAlignment(HAlign_Right);
		}

		BuildDamageNumberWidgets(Canvas);
	}
	return Super::RebuildWidget();
}

void UBattleHUDWidget::RefreshPools()
{
	for (FBattleHUDCard &Card : Cards)
	{
		const UCharacterDataComponent *CharData = Card.CharData.Get();
		if (!CharData)
		{
			continue;
		}
		Card.bAlive = CharData->bIsAlive;
		Card.HPFraction = BattleHUDView::PoolFraction(CharData->CurrentHP, CharData->MaxHP);
		Card.bLowHP = Card.bParty && BattleHUDView::IsLowHP(Card.bAlive, Card.HPFraction);
		Card.HPLine = BattleHUDView::FormatPool(BattleHUDView::GetHPLabel(), CharData->CurrentHP, CharData->MaxHP);
		Card.bBrokenDarkness = CharData->IsBrokenDarkness();
		Card.EPFraction = BattleHUDView::PoolFraction(CharData->CurrentEP, CharData->MaxEP);
		Card.EPLine = Card.bBrokenDarkness ? BattleHUDView::FormatAbsorbLine(CharData->CurrentEP, CharData->MaxEP)
										   : BattleHUDView::FormatPool(BattleHUDView::GetEPLabel(), CharData->CurrentEP, CharData->MaxEP);
		Card.EPColour = Card.bBrokenDarkness ? BattleHUDView::GetOverloadColour(CharData->CurrentEP, CharData->MaxEP)
											 : BattleHUDStyle::TextColor;
		if (Card.bParty)
		{
			// D-254, D-259
			Card.ActionsLine = ActionPipsText::MakeCardActionsLine(CharData->CurrentActions, CharData->GetMaxActions(),
																   CharData->SkillsUsedThisTurn);  // Q-170j
		}
	}
	if (Cards.IsValidIndex(InspectedCard))
	{
		StatusPanelText = BuildInspectText(Cards[InspectedCard]);
	}
	if (CommandMenu)
	{
		CommandMenu->RefreshActionsLine();  // D-260
	}
	PushToWidgets();
	UpdateLowHPPulse();
}

void UBattleHUDWidget::UpdateLowHPPulse()
{
	UWorld *World = GetWorld();
	if (!World)
	{
		return;
	}
	FTimerManager &Timers = World->GetTimerManager();
	const bool bAnyLow = Cards.ContainsByPredicate([](const FBattleHUDCard &Card) { return Card.bLowHP || Card.HPGhostFraction > 0.0f; });
	if (!bAnyLow)
	{
		Timers.ClearTimer(LowHPPulseTimer);
		return;
	}
	if (!Timers.IsTimerActive(LowHPPulseTimer))
	{
		Timers.SetTimer(LowHPPulseTimer, this, &UBattleHUDWidget::StepLowHPPulse, BattleHUDView::LOW_HP_PULSE_STEP_SECONDS, /*bLoop=*/true);
	}
}

void UBattleHUDWidget::StepLowHPPulse()
{
	const UWorld *World = GetWorld();
	const float Opacity = BattleHUDView::GetLowHPPulseOpacity(World ? World->GetTimeSeconds() : 0.0);
	for (const FBattleHUDCard &Card : Cards)
	{
		BattleHUDCard::SetHPPulse(Card, Opacity);
	}
}

TArray<FActiveSkillEffect> UBattleHUDWidget::GetStatusesOf(AActor *Actor) const
{
	if (!Actor)
	{
		return {};
	}
	if (const USkillEffectManager *Effects = BoundEffects.Get())
	{
		return Effects->GetHeldEffects(Actor);
	}
	const UWoREffectMirrorComponent *Mirror = Actor->FindComponentByClass<UWoREffectMirrorComponent>();
	return Mirror ? Mirror->GetHeldSnapshot() : TArray<FActiveSkillEffect>();
}

void UBattleHUDWidget::RefreshStatuses()
{
	TArray<FText> PanelLines;
	for (FBattleHUDCard &Card : Cards)
	{
		const TArray<FActiveSkillEffect> Statuses = GetStatusesOf(Card.Actor.Get());
		Card.StatusLine = BattleHUDView::JoinStatusChips(Statuses);
		Card.Badges = BattleHUDView::MakeEffectBadges(Statuses);  // S-24

		PanelLines.Add(FText::Format(LOCTEXT("StatusPanelName", "{0}:"), Card.Name));
		if (Statuses.IsEmpty())
		{
			PanelLines.Add(LOCTEXT("StatusPanelNone", "  no statuses"));
		}
		for (const FActiveSkillEffect &Status : Statuses)
		{
			PanelLines.Add(FText::Format(LOCTEXT("StatusPanelLine", "  {0}"), BattleHUDView::DescribeStatus(Status)));
		}
	}
	StatusPanelText = Cards.IsValidIndex(InspectedCard) ? BuildInspectText(Cards[InspectedCard])
														: FText::Join(FText::FromString(TEXT("\n")), PanelLines);
	PushToWidgets();
}

FText UBattleHUDWidget::BuildInspectText(const FBattleHUDCard &Card) const
{
	TArray<FText> Lines;
	Lines.Add(Card.Name);
	const UCharacterDataComponent *CharData = Card.CharData.Get();
	if (CharData)
	{
		// D-254
		const FText Identity = WoRPlayerBuild::GetDetailLine(CharData->CharacterData, CharData->PartyMemberId, GetWorld());
		if (!Identity.IsEmpty())
		{
			Lines.Add(Identity);
		}
		Lines.Add(ActionPipsText::MakeActionsLine(CharData->CurrentActions, CharData->GetMaxActions(), CharData->GetActionPointProgress(),
												  CharData->SkillsUsedThisTurn));
		// D-282
		Lines.Add(ActionPipsText::MakeMaxActionsSourceText(CharData->GetMaxActionsBase(), CharData->GetMaxActionsCapacity(),
														   CharData->GetReflexPointsForActions()));
	}
	const TArray<FActiveSkillEffect> Statuses = GetStatusesOf(Card.Actor.Get());
	if (Statuses.IsEmpty())
	{
		Lines.Add(LOCTEXT("InspectNoStatuses", "No statuses"));
	}
	for (const FActiveSkillEffect &Status : Statuses)
	{
		Lines.Add(BattleHUDView::DescribeStatus(Status));
	}
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

void UBattleHUDWidget::InspectCard(int32 CardIndex)
{
	OpenIntel(CardIndex);  // D-261, D-254
}

// D-261

TArray<int32> UBattleHUDWidget::GetIntelCardOrder() const
{
	TArray<int32> Order;
	for (const bool bParty : {true, false})
	{
		for (int32 Index = 0; Index < Cards.Num(); ++Index)
		{
			if (Cards[Index].bParty == bParty)
			{
				Order.Add(Index);
			}
		}
	}
	return Order;
}

void UBattleHUDWidget::OpenIntel(int32 CardIndex)
{
	const int32 Tab = GetIntelCardOrder().IndexOfByKey(CardIndex);
	if (Tab == INDEX_NONE)
	{
		return;
	}
	if (bIntelOpen && IntelTab == Tab)
	{
		CloseIntel();
		return;
	}
	if (bStatusPanelOpen)
	{
		bStatusPanelOpen = false;
		InspectedCard = INDEX_NONE;
	}
	bIntelOpen = true;
	IntelTab = Tab;
	PushToWidgets();
}

void UBattleHUDWidget::ToggleIntel()
{
	if (bIntelOpen)
	{
		CloseIntel();
		return;
	}
	const int32 Featured = GetFeaturedCardIndex();
	const TArray<int32> Order = GetIntelCardOrder();
	OpenIntel(Cards.IsValidIndex(Featured) ? Featured : (Order.IsEmpty() ? INDEX_NONE : Order[0]));
}

void UBattleHUDWidget::StepIntelTab(int32 Delta)
{
	const int32 TabCount = GetIntelCardOrder().Num();
	if (!bIntelOpen || TabCount == 0)
	{
		return;
	}
	SelectIntelTab((IntelTab + Delta % TabCount + TabCount) % TabCount);
}

void UBattleHUDWidget::SelectIntelTab(int32 Tab)
{
	if (!bIntelOpen || !GetIntelCardOrder().IsValidIndex(Tab))
	{
		return;
	}
	IntelTab = Tab;
	PushToWidgets();
}

void UBattleHUDWidget::CloseIntel()
{
	bIntelOpen = false;
	PushToWidgets();
}

void UBattleHUDWidget::CycleIntel()
{
	if (!bIntelOpen)
	{
		ToggleIntel();
		return;
	}
	const TArray<int32> Order = GetIntelCardOrder();
	const bool bOnParty = Order.IsValidIndex(IntelTab) && Cards[Order[IntelTab]].bParty;
	const int32 FirstEnemy = Order.IndexOfByPredicate([this](int32 CardIndex) { return !Cards[CardIndex].bParty; });
	if (bOnParty && FirstEnemy != INDEX_NONE)
	{
		SelectIntelTab(FirstEnemy);
		return;
	}
	CloseIntel();
}

void UBattleHUDWidget::PressIntelKey()
{
	if (IsIntelKeyCycle())
	{
		CycleIntel();
		return;
	}
	ToggleIntel();
}

bool UBattleHUDWidget::IsIntelKeyCycle() const
{
	const UWorld *World = GetWorld();
	const USaveSubsystem *Save = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
	return !Save || Save->IsIntelKeyCycle();
}

void UBattleHUDWidget::HandleIntelStepClicked(int32 Delta)
{
	StepIntelTab(Delta);
}

void UBattleHUDWidget::RefreshIntelPages()
{
	IntelPages.Reset();
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const TArray<int32> Order = GetIntelCardOrder();
	for (int32 Tab = 0; Tab < Order.Num(); ++Tab)
	{
		const FBattleHUDCard &Card = Cards[Order[Tab]];
		if (Tab == IntelTab)
		{
			IntelPages.Add(BattleIntelView::BuildPage(Card, GetStatusesOf(Card.Actor.Get()), Run));
			continue;
		}
		FBattleIntelPage &Page = IntelPages.AddDefaulted_GetRef();
		Page.Actor = Card.Actor;
		Page.bEnemy = !Card.bParty;
		Page.Heading = Card.Name;
		Page.bYou = Card.bParty && BattleIntelView::IsYou(Card.Actor.Get());
		Page.Tab = Page.bYou ? LOCTEXT("IntelYouTab", "You") : Card.Name;
	}
}

FEventReply UBattleHUDWidget::HandleCardMouseDown(FGeometry MyGeometry, const FPointerEvent &MouseEvent)
{
	if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FEventReply(false);
	}
	const int32 Clicked = Cards.IndexOfByPredicate([&MouseEvent](const FBattleHUDCard &Card)
	{
		return Card.Frame && Card.Frame->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition());
	});
	if (Clicked == INDEX_NONE)
	{
		return FEventReply(false);
	}
	// D-270
	if (PickFighter(Cards[Clicked].Actor.Get()))
	{
		return FEventReply(true);
	}
	InspectCard(Clicked);
	return FEventReply(true);
}

bool UBattleHUDWidget::PickFighter(AActor *Fighter)
{
	UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this);
	if (!Fighter || !Menu || !Menu->IsSingleTargetPickerOpen() || bIntelOpen)
	{
		return false;
	}
	Menu->HighlightTarget(Fighter);
	return Menu->GetHighlightedTarget() == Fighter && Menu->ConfirmHighlightedTarget();
}

bool UBattleHUDWidget::PickFighterUnderPointer()
{
	float X = 0.0f;
	float Y = 0.0f;
	const APlayerController *PC = GetOwningPlayer();
	return PC && PC->GetMousePosition(X, Y) && PickFighter(GetOfferedFighterAt(FVector2D(X, Y)));
}

void UBattleHUDWidget::HoverFighterUnderPointer()
{
	float X = 0.0f;
	float Y = 0.0f;
	const APlayerController *PC = GetOwningPlayer();
	UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this);
	if (!PC || !PC->GetMousePosition(X, Y) || !Menu || !Menu->IsSingleTargetPickerOpen())
	{
		return;
	}
	const FVector2D Pointer(X, Y);
	if (bIntelOpen)
	{
		LastHoverPointer = Pointer;
		return;
	}
	const bool bMoved = LastHoverPointer.IsSet() && !LastHoverPointer.GetValue().Equals(Pointer);
	LastHoverPointer = Pointer;
	AActor *Fighter = bMoved ? GetOfferedFighterAt(Pointer) : nullptr;
	if (Fighter && Fighter != Menu->GetHighlightedTarget())
	{
		Menu->HighlightTarget(Fighter);
	}
}

bool UBattleHUDWidget::GetFighterScreenBox(const AActor *Fighter, FBox2D &OutBox, double &OutDistance) const
{
	const APlayerController *PC = GetOwningPlayer();
	if (!Fighter || !PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	FVector Feet;
	float Height = 0.0f;
	UCombatCameraDirector::GetTargetShape(Fighter, Feet, Height);
	const float Radius = Fighter->GetSimpleCollisionRadius();
	OutBox = FBox2D(ForceInit);
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		const FVector Point = Feet + FVector((Corner & 1) ? Radius : -Radius, (Corner & 2) ? Radius : -Radius, (Corner & 4) ? Height : 0.0f);
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(Point, Screen, /*bPlayerViewportRelative=*/false))
		{
			return false;
		}
		OutBox += Screen;
	}
	OutDistance = FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), Feet);
	return true;
}

AActor *UBattleHUDWidget::GetOfferedFighterAt(const FVector2D &Point) const
{
	const UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this);
	if (!Menu || !Menu->IsSingleTargetPickerOpen())
	{
		return nullptr;
	}
	TArray<AActor *> Fighters;
	TArray<FBox2D> Boxes;
	TArray<double> Distances;
	for (const TWeakObjectPtr<AActor> &Offered : Menu->GetHighlightTargets())
	{
		FBox2D Box(ForceInit);
		double Distance = 0.0;
		if (GetFighterScreenBox(Offered.Get(), Box, Distance))
		{
			Fighters.Add(Offered.Get());
			Boxes.Add(Box);
			Distances.Add(Distance);
		}
	}
	const int32 Picked = PickNearestBoxAt(Boxes, Distances, Point);
	return Fighters.IsValidIndex(Picked) ? Fighters[Picked] : nullptr;
}

int32 UBattleHUDWidget::PickNearestBoxAt(const TArray<FBox2D> &Boxes, const TArray<double> &Distances, const FVector2D &Point)
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Boxes.Num() && Index < Distances.Num(); ++Index)
	{
		if (Boxes[Index].bIsValid && Boxes[Index].IsInside(Point) && (Best == INDEX_NONE || Distances[Index] < Distances[Best]))
		{
			Best = Index;
		}
	}
	return Best;
}

FString UBattleHUDWidget::GetOfferedFighterBoxesString() const
{
	const UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this);
	if (!Menu || !Menu->IsSingleTargetPickerOpen())
	{
		return TEXT("no single-target pick open");
	}
	FString Out;
	for (const TWeakObjectPtr<AActor> &Offered : Menu->GetHighlightTargets())
	{
		FBox2D Box(ForceInit);
		double Distance = 0.0;
		Out += GetFighterScreenBox(Offered.Get(), Box, Distance)
				   ? FString::Printf(TEXT("  %s: box %.0f,%.0f to %.0f,%.0f, %.0f cm away\n"), *GetNameSafe(Offered.Get()), Box.Min.X,
									 Box.Min.Y, Box.Max.X, Box.Max.Y, Distance)
				   : FString::Printf(TEXT("  %s: off screen\n"), *GetNameSafe(Offered.Get()));
	}
	return Out;
}

void UBattleHUDWidget::HandleFighterCursorOver(AActor *Fighter)
{
	UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this);
	if (Menu && !bIntelOpen)
	{
		Menu->HighlightTarget(Fighter);
	}
}

void UBattleHUDWidget::HandleFighterClicked(AActor *Fighter, FKey ButtonPressed)
{
	if (ButtonPressed == EKeys::LeftMouseButton)
	{
		PickFighter(Fighter);
	}
}

void UBattleHUDWidget::RefreshTurnStrip()
{
	const UWorld *World = GetWorld();
	const USaveSubsystem *Save = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
	TurnsShown = Save ? Save->GetTurnsShown() : BattleHUDView::DEFAULT_TURNS_SHOWN;
	bTurnOrderColumn = Save && Save->IsTurnOrderColumn();
	const TArray<FBattleTurnSlot> Strip = BattleHUDView::ReadTurnStrip(this, CurrentTurnNumber, TurnsShown - 1);
	const AActor *Acting = Strip.IsEmpty() ? nullptr : Strip[0].Actor.Get();
	for (int32 Index = 0; Index < Cards.Num(); ++Index)
	{
		FBattleHUDCard &Card = Cards[Index];
		Card.bActing = Acting && Card.Actor.Get() == Acting;
		if (Card.bActing && Card.bParty)
		{
			LastActingPartyCard = Index;
			FLinearColor Fill;
			UBattleCommandMenuWidget::GetSelectorColoursFor(Card.Actor.Get(), Fill, Card.ActingOutline);
		}
		if (Card.bParty && Card.Actor.IsValid())
		{
			Card.Name = BattleHUDView::GetCombatantName(Card.Actor.Get());  // D-229
		}
	}

	TurnHexes = BattleHUDView::MakeTurnHexes(
		Strip, TurnsShown,
		[this](const AActor *Actor)
		{
			const FBattleHUDCard *Card = Cards.FindByPredicate([Actor](const FBattleHUDCard &Candidate) { return Candidate.Actor.Get() == Actor; });
			return Card && Card->bParty;
		},
		[this](const AActor *Actor) { return FindFace(Actor); });
	TurnLines.Reset();
	for (const FBattleTurnSlot &TurnSlot : Strip)
	{
		const AActor *Actor = TurnSlot.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		const FBattleHUDCard *Card = Cards.FindByPredicate([Actor](const FBattleHUDCard &Candidate) { return Candidate.Actor.Get() == Actor; });
		const FText Name = Card ? Card->Name : BattleHUDView::GetCombatantName(Actor);
		const FText Bonus = TurnSlot.bBonus		 ? LOCTEXT("BonusTurn", " (bonus)")
							: TurnSlot.bExecution ? LOCTEXT("ExecutionTurn", " (charged attack)")
												  : FText::GetEmpty();
		TurnLines.Add(TurnSlot.bCurrent ? FText::Format(LOCTEXT("TurnNow", "> {0}  {1}{2}"), FText::AsNumber(TurnSlot.TurnNumber), Name, Bonus)
									: FText::Format(LOCTEXT("TurnNext", "   {0}  {1}{2}"), FText::AsNumber(TurnSlot.TurnNumber), Name, Bonus));
	}
	PushToWidgets();
}

UTexture *UBattleHUDWidget::FindFace(const AActor *Actor)
{
	if (!Actor)
	{
		return nullptr;
	}
	if (UTextureRenderTarget2D *const *Known = FaceCaptures.Find(Actor))
	{
		return *Known;
	}
	// Q-590
	const FBattleHUDCard *Own = Cards.FindByPredicate([Actor](const FBattleHUDCard &Card) { return Card.Actor.Get() == Actor; });
	TArray<AActor *> Others;
	FVector OtherSide = FVector::ZeroVector;
	int32 OtherSideCount = 0;
	for (const FBattleHUDCard &Card : Cards)
	{
		AActor *Other = Card.Actor.Get();
		if (!Other || Other == Actor)
		{
			continue;
		}
		Others.Add(Other);
		if (Own && Card.bParty != Own->bParty)
		{
			OtherSide += Other->GetActorLocation();
			++OtherSideCount;
		}
	}
	FVector ViewFrom = OtherSideCount > 0 ? OtherSide / OtherSideCount : FVector::ZeroVector;
	const ACombatOrchestrator *Orchestrator = ACombatOrchestrator::FindCurrent(GetWorld());  // S-91
	if (UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr)
	{
		Director->GetIntelViewLocation(const_cast<AActor *>(Actor), ViewFrom);
	}
	UTextureRenderTarget2D *Face = TurnHexFace::Capture(const_cast<AActor *>(Actor), this, ViewFrom, Others);
	FaceCaptures.Add(Actor, Face);
	if (Face)
	{
		FaceTargets.Add(Face);
	}
	return Face;
}

int32 UBattleHUDWidget::GetFeaturedCardIndex() const
{
	if (Cards.IsValidIndex(LastActingPartyCard))
	{
		return LastActingPartyCard;
	}
	return Cards.IndexOfByPredicate([](const FBattleHUDCard &Card) { return Card.bParty; });
}

void UBattleHUDWidget::SetCommandMenu(UBattleCommandMenuWidget *Menu)
{
	if (WidgetTree && WidgetTree->RootWidget)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleHUD] SetCommandMenu after the HUD was built: the menu is not placed"));
		return;
	}
	CommandMenu = Menu;
}

FVector2D UBattleHUDWidget::GetCommandMenuOffset()
{
	return FVector2D(BattleHUDStyle::ScreenMargin,
					 -(BattleHUDStyle::ScreenMargin + BattleHUDStyle::FeaturedCardReserve + BattleHUDStyle::CardGap));
}

void UBattleHUDWidget::LayoutPartyCards()
{
	// S-24 (Crown): every party card full, in party order, never moved on a turn change; the acting card is shown by
	// its outline (bActing) and the command menu stacks above the featured card.
	const int32 Featured = GetFeaturedCardIndex();
	const float CardStep = BattleHUDStyle::CardWidth + 2.0f * BattleHUDStyle::CardPadding + BattleHUDStyle::CardGap;
	float CardX = 0.0f;
	float MenuX = 0.0f;
	for (int32 Index = 0; Index < Cards.Num(); ++Index)
	{
		const FBattleHUDCard &Card = Cards[Index];
		if (!Card.bParty)
		{
			continue;
		}
		BattleHUDCard::SetCompact(Card, false);
		if (UOverlaySlot *CardSlot = Card.Frame ? Cast<UOverlaySlot>(Card.Frame->Slot) : nullptr)
		{
			CardSlot->SetPadding(FMargin(CardX, 0.0f, 0.0f, 0.0f));
		}
		if (Index == Featured)
		{
			MenuX = CardX;
		}
		CardX += CardStep;
	}
	if (UVerticalBoxSlot *MenuSlot = MenuHolder ? Cast<UVerticalBoxSlot>(MenuHolder->Slot) : nullptr)
	{
		MenuSlot->SetPadding(FMargin(MenuX, 0.0f, 0.0f, BattleHUDStyle::MenuCardGap));
	}
}

void UBattleHUDWidget::RefreshGear()
{
	for (FBattleHUDCard &Card : Cards)
	{
		if (!Card.bParty)
		{
			continue;
		}
		const FBattleGearNames Gear = BattleHUDView::ReadGearNames(Card.Actor.Get());
		Card.GearLine = BattleHUDView::FormatGearLine(Gear);
	}
	PushToWidgets();
}

void UBattleHUDWidget::SetCardBuildup(FBattleHUDCard &Card, float Current, float Max, ESpellElement PendingElement, const AActor *Source)
{
	Card.BuildupFraction = BattleHUDView::BuildupFraction(Current, Max);
	Card.CracksShown = BattleHUDView::CountCracksShown(Card.BuildupFraction);
	Card.BuildupColour = BattleHUDView::GetBuildupColour(PendingElement, Source && UBrokenDarknessManager::IsInBDForm(Source));
	Card.BuildupLine = BattleHUDView::FormatBuildupLine(Current, Max);
	// D-190
	const UWorld *World = Card.Actor.IsValid() ? Card.Actor->GetWorld() : nullptr;
	const USaveSubsystem *Save = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
	const bool bHybridBar = Source && UBrokenDarknessManager::IsInBDForm(Source);
	const FText Letter = PendingElement == ESpellElement::Generic || bHybridBar ? FText::GetEmpty() : WoRGameNames::GetElementLetter(PendingElement);
	if (Save && Save->IsElementLettersOn() && !Letter.IsEmpty())
	{
		Card.BuildupLine = FText::Format(LOCTEXT("BuildupWithLetter", "{0} {1}"), Card.BuildupLine, Letter);
	}
}

void UBattleHUDWidget::SetStatusPanelOpen(bool bOpen)
{
	bStatusPanelOpen = bOpen;
	if (bOpen)
	{
		bIntelOpen = false;

		RefreshStatuses();
		return;
	}
	InspectedCard = INDEX_NONE;
	PushToWidgets();
}

void UBattleHUDWidget::PushToWidgets()
{
	for (const FBattleHUDCard &Card : Cards)
	{
		BattleHUDCard::Push(Card);
	}
	LayoutPartyCards();
	BattleHUDBuild::PushTurnHexes(TurnRow, TurnHexes, 0, !bTurnOrderColumn);
	BattleHUDBuild::PushTurnHexes(TurnColumn, TurnHexes, TurnsShown, bTurnOrderColumn);
	BattleHUDBuild::SetTextSafe(StatusPanelBody, StatusPanelText);
	if (StatusPanel)
	{
		StatusPanel->SetVisibility(bStatusPanelOpen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (bIntelOpen)
	{
		RefreshIntelPages();
	}
	if (IntelPanel)
	{
		IntelPanel->SetVisibility(bIntelOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		IntelPanel->Push(IntelPages, IntelTab, IsIntelKeyCycle());
	}
	const ESlateVisibility UnderIntel = bIntelOpen ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible;
	for (UWidget *Piece : {EnemyColumn.Get(), MenuHolder.Get(), CornerHints.Get()})
	{
		if (Piece)
		{
			Piece->SetVisibility(UnderIntel);
		}
	}
	UpdateIntelCamera();
}

void UBattleHUDWidget::UpdateIntelCamera()
{
	const TArray<int32> Order = GetIntelCardOrder();
	AActor *Subject = bIntelOpen && Order.IsValidIndex(IntelTab) ? Cards[Order[IntelTab]].Actor.Get() : nullptr;
	if (Subject == IntelCameraSubject.Get())
	{
		return;
	}
	IntelCameraSubject = Subject;
	const ACombatOrchestrator *Orchestrator = ACombatOrchestrator::FindCurrent(GetWorld());  // S-91
	if (UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr)
	{
		Director->SetIntelSubject(Subject);  // D-262
	}
}

void UBattleHUDWidget::HandlePoolChanged(int32 Current, int32 Max)
{
	RefreshPools();
}

void UBattleHUDWidget::HandleLifeChanged(AActor *Actor)
{
	RefreshPools();
}

void UBattleHUDWidget::HandleEffectChanged(AActor *Target, const FActiveSkillEffect &Effect)
{
	RefreshStatuses();
}

void UBattleHUDWidget::HandleEffectApplied(AActor *Target, const FActiveSkillEffect &Effect)
{
	RefreshStatuses();
	// only an effect that lasts and came from a skill: an instant one shows its own number, gear and permanent ones are always there
	const bool bLastingFromSkill = !Effect.IsInstant() && !Effect.bPermanent && !Effect.bFromGear && !Effect.SourceAbilityName.IsEmpty();
	if (bLastingFromSkill && !Effect.EffectName.IsEmpty())
	{
		// TODO: EffectName is an FString (D-061 debt, as Skill->Name above); the FText bundle name is read once at apply (S-131)
		ShowFloatingText(Target, FCombatHitShown(), DamageNumberView::MakeEffectAppliedStyle(FText::FromString(Effect.EffectName), !Effect.IsDebuff()));
	}
}

void UBattleHUDWidget::HandleEffectCountChanged(AActor *Target, const FActiveSkillEffect &Effect, int32 Count)
{
	RefreshStatuses();
}

void UBattleHUDWidget::HandleHeldSnapshotChanged(AActor *Holder)
{
	RefreshStatuses();
}

void UBattleHUDWidget::HandleTurnStarted(AActor *Actor, int32 TurnNumber)
{
	CurrentTurnNumber = TurnNumber;
	NoteTurnStart(Actor);
	RefreshTurnStrip();
	RefreshStatuses();
	RefreshPools();
}

void UBattleHUDWidget::HandleTurnStateChanged()
{
	if (const UTurnStateComponent *TurnState = BoundTurnState.Get())
	{
		const int32 TurnBefore = CurrentTurnNumber;
		CurrentTurnNumber = FMath::Max(1, TurnState->GetTurnNumber());
		if (CurrentTurnNumber != TurnBefore)
		{
			NoteTurnStart(TurnState->GetCurrentActor());
		}
	}
	RefreshTurnStrip();
	RefreshStatuses();
	RefreshPools();
}

void UBattleHUDWidget::NoteTurnStart(AActor *Actor)
{
	if (Actor && LastTurnActor.Get() == Actor)
	{
		ShowFloatingText(Actor, FCombatHitShown(), DamageNumberView::MakeAgainStyle());
		UE_LOG(LogWoRUI, Log, TEXT("[BattleHUD] %s acts again (a first-strike opening round or a bonus turn)"), *Actor->GetName());
	}
	LastTurnActor = Actor;
}

void UBattleHUDWidget::HandleHitShown(AActor *Target, const FCombatHitShown &Hit)
{
	ShowDamageNumber(Target, Hit);
	// Q-586
	const FBattleHUDCard *Card = Cards.FindByPredicate([Target](const FBattleHUDCard &Candidate) { return Candidate.Actor.Get() == Target; });
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const FName TypeKey = BattleIntelView::GetEnemyTypeKey(Target);
	if (Card && !Card->bParty && Run && !Hit.bHeal && Hit.DamageType != EWoRDamageType::None && !TypeKey.IsNone()
		&& !Run->IsIntelLearned(TypeKey, Hit.DamageType))
	{
		Run->MarkIntelLearned(TypeKey, Hit.DamageType);
		UE_LOG(LogWoRUI, Log, TEXT("[BattleHUD] Intel learned: %s %s"), *TypeKey.ToString(), *UEnum::GetValueAsString(Hit.DamageType));
		PushToWidgets();
	}
}

void UBattleHUDWidget::HandleBuildupChanged(AActor *Target, float Current, float Max, ESpellElement PendingElement, AActor *Source)
{
	FBattleHUDCard *Card = Cards.FindByPredicate([Target](const FBattleHUDCard &Candidate) { return Candidate.Actor.Get() == Target; });
	if (!Card)
	{
		return;
	}
	SetCardBuildup(*Card, Current, Max, PendingElement, Source);
	PushToWidgets();
}

void UBattleHUDWidget::HandleLoadoutChanged(int32 NewLoadoutIndex)
{
	RefreshGear();
}

void UBattleHUDWidget::HandleActiveWeaponChanged(UWeaponData *NewWeapon)
{
	RefreshGear();
}

void UBattleHUDWidget::EnsureDamageNumberPool()
{
	if (DamageNumbers.IsEmpty())
	{
		DamageNumbers.SetNum(DamageNumberView::MAX_NUMBERS);
	}
}

void UBattleHUDWidget::BuildDamageNumberWidgets(UCanvasPanel *Canvas)
{
	EnsureDamageNumberPool();
	for (FBattleDamageNumber &Number : DamageNumbers)
	{
		Number.Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Number.Text->SetJustification(ETextJustify::Center);
		Number.Text->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot *CanvasSlot = Canvas->AddChildToCanvas(Number.Text))
		{
			CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f));
			CanvasSlot->SetAlignment(BattleHUDStyle::DamageNumberAlignment);
			CanvasSlot->SetAutoSize(true);
		}
	}
}

int32 UBattleHUDWidget::GetLiveDamageNumberCount() const
{
	int32 Live = 0;
	for (const FBattleDamageNumber &Number : DamageNumbers)
	{
		Live += Number.bLive ? 1 : 0;
	}
	return Live;
}

void UBattleHUDWidget::ShowDamageNumber(AActor *Target, const FCombatHitShown &Hit)
{
	UWorld *World = GetWorld();
	// Q-391c
	const UCharacterDataComponent *TargetData = Target ? Target->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	const bool bNegated = DamageNumberView::SHOW_NEGATED_CUE &&
						   DamageNumberView::IsNegatedHit(Hit, TargetData && TargetData->IsBrokenDarkness());
	if (!Target || !World || (!bNegated && !DamageNumberView::ShouldShow(Hit)))
	{
		return;
	}
	// D-190
	const USaveSubsystem *Save = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
	const bool bLetters = Save && Save->IsElementLettersOn();
	ShowFloatingText(Target, Hit, bNegated ? DamageNumberView::MakeNegatedStyle(Hit, bLetters) : DamageNumberView::MakeStyle(Hit, bLetters));
}

void UBattleHUDWidget::ShowFloatingText(AActor *Target, const FCombatHitShown &Hit, const FDamageNumberStyle &Style)
{
	UWorld *World = GetWorld();
	if (!Target || !World || Style.Text.IsEmpty())
	{
		return;
	}
	EnsureDamageNumberPool();

	int32 SlotIndex = INDEX_NONE;
	for (int32 Index = 0; Index < DamageNumbers.Num(); ++Index)
	{
		const FBattleDamageNumber &Candidate = DamageNumbers[Index];
		const bool bBetter = SlotIndex == INDEX_NONE || (DamageNumbers[SlotIndex].bLive &&
														 (!Candidate.bLive || Candidate.SpawnTime < DamageNumbers[SlotIndex].SpawnTime));
		if (bBetter)
		{
			SlotIndex = Index;
		}
	}
	if (SlotIndex == INDEX_NONE)
	{
		return;
	}
	// S-118b: the newest starts at the base and pushes the target's live ones up a row: an older one has risen further too, so
	// it stays a full row above (stacked above them, a new one was caught by the older ones' rise: "14" over "Perfect Guard")
	const float NewRowHeight = DamageNumberView::GetRowHeight(Style.FontSize);
	for (int32 Index = 0; Index < DamageNumbers.Num(); ++Index)
	{
		FBattleDamageNumber &Other = DamageNumbers[Index];
		if (Index != SlotIndex && Other.bLive && Other.Target.Get() == Target)
		{
			++Other.StackIndex;
			Other.StackLift += NewRowHeight;
		}
	}

	FBattleDamageNumber &Number = DamageNumbers[SlotIndex];
	Number.Target = Target;
	Number.Hit = Hit;
	Number.Style = Style;
	Number.WorldPoint = Target->GetActorLocation() + FVector(0.0f, 0.0f, Target->GetSimpleCollisionHalfHeight());
	Number.SpawnTime = World->GetTimeSeconds();
	Number.StackIndex = 0;
	Number.StackLift = 0.0f;
	Number.bLive = true;
	if (UTextBlock *Text = Number.Text)
	{
		Text->SetText(Number.Style.Text);
		Text->SetColorAndOpacity(FSlateColor(Number.Style.Colour));
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Number.Style.FontSize;
		Font.OutlineSettings.OutlineSize = Number.Style.OutlineSize;
		Font.OutlineSettings.OutlineColor = Number.Style.OutlineColour;
		Text->SetFont(Font);
		Text->SetRenderOpacity(1.0f);
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	PlaceDamageNumber(Number, Number.SpawnTime);

	++DamageNumbersShown;
	LastDamageNumber = FString::Printf(TEXT("%s on %s"), *DamageNumberView::DescribeStyle(Hit, Number.Style), *Target->GetName());
	UE_LOG(LogWoRUI, Verbose, TEXT("[BattleHUD] Damage number: %s"), *LastDamageNumber);

	if (!World->GetTimerManager().IsTimerActive(DamageNumberTimer))
	{
		World->GetTimerManager().SetTimer(DamageNumberTimer, this, &UBattleHUDWidget::StepDamageNumbers, DamageNumberView::STEP_SECONDS,
										  /*bLoop=*/true);
	}
}

void UBattleHUDWidget::StepDamageNumbers()
{
	UWorld *World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	int32 Live = 0;
	for (FBattleDamageNumber &Number : DamageNumbers)
	{
		if (!Number.bLive)
		{
			continue;
		}
		if (Now - Number.SpawnTime >= DamageNumberView::LIFETIME_SECONDS)
		{
			HideDamageNumber(Number);
			continue;
		}
		PlaceDamageNumber(Number, Now);
		++Live;
	}
	if (Live == 0)
	{
		World->GetTimerManager().ClearTimer(DamageNumberTimer);
	}
}

void UBattleHUDWidget::PlaceDamageNumber(FBattleDamageNumber &Number, double Now)
{
	if (const AActor *Target = Number.Style.bFollowsTarget ? Number.Target.Get() : nullptr)
	{
		Number.WorldPoint = Target->GetActorLocation() + FVector(0.0f, 0.0f, Target->GetSimpleCollisionHalfHeight());
	}
	UTextBlock *Text = Number.Text;
	if (!Text)
	{
		return;
	}
	const float Age = static_cast<float>(Now - Number.SpawnTime);
	FVector2D Point;
	APlayerController *PC = GetOwningPlayer();
	const bool bOnScreen = PC && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Number.WorldPoint, Point,
																							 /*bPlayerViewportRelative=*/false);
	if (!bOnScreen)
	{
		Text->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const float Lift = DamageNumberView::GetRiseOffset(Age) + Number.StackLift;
	if (UCanvasPanelSlot *CanvasSlot = Cast<UCanvasPanelSlot>(Text->Slot))
	{
		CanvasSlot->SetPosition(Point - FVector2D(0.0f, Lift));
	}
	Text->SetRenderOpacity(DamageNumberView::GetOpacity(Age));
	Text->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBattleHUDWidget::HideDamageNumber(FBattleDamageNumber &Number)
{
	Number.bLive = false;
	Number.Target.Reset();
	if (Number.Text)
	{
		Number.Text->SetVisibility(ESlateVisibility::Collapsed);
	}
}

FString UBattleHUDWidget::GetBattleHUDString() const
{
	FString Out = FString::Printf(TEXT("[BattleHUD] bound=%s cards=%d turn=%d statusPanel=%s built=%s"), bBound ? TEXT("yes") : TEXT("no"),
								  Cards.Num(), CurrentTurnNumber, bStatusPanelOpen ? TEXT("open") : TEXT("closed"),
								  WidgetTree && WidgetTree->RootWidget ? TEXT("yes") : TEXT("no"));
	if (Cards.IsValidIndex(InspectedCard))  // D-254
	{
		Out += FString::Printf(TEXT("\n  inspecting %s:\n    %s"), *Cards[InspectedCard].Name.ToString(),
							   *StatusPanelText.ToString().Replace(TEXT("\n"), TEXT("\n    ")));
	}
	if (bIntelOpen && IntelPages.IsValidIndex(IntelTab))
	{
		Out += FString::Printf(TEXT("\n  intel tab %d/%d: %s"), IntelTab + 1, IntelPages.Num(),
							   *BattleIntelView::GetPageString(IntelPages[IntelTab]).Replace(TEXT("\n"), TEXT("\n    ")));
	}
	const int32 Marked = GetMarkedCardIndex();
	Out += FString::Printf(TEXT("\n  target marker (%s): %s"), BoundMenu.IsValid() ? TEXT("follows the picker") : TEXT("no picker bound"), Cards.IsValidIndex(Marked) ? *FString::Printf(TEXT("%s (%s)"), *Cards[Marked].Name.ToString(),
																									   *Cards[Marked].TierLine.ToString())
																				  : TEXT("none"));
	const FBattleHUDCard *LitAlly = Cards.FindByPredicate([](const FBattleHUDCard &Card) { return Card.bTargeted; });
	Out += FString::Printf(TEXT("\n  lit ally card (S-57): %s"), LitAlly ? *LitAlly->Name.ToString() : TEXT("none"));
	const int32 Featured = GetFeaturedCardIndex();
	const FBattleHUDCard *FeaturedCard = Cards.IsValidIndex(Featured) ? &Cards[Featured] : nullptr;
	for (const FBattleHUDCard &Card : Cards)
	{
		Out += FString::Printf(TEXT("\n  %s %s%s%s%s | %s | %s | %s | %s, %d crack(s)"), Card.bParty ? TEXT("party") : TEXT("enemy"),
							   *Card.Name.ToString(), Card.bActing ? TEXT(" (acting)") : TEXT(""),
							   Card.bAlive ? TEXT("") : TEXT(" (down)"), Card.bLowHP ? TEXT(" (low HP, pulsing)") : TEXT(""),
							   *Card.HPLine.ToString(), Card.bShowEP ? *Card.EPLine.ToString() : TEXT("no EP"),
							   Card.StatusLine.IsEmpty() ? TEXT("no statuses") : *Card.StatusLine.ToString(), *Card.BuildupLine.ToString(),
							   Card.CracksShown);
		if (Card.bParty)
		{
			Out += FString::Printf(TEXT(" | gear: %s"), Card.GearLine.IsEmpty() ? TEXT("none") : *Card.GearLine.ToString());
			Out += &Card == FeaturedCard ? TEXT(" | featured (menu above)") : TEXT("");
			if (Card.HPGhostFraction > 0.0f)
			{
				Out += FString::Printf(TEXT(" | HP ghost %.0f%%%s"), Card.HPGhostFraction * 100.0f, Card.bHPGhostKills ? TEXT(" (would kill)") : TEXT(""));
			}
		}
		if (Card.bParty)
		{
			Out += FString::Printf(TEXT(" | %s"), *Card.ActionsLine.ToString());
		}
	}
	for (const FText &Line : TurnLines)
	{
		Out += FString::Printf(TEXT("\n  turn: %s"), *Line.ToString());
	}
	Out += FString::Printf(TEXT("\n  turn order: %s, %d hexagons"), bTurnOrderColumn ? TEXT("column") : TEXT("row"), TurnHexes.Num());
	for (const FBattleTurnHex &Hex : TurnHexes)
	{
		Out += FString::Printf(TEXT("\n  hex: %s | %s | %s | %.0f | face: %s"), *BattleHUDView::GetCombatantName(Hex.Actor.Get()).ToString(),
							   Hex.bCurrent ? TEXT("current") : TEXT("next"), Hex.bParty ? TEXT("party") : TEXT("enemy"), Hex.Size,
							   Hex.Portrait.IsValid() ? *Hex.Portrait->GetName() : TEXT("none (placeholder)"));
	}
	Out += FString::Printf(TEXT("\n  damage numbers: %d live, %d shown, last %s"), GetLiveDamageNumberCount(), DamageNumbersShown,
						   LastDamageNumber.IsEmpty() ? TEXT("none") : *LastDamageNumber);
	return Out;
}

namespace BattleHUDDamageNumberArgs
{
	constexpr int32 Amount = 0;
	constexpr int32 DamageType = 1;
	constexpr int32 Multiplier = 2;
}

static FAutoConsoleCommandWithWorldAndArgs GBattleHUDDamageNumberCommand(
	TEXT("wor.UI.DamageNumber"),
	TEXT("B-391b: preview a damage number on the new battle HUD (this machine only). Args: <amount> [Fire|Slash|Ice|...|Heal] [multiplier, 1 = neutral, 0 = immune]."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World)
	{
		UBattleHUDWidget *HUD = nullptr;
		for (TObjectIterator<UBattleHUDWidget> It; It; ++It)
		{
			if (It->GetWorld() == World && !It->GetCards().IsEmpty())
			{
				HUD = *It;
				break;
			}
		}
		if (!HUD)
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[BattleHUD] wor.UI.DamageNumber: no new battle HUD in this world (wor.UI.NewHUD 1, in a fight)"));
			return;
		}
		FCombatHitShown Hit;
		Hit.Amount = Args.IsValidIndex(BattleHUDDamageNumberArgs::Amount) ? FCString::Atoi(*Args[BattleHUDDamageNumberArgs::Amount]) : 0;
		if (Args.IsValidIndex(BattleHUDDamageNumberArgs::DamageType))
		{
			const FString &TypeName = Args[BattleHUDDamageNumberArgs::DamageType];
			Hit.bHeal = TypeName.Equals(TEXT("Heal"), ESearchCase::IgnoreCase);
			const int64 Type = StaticEnum<EWoRDamageType>()->GetValueByNameString(TypeName);
			if (!Hit.bHeal && Type == INDEX_NONE)
			{
				UE_LOG(LogWoRUI, Warning, TEXT("[BattleHUD] wor.UI.DamageNumber: unknown damage type '%s'; using None"), *TypeName);
			}
			Hit.DamageType = Type == INDEX_NONE ? EWoRDamageType::None : static_cast<EWoRDamageType>(Type);
		}
		Hit.ElementMultiplier = Args.IsValidIndex(BattleHUDDamageNumberArgs::Multiplier) ? FCString::Atof(*Args[BattleHUDDamageNumberArgs::Multiplier]) : 1.0f;
		const FBattleHUDCard *Card = HUD->GetCards().FindByPredicate([](const FBattleHUDCard &Candidate) { return !Candidate.bParty; });
		AActor *Target = Card ? Card->Actor.Get() : HUD->GetCards()[0].Actor.Get();
		HUD->ShowDamageNumber(Target, Hit);
		UE_LOG(LogWoRUI, Display, TEXT("%s"), *HUD->GetBattleHUDString());
	}));

#undef LOCTEXT_NAMESPACE

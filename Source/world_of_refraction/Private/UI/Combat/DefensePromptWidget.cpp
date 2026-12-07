// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/Combat/DefensePromptWidget.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Combat/CombatControl.h"
#include "Combat/Camera/CombatCameraDirector.h"
#include "GameFramework/PlayerController.h"
#include "WoRLog.h"
#include "UI/WoRIconTable.h"
#include "UI/Combat/Battle/DamageNumberView.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "DefensePrompt"

namespace DefensePromptText
{
	// D-061
	FText Window() { return LOCTEXT("Window", "DEFEND!"); }
	FText Missed() { return LOCTEXT("Missed", "Missed"); }
	FText Late() { return LOCTEXT("Late", "Late"); }  // S-93: pressed, but the hit landed
	constexpr int32 NativeFontSize = 32; // TODO: style pass
	constexpr float ShieldIconSize = 96.0f;
	constexpr float ShieldPlatePadding = 12.0f;
	constexpr int32 NativeOutlineSize = 2;
	const FLinearColor NativeBackingColor(0.0f, 0.0f, 0.0f, 0.85f);
	const FVector2D NativeShadowOffset(2.0f, 2.0f);
	// S-17c. TODO: tune in PIE.
	constexpr float OverHeadGap = 20.0f;         // world units above the head
	constexpr float ScreenEdgeMargin = 120.0f;   // pixels: about the shield's height, so it never leaves the screen
	const FVector2D OverHeadAlignment(0.5f, 1.0f);  // centred, its bottom at the point
	// S-82: above a damage number's full rise and one stacked number. TODO: tune in PIE.
	constexpr float ResultLiftPixels = DamageNumberView::RISE_DISTANCE + DamageNumberView::STACK_SPACING;
}

TSharedRef<SWidget> UDefensePromptWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay *Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("PromptRoot"));
		WidgetTree->RootWidget = Root;
		IconPlate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("IconPlate"));
		IconPlate->SetBrushColor(FLinearColor::Transparent);  // S-17: the shield alone, no black square (Crown, 2026-12-01)
		IconPlate->SetPadding(FMargin(DefensePromptText::ShieldPlatePadding));
		ShieldIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ShieldIcon"));
		ShieldIcon->SetDesiredSizeOverride(FVector2D(DefensePromptText::ShieldIconSize));
		IconPlate->SetContent(ShieldIcon);
		IconPlate->SetVisibility(ESlateVisibility::Collapsed);
		if (UOverlaySlot *PlateSlot = Root->AddChildToOverlay(IconPlate))
		{
			PlateSlot->SetHorizontalAlignment(HAlign_Center);
			PlateSlot->SetVerticalAlignment(VAlign_Center);
		}
		UTextBlock *Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PromptText"));
		Text->SetJustification(ETextJustify::Center);
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = DefensePromptText::NativeFontSize;
		Font.OutlineSettings.OutlineSize = DefensePromptText::NativeOutlineSize;
		Font.OutlineSettings.OutlineColor = DefensePromptText::NativeBackingColor;
		Text->SetFont(Font);
		Text->SetShadowOffset(DefensePromptText::NativeShadowOffset);
		Text->SetShadowColorAndOpacity(DefensePromptText::NativeBackingColor);
		if (UOverlaySlot *TextSlot = Root->AddChildToOverlay(Text))
		{
			TextSlot->SetHorizontalAlignment(HAlign_Center);
			TextSlot->SetVerticalAlignment(VAlign_Center);
		}
		PromptText = Text;
	}
	return Super::RebuildWidget();
}

void UDefensePromptWidget::InitialiseForCombat()
{
	if (bBound)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DefensePromptWidget] InitialiseForCombat called twice; ignoring"));
		return;
	}

	ClearFlags(RF_Transactional);

	UDefenseSystem *DefenseSystem = nullptr;
	if (UGameInstance *GI = GetGameInstance())
	{
		DefenseSystem = WoRFight::Get<UDefenseSystem>(GI);
	}
	if (!DefenseSystem)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DefensePromptWidget] DefenseSystem subsystem not available"));
		return;
	}

	DefenseSystem->OnDefenseCueTriggered.AddDynamic(this, &UDefensePromptWidget::HandleDefenseCueTriggered);
	DefenseSystem->OnDefenseWindowOpened.AddDynamic(this, &UDefensePromptWidget::HandleDefenseWindowOpened);
	DefenseSystem->OnDefenseWindowClosed.AddDynamic(this, &UDefensePromptWidget::HandleDefenseWindowClosed);
	DefenseSystem->OnDefenseAttemptResolved.AddDynamic(this, &UDefensePromptWidget::HandleDefenseAttempt);
	CachedDefenseSystem = DefenseSystem;

	HideNow();
	bBound = true;
	UE_LOG(LogTemp, Log, TEXT("[DefensePromptWidget] Initialised - bound to DefenseSystem"));
}

void UDefensePromptWidget::TeardownPrompt()
{
	if (!bBound)
	{
		return;
	}

	if (UDefenseSystem *DefenseSystem = CachedDefenseSystem.Get())
	{
		DefenseSystem->OnDefenseCueTriggered.RemoveDynamic(this, &UDefensePromptWidget::HandleDefenseCueTriggered);
		DefenseSystem->OnDefenseWindowOpened.RemoveDynamic(this, &UDefensePromptWidget::HandleDefenseWindowOpened);
		DefenseSystem->OnDefenseWindowClosed.RemoveDynamic(this, &UDefensePromptWidget::HandleDefenseWindowClosed);
		DefenseSystem->OnDefenseAttemptResolved.RemoveDynamic(this, &UDefensePromptWidget::HandleDefenseAttempt);
	}

	ClearHideTimer();
	CachedDefenseSystem.Reset();
	bBound = false;
}

FString UDefensePromptWidget::GetPromptStateString() const
{
	return FString::Printf(TEXT("[DefensePrompt] bound=%s visible=%s icon=%s text=\"%s\""),
						   bBound ? TEXT("yes") : TEXT("no"),
						   GetVisibility() == ESlateVisibility::Collapsed ? TEXT("no") : TEXT("yes"),
						   IsShowingIcon() ? TEXT("shield") : TEXT("none"),
						   PromptText ? *PromptText->GetText().ToString() : TEXT("<no PromptText>"));
}

bool UDefensePromptWidget::IsShowingIcon() const
{
	return IconPlate && IconPlate->GetVisibility() != ESlateVisibility::Collapsed;
}

FText UDefensePromptWidget::GetShownText() const
{
	return PromptText && PromptText->GetVisibility() != ESlateVisibility::Collapsed ? PromptText->GetText() : FText::GetEmpty();
}

void UDefensePromptWidget::NativeDestruct()
{
	if (bBound)
	{
		TeardownPrompt();
	}
	Super::NativeDestruct();
}

void UDefensePromptWidget::BeginDestroy()
{
	HideTimerHandle.Invalidate();
	if (bBound)
	{
		TeardownPrompt();
	}
	Super::BeginDestroy();
}

void UDefensePromptWidget::HandleDefenseCueTriggered(AActor *Defender, float TimeUntilWindow)
{
	if (IsLocallyControlledDefender(Defender))
	{
		PlaceOverDefender(Defender);
		ShowCue(Defender, TimeUntilWindow);
	}
}

void UDefensePromptWidget::PlaceOverDefender(const AActor *Defender, float ExtraLiftPixels)
{
	const APlayerController *PC = GetOwningPlayer();
	if (!Defender || !PC)
	{
		return;
	}
	FVector Feet;
	float Height = 0.0f;
	UCombatCameraDirector::GetTargetShape(Defender, Feet, Height);
	FVector2D Screen;
	// Relative to this player's viewport, as GetViewportSize and SetPositionInViewport are (split-screen co-op too).
	if (!PC->ProjectWorldLocationToScreen(Feet + FVector(0.0f, 0.0f, Height + DefensePromptText::OverHeadGap), Screen, /*bPlayerViewportRelative=*/true))
	{
		return;  // behind the camera: stays where it last was
	}
	int32 SizeX = 0;
	int32 SizeY = 0;
	PC->GetViewportSize(SizeX, SizeY);
	const float Edge = DefensePromptText::ScreenEdgeMargin;
	Screen.Y -= ExtraLiftPixels;
	Screen.X = FMath::Clamp(Screen.X, Edge, FMath::Max(Edge, SizeX - Edge));
	Screen.Y = FMath::Clamp(Screen.Y, Edge, FMath::Max(Edge, SizeY - Edge));
	SetAnchorsInViewport(FAnchors(0.0f, 0.0f));
	SetAlignmentInViewport(DefensePromptText::OverHeadAlignment);
	SetPositionInViewport(Screen, /*bRemoveDPIScale=*/true);
	UE_LOG(LogWoRUI, Verbose, TEXT("[DefensePromptWidget] cue placed over %s at (%.0f, %.0f)"), *Defender->GetName(), Screen.X, Screen.Y);
}

void UDefensePromptWidget::HandleDefenseWindowOpened(AActor *Defender, float AttackSize, float WindowDuration)
{
	if (IsLocallyControlledDefender(Defender))
	{
		ImpactsJudged = 0;
		ShowPrompt(Defender, WindowDuration, AttackSize);
	}
}

void UDefensePromptWidget::HandleDefenseAttempt(AActor *Defender, AActor *Attacker, EDefenseAttemptResult Result, int32 ImpactIndex, float TimingSeconds)
{
	if (IsLocallyControlledDefender(Defender))
	{
		++ImpactsJudged;
	}
}

TOptional<FDefenseResult> UDefensePromptWidget::GetShownResult(const FDefenseResult &CloseResult, int32 Judged)
{
	return Judged > 0 ? TOptional<FDefenseResult>() : TOptional<FDefenseResult>(CloseResult);
}

void UDefensePromptWidget::HandleDefenseWindowClosed(AActor *Defender, const FDefenseResult &Result)
{
	if (!IsLocallyControlledDefender(Defender))
	{
		return;
	}
	// S-118: a hit with no defence waits briefly for a Too late press, so its word may come just after the close
	const UDefenseSystem *Defense = CachedDefenseSystem.Get();
	const int32 Judged = ImpactsJudged + (Defense && Defense->HasMissedImpactWaiting(Defender) ? 1 : 0);
	const TOptional<FDefenseResult> Shown = GetShownResult(Result, Judged);
	if (!Shown.IsSet())
	{
		UE_LOG(LogWoRUI, Verbose, TEXT("[DefensePromptWidget] window closed for %s: %d impact(s) showed their own words, no close word"), *Defender->GetName(), Judged);
		HideNow();
		return;
	}
	// S-82: the outcome word sits above where the hit's damage number rises, not on it
	PlaceOverDefender(Defender, DefensePromptText::ResultLiftPixels);
	HidePrompt(Shown.GetValue());
}

void UDefensePromptWidget::ShowCue_Implementation(AActor *Defender, float TimeUntilWindow)
{
	// S-17: one flash per impact, from the cue to the impact (DefenseCueRules).
	if (TimeUntilWindow <= 0.0f)
	{
		return;
	}
	if (!ShowShield())
	{
		SetPromptText(DefensePromptText::Window());
	}
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().SetTimer(HideTimerHandle, this, &UDefensePromptWidget::HideNow, TimeUntilWindow, /*bLoop=*/false);
	}
}

void UDefensePromptWidget::ShowPrompt_Implementation(AActor *Defender, float WindowDuration, float AttackSize)
{
	// S-17: the window shows nothing; each impact's cue flashes the shield.
	ClearHideTimer();
	HideNow();
}

void UDefensePromptWidget::HidePrompt_Implementation(const FDefenseResult &Result)
{
	SetPromptText(Result.bSuccess ? FText::Format(LOCTEXT("Success", "{0}!"), WoRGameNames::GetDefenseTypeName(Result.DefenseType))
				  : Result.bWasInWindow ? DefensePromptText::Late()
										: DefensePromptText::Missed());
	ClearHideTimer();
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().SetTimer(HideTimerHandle, this, &UDefensePromptWidget::HideNow,
										  ResultDisplaySeconds, /*bLoop=*/false);
	}
}

bool UDefensePromptWidget::IsLocallyControlledDefender(const AActor *Defender) const
{
	const APawn *Pawn = Cast<APawn>(Defender);
	// TODO(co-op)).
	return Pawn && ((Pawn->IsLocallyControlled() && Pawn->IsPlayerControlled()) || CombatControl::IsPlayerDriven(Pawn));
}

void UDefensePromptWidget::SetPromptText(const FText &Text)
{
	ClearHideTimer();
	if (PromptText)
	{
		PromptText->SetText(Text);
		PromptText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (IconPlate)
	{
		IconPlate->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

bool UDefensePromptWidget::ShowShield()
{
	UTexture2D *Shield = IconPlate && ShieldIcon ? WoRIcons::GetDefendPrompt() : nullptr;
	if (!Shield)
	{
		return false;
	}
	ClearHideTimer();
	ShieldIcon->SetBrushFromTexture(Shield);
	IconPlate->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (PromptText)
	{
		PromptText->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return true;
}

void UDefensePromptWidget::HideNow()
{
	SetVisibility(ESlateVisibility::Collapsed);
}

void UDefensePromptWidget::ClearHideTimer()
{
	if (!HideTimerHandle.IsValid())
	{
		return;
	}
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HideTimerHandle);
	}
}

#undef LOCTEXT_NAMESPACE

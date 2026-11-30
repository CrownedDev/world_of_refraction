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
#include "UI/WoRIconTable.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "DefensePrompt"

namespace DefensePromptText
{
	// B-661 (D-061): the prompt's words. The window is the shield icon; its text only when no icon is set.
	FText Cue() { return LOCTEXT("Cue", "Get ready..."); }
	FText Window() { return LOCTEXT("Window", "DEFEND!"); }
	FText Missed() { return LOCTEXT("Missed", "Missed"); }
	constexpr int32 NativeFontSize = 32; // TODO: style pass
	/** B-661: the shield's size and its plate's padding. */
	constexpr float ShieldIconSize = 96.0f;
	constexpr float ShieldPlatePadding = 12.0f;
	// B-604c: readable on a bright sky and over a fighter (the defend camera puts both behind it): a dark outline and shadow.
	constexpr int32 NativeOutlineSize = 2;
	const FLinearColor NativeBackingColor(0.0f, 0.0f, 0.0f, 0.85f);
	const FVector2D NativeShadowOffset(2.0f, 2.0f);
}

TSharedRef<SWidget> UDefensePromptWidget::RebuildWidget()
{
	// Native fallback layout — only when no WBP skin supplied a tree.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay *Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("PromptRoot"));
		WidgetTree->RootWidget = Root;
		// B-661: the window's shield on a dark plate, readable on a bright sky and over a fighter (B-604c).
		IconPlate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("IconPlate"));
		IconPlate->SetBrushColor(DefensePromptText::NativeBackingColor);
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
	// GC path: don't reach for the world's timer manager — the world may be going too.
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
		ShowCue(Defender, TimeUntilWindow);
	}
}

void UDefensePromptWidget::HandleDefenseWindowOpened(AActor *Defender, float AttackSize, float WindowDuration)
{
	if (IsLocallyControlledDefender(Defender))
	{
		ShowPrompt(Defender, WindowDuration, AttackSize);
	}
}

void UDefensePromptWidget::HandleDefenseWindowClosed(AActor *Defender, const FDefenseResult &Result)
{
	if (IsLocallyControlledDefender(Defender))
	{
		HidePrompt(Result);
	}
}

void UDefensePromptWidget::ShowCue_Implementation(AActor *Defender, float TimeUntilWindow)
{
	SetPromptText(DefensePromptText::Cue());
}

void UDefensePromptWidget::ShowPrompt_Implementation(AActor *Defender, float WindowDuration, float AttackSize)
{
	if (!ShowShield())
	{
		SetPromptText(DefensePromptText::Window()); // no icon set: the word, still no key hint (B-661)
	}
}

void UDefensePromptWidget::HidePrompt_Implementation(const FDefenseResult &Result)
{
	SetPromptText(Result.bSuccess ? FText::Format(LOCTEXT("Success", "{0}!"), WoRGameNames::GetDefenseTypeName(Result.DefenseType))
								  : DefensePromptText::Missed()); // Crown: a failure keeps "Missed"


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
	// Possessed and local, or a Player-controlled party member (local by B-071's TODO(co-op)).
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
	ShieldIcon->SetDesiredSizeOverride(FVector2D(DefensePromptText::ShieldIconSize)); // SetBrushFromTexture took the texture's size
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

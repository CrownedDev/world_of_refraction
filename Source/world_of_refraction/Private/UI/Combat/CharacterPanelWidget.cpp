// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/Combat/CharacterPanelWidget.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "GAS/WoREffectMirrorComponent.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "Combat/StatusBarStateComponent.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Infusion/ClassColors.h"
#include "Infusion/ElementColors.h"
#include "Infusion/HybridSpellColors.h"
#include "Combat/CombatConstants.h"
#include "Party/Party.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/GameInstance.h"
#include "WoRGameNames.h"
#include "Combat/Tier/CombatTier.h"
#include "Loadout/LoadoutComponent.h"
#include "Trial/TrialRunSubsystem.h"

namespace PanelLabels
{
	constexpr const TCHAR *HP = TEXT("HP");
	constexpr const TCHAR *EP = TEXT("EP");
	constexpr const TCHAR *RingDur = TEXT("AD");  // D-107
	constexpr const TCHAR *WeaponDur = TEXT("WD");
	constexpr const TCHAR *Absorb = TEXT("Abs");
	constexpr const TCHAR *Status = TEXT("SB");
}

namespace PanelStyle
{
	// TODO: style pass — placeholder palette for the native effect rows.
	const FLinearColor BuffColor(0.35f, 0.9f, 0.45f);
	const FLinearColor DebuffColor(0.95f, 0.35f, 0.3f);
	const FLinearColor NeutralColor(0.85f, 0.85f, 0.85f);
	constexpr float DeadPanelOpacity = 0.4f;
	constexpr float FullPanelOpacity = 1.0f;
}

namespace PanelGhostConstants
{
	constexpr float DEFAULT_GHOST_ALPHA = 0.25f;
}

UCharacterPanelWidget::UCharacterPanelWidget(const FObjectInitializer &ObjectInitializer)
	: Super(ObjectInitializer)
{
	GhostAlpha = PanelGhostConstants::DEFAULT_GHOST_ALPHA;
}

void UCharacterPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
}

void UCharacterPanelWidget::InitialiseForActor(AActor *InActor)
{
	if (bBound)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CharacterPanel] InitialiseForActor called twice; ignoring"));
		return;
	}

	if (!InActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CharacterPanel] InitialiseForActor called with null actor"));
		return;
	}

	ClearFlags(RF_Transactional);

	UCharacterDataComponent *CharComp = InActor->FindComponentByClass<UCharacterDataComponent>();
	if (!CharComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CharacterPanel] %s has no CharacterDataComponent"),
			   *InActor->GetName());
		return;
	}

	USkillEffectManager *StatusMgr = nullptr;
	UStatusBuildupManager *BuildupMgr = nullptr;
	if (UGameInstance *GI = GetGameInstance())
	{
		StatusMgr = WoRFight::Get<USkillEffectManager>(GI);
		BuildupMgr = WoRFight::Get<UStatusBuildupManager>(GI);
	}

	BoundActor = InActor;
	BoundCharData = CharComp;
	BoundStatusManager = StatusMgr;
	BoundBuildupManager = BuildupMgr;

	CharComp->OnHPChanged.AddDynamic(this, &UCharacterPanelWidget::HandleHPChanged);
	CharComp->OnEPChanged.AddDynamic(this, &UCharacterPanelWidget::HandleEPChanged);
	CharComp->OnDied.AddDynamic(this, &UCharacterPanelWidget::HandleDied);
	if (ULoadoutComponent *Loadout = InActor->FindComponentByClass<ULoadoutComponent>())
	{
		BoundLoadout = Loadout;
		Loadout->OnLoadoutChanged.AddDynamic(this, &UCharacterPanelWidget::HandleLoadoutChanged);
		Loadout->OnActiveWeaponChanged.AddDynamic(this, &UCharacterPanelWidget::HandleActiveWeaponChanged);
	}

	if (StatusMgr)
	{
		StatusMgr->OnEffectApplied.AddDynamic(this, &UCharacterPanelWidget::HandleEffectApplied);
		StatusMgr->OnEffectRemoved.AddDynamic(this, &UCharacterPanelWidget::HandleEffectRemoved);
		StatusMgr->OnEffectDurationChanged.AddDynamic(this, &UCharacterPanelWidget::HandleEffectDurationChanged);
	}
	if (BuildupMgr)
	{
		BuildupMgr->OnStatusBuildupChanged.AddDynamic(this, &UCharacterPanelWidget::HandleStatusBuildupChanged);
	}
	const UWorld *World = GetWorld();
	if (UStatusBarStateComponent *BarState = InActor->FindComponentByClass<UStatusBarStateComponent>(); BarState && World && World->GetNetMode() == NM_Client)
	{
		BoundStatusBarState = BarState;
		BarState->OnBarChanged.AddDynamic(this, &UCharacterPanelWidget::HandleStatusBuildupChanged);
		const FReplicatedStatusBar &Bar = BarState->GetBar();
		if (Bar.Max > 0.0f)
		{
			HandleStatusBuildupChanged(InActor, Bar.Current, Bar.Max, Bar.PendingElement, Bar.Source);
		}
	}
	if (UWoREffectMirrorComponent *Mirror = InActor->FindComponentByClass<UWoREffectMirrorComponent>())
	{
		BoundEffectMirror = Mirror;
		Mirror->OnHeldSnapshotChanged.AddDynamic(this, &UCharacterPanelWidget::HandleHeldSnapshotChanged);
	}

	if (UBrokenDarknessManager *BDManager = InActor->FindComponentByClass<UBrokenDarknessManager>())
	{
		BoundBDManager = BDManager;
		BDManager->OnEnergyAbsorbed.AddDynamic(this, &UCharacterPanelWidget::HandleBDEnergyAbsorbed);
		BDManager->OnOverloadStateChanged.AddDynamic(this, &UCharacterPanelWidget::HandleBDOverloadStateChanged);
		BDManager->OnStacksChanged.AddDynamic(this, &UCharacterPanelWidget::HandleBDStacksChanged);
		BDManager->OnAlignmentChanged.AddDynamic(this, &UCharacterPanelWidget::HandleBDAlignmentChanged);
		BDManager->OnTransformed.AddDynamic(this, &UCharacterPanelWidget::HandleBDTransformed);
	}

	DisplayMode = EPanelDisplayMode::Live;
	RosterData = nullptr;
	SetRenderOpacity(PanelStyle::FullPanelOpacity);
	bRosterLeader = false;
	SetRuntimeRowsVisible(true);

	RefreshEPBarVisibility();

	bBound = true;

	ApplyStaticText();

	UpdatePortrait(GetDisplayData());

	HandleHPChanged(CharComp->CurrentHP, CharComp->MaxHP);
	RefreshEnergyBar();
	ApplyEnergyBarTint();

	SetBarSafe(StatusBar, 0.0f);
	SetTextSafe(StatusText, FString::Printf(TEXT("%s:0/100"), PanelLabels::Status));

	if (!GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UCharacterPanelWidget, RebuildEffectsList)))
	{
		SpawnEffectRowPool();
	}

	RefreshEffectsList();

	UE_LOG(LogTemp, Log, TEXT("[CharacterPanel] Initialised for %s"), *InActor->GetName());
}

void UCharacterPanelWidget::TeardownPanel()
{
	if (!bBound)
	{
		return;
	}

	if (UCharacterDataComponent *CharComp = BoundCharData.Get())
	{
		CharComp->OnHPChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleHPChanged);
		CharComp->OnEPChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleEPChanged);
		CharComp->OnDied.RemoveDynamic(this, &UCharacterPanelWidget::HandleDied);
	}
	if (ULoadoutComponent *Loadout = BoundLoadout.Get())
	{
		Loadout->OnLoadoutChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleLoadoutChanged);
		Loadout->OnActiveWeaponChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleActiveWeaponChanged);
	}
	BoundLoadout.Reset();

	if (USkillEffectManager *StatusMgr = BoundStatusManager.Get())
	{
		StatusMgr->OnEffectApplied.RemoveDynamic(this, &UCharacterPanelWidget::HandleEffectApplied);
		StatusMgr->OnEffectRemoved.RemoveDynamic(this, &UCharacterPanelWidget::HandleEffectRemoved);
		StatusMgr->OnEffectDurationChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleEffectDurationChanged);
	}
	if (UStatusBarStateComponent *BarState = BoundStatusBarState.Get())
	{
		BarState->OnBarChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleStatusBuildupChanged);
	}
	BoundStatusBarState.Reset();
	if (UStatusBuildupManager *BuildupMgr = BoundBuildupManager.Get())
	{
		BuildupMgr->OnStatusBuildupChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleStatusBuildupChanged);
	}

	if (UWoREffectMirrorComponent *Mirror = BoundEffectMirror.Get())
	{
		Mirror->OnHeldSnapshotChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleHeldSnapshotChanged);
	}
	BoundEffectMirror.Reset();

	if (UBrokenDarknessManager *BDManager = BoundBDManager.Get())
	{
		BDManager->OnEnergyAbsorbed.RemoveDynamic(this, &UCharacterPanelWidget::HandleBDEnergyAbsorbed);
		BDManager->OnOverloadStateChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleBDOverloadStateChanged);
		BDManager->OnStacksChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleBDStacksChanged);
		BDManager->OnAlignmentChanged.RemoveDynamic(this, &UCharacterPanelWidget::HandleBDAlignmentChanged);
		BDManager->OnTransformed.RemoveDynamic(this, &UCharacterPanelWidget::HandleBDTransformed);
	}

	BoundActor.Reset();
	BoundCharData.Reset();
	BoundStatusManager.Reset();
	BoundBDManager.Reset();
	bBound = false;
}

void UCharacterPanelWidget::InitialiseForData(UCharacterData *Data, bool bIsLeader, int32 InCurrentHP, int32 InCurrentEP, bool bInBrokenDarkness,
											  int32 InMaxHP, int32 InMaxEP)
{
	ClearFlags(RF_Transactional);

	if (!Data)
	{
		SetVacant();
		return;
	}

	DisplayMode = EPanelDisplayMode::Roster;
	RosterData = Data;
	SetRenderOpacity(PanelStyle::FullPanelOpacity);
	bRosterLeader = bIsLeader;

	ApplyStaticText();
	UpdatePortrait(Data);

	const UTrialRunSubsystem *TrialRun = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const bool bHasCarry = (InCurrentHP != PartyConstants::NO_CARRIED_VITALS) || (TrialRun && TrialRun->IsRunActive());

	SetVitalsRowsVisible(bHasCarry);
	SetStatusRowsVisible(false);

	SetWorldStatsRowVisible(bHasCarry);

	ApplyRosterVitals(Data, InCurrentHP, InCurrentEP, bInBrokenDarkness, InMaxHP, InMaxEP);
}

void UCharacterPanelWidget::ApplyRosterVitals(UCharacterData *Data, int32 InCurrentHP, int32 InCurrentEP, bool bInBrokenDarkness, int32 InMaxHP,
											  int32 InMaxEP)
{
	if (!Data)
	{
		return;
	}

	const int32 MaxHP = InMaxHP > 0 ? InMaxHP : Data->CalculateMaxHealth();
	const int32 MaxEP = InMaxEP > 0 ? InMaxEP : Data->CalculateMaxEnergy();

	const bool bHasCarry = (InCurrentHP != PartyConstants::NO_CARRIED_VITALS);

	const int32 ShowHP = bHasCarry ? FMath::Clamp(InCurrentHP, 0, MaxHP) : MaxHP;

	const bool bBrokenDarkness = bInBrokenDarkness || Data->bBrokenDarknessInnate;
	const int32 UncarriedEP = bBrokenDarkness ? 0 : MaxEP;
	const int32 ShowEP = bHasCarry ? FMath::Clamp(InCurrentEP, 0, MaxEP) : UncarriedEP;

	HandleHPChanged(ShowHP, MaxHP);

	const float EPPercent = (MaxEP > 0) ? (static_cast<float>(ShowEP) / static_cast<float>(MaxEP)) : 0.0f;
	SetBarSafe(EPBar, EPPercent);
	SetTextSafe(EPText, FString::Printf(TEXT("%s:%d/%d"),
										bBrokenDarkness ? PanelLabels::Absorb : PanelLabels::EP,
										ShowEP, MaxEP));
}

void UCharacterPanelWidget::SetVacant()
{
	ClearFlags(RF_Transactional);

	DisplayMode = EPanelDisplayMode::Vacant;
	RosterData = nullptr;
	SetRenderOpacity(PanelStyle::FullPanelOpacity);
	bRosterLeader = false;

	SetTextSafe(NameText, TEXT("Empty"));
	SetTextSafe(ClassElementText, FString());
	SetTextSafe(WorldStatsText, FString());
	SetRuntimeRowsVisible(false);

	if (PortraitImage)
	{
		CachePortraitBrushOnce();
		PortraitImage->SetBrush(DefaultPortraitBrush);
		PortraitImage->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, GhostAlpha));
	}
}

UCharacterData *UCharacterPanelWidget::GetDisplayData() const
{
	switch (DisplayMode)
	{
	case EPanelDisplayMode::Live:
	{
		const UCharacterDataComponent *CharComp = BoundCharData.Get();
		return CharComp ? CharComp->CharacterData : nullptr;
	}
	case EPanelDisplayMode::Roster:
		return RosterData;
	default:
		return nullptr;
	}
}

void UCharacterPanelWidget::SetRuntimeRowsVisible(bool bVisible)
{
	SetVitalsRowsVisible(bVisible);
	SetStatusRowsVisible(bVisible);
	SetWorldStatsRowVisible(bVisible);
}

void UCharacterPanelWidget::SetVitalsRowsVisible(bool bVisible)
{
	const ESlateVisibility V = bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
	if (HPBar)      { HPBar->SetVisibility(V); }
	if (HPText)     { HPText->SetVisibility(V); }
	if (EPBar)      { EPBar->SetVisibility(V); }
	if (EPText)     { EPText->SetVisibility(V); }
}

void UCharacterPanelWidget::SetStatusRowsVisible(bool bVisible)
{
	const ESlateVisibility V = bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
	if (StatusBar)  { StatusBar->SetVisibility(V); }
	if (StatusText) { StatusText->SetVisibility(V); }
}

void UCharacterPanelWidget::SetWorldStatsRowVisible(bool bVisible)
{
	const ESlateVisibility V = bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
	if (WorldStatsText) { WorldStatsText->SetVisibility(V); }
}

void UCharacterPanelWidget::CachePortraitBrushOnce()
{
	if (!bPortraitBrushCached && PortraitImage)
	{
		DefaultPortraitBrush = PortraitImage->GetBrush();
		bPortraitBrushCached = true;
	}
}

void UCharacterPanelWidget::UpdatePortrait(UCharacterData *Data)
{
	if (!PortraitImage)
	{
		return;
	}
	CachePortraitBrushOnce();
	if (Data && Data->Portrait)
	{
		PortraitImage->SetBrushFromTexture(Data->Portrait);
	}
	else
	{
		PortraitImage->SetBrush(DefaultPortraitBrush);
	}
	PortraitImage->SetColorAndOpacity(FLinearColor::White);
}

void UCharacterPanelWidget::NativeDestruct()
{
	if (bBound)
	{
		TeardownPanel();
	}
	Super::NativeDestruct();
}

void UCharacterPanelWidget::BeginDestroy()
{
	if (bBound)
	{
		TeardownPanel();
	}
	Super::BeginDestroy();
}

void UCharacterPanelWidget::ApplyStaticText_Implementation()
{
	UCharacterData *Data = GetDisplayData();
	if (!Data)
	{
		return;
	}

	const FString DisplayName = bRosterLeader
									? FString::Printf(TEXT("%s (You)"), *Data->Name)
									: Data->Name;
	SetTextSafe(NameText, DisplayName);

	const FString ClassLabel = WoRGameNames::GetCharacterClassName(Data->CharacterClass).ToString();
	FString ClassLine = Data->CharacterClass == ECharacterClass::Caster
							? FString::Printf(TEXT("%s | %s"), *ClassLabel,
											  *WoRGameNames::GetElementName(Data->InnateElement).ToString())
							: ClassLabel;
	// D-118
	if (const AActor *LiveActor = DisplayMode == EPanelDisplayMode::Live ? BoundActor.Get() : nullptr)
	{
		ClassLine = FText::Format(NSLOCTEXT("CharacterPanel", "ClassLineWithTier", "{0} | {1}"), FText::FromString(ClassLine),
								  WoRCombatTier::GetCombatTierText(WoRCombatTier::GetCombatTier(LiveActor)))
						.ToString();
	}
	SetTextSafe(ClassElementText, ClassLine);
	if (ClassElementText)
	{
		ClassElementText->SetColorAndOpacity(ClassColors::GetColorForCharacter(Data));
	}

	const UCharacterDataComponent *LiveComp = DisplayMode == EPanelDisplayMode::Live ? BoundCharData.Get() : nullptr;
	SetTextSafe(WorldStatsText,
				LiveComp
					? FString::Printf(TEXT("M:%d B:%d S:%d"),
									  LiveComp->GetWorldMind(), LiveComp->GetWorldBody(), LiveComp->GetWorldSpirit())
					: FString::Printf(TEXT("M:%d B:%d S:%d"),
									  Data->WorldMindLevel, Data->WorldBodyLevel, Data->WorldSpiritLevel));
}

void UCharacterPanelWidget::SpawnEffectRowPool()
{
	if (!EffectsList || !WidgetTree || EffectRowPool.Num() > 0)
	{
		return;
	}

	EffectsList->ClearFlags(RF_Transactional);

	EffectRowPool.Reserve(MaxEffectRows);
	for (int32 i = 0; i < MaxEffectRows; ++i)
	{
		UTextBlock *Row = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		if (!Row)
		{
			continue;
		}
		Row->ClearFlags(RF_Transactional);
		Row->SetVisibility(ESlateVisibility::Collapsed);
		EffectsList->AddChild(Row);
		EffectRowPool.Add(Row);
	}
}

void UCharacterPanelWidget::RebuildEffectsList_Implementation(const TArray<FActiveSkillEffect> &ActiveEffects)
{
	const int32 RowCount = EffectRowPool.Num();
	const bool bOverflow = ActiveEffects.Num() > RowCount;
	const int32 DetailedRows = bOverflow ? RowCount - 1 : ActiveEffects.Num();

	for (int32 i = 0; i < RowCount; ++i)
	{
		UTextBlock *Row = EffectRowPool[i];
		if (!Row)
		{
			continue;
		}

		if (i < DetailedRows)
		{
			const FActiveSkillEffect &Effect = ActiveEffects[i];
			const FString Stacks = Effect.GetStackString();
			Row->SetText(FText::FromString(FString::Printf(TEXT("%s%s%s (%s)"),
														   *Effect.EffectName,
														   Stacks.IsEmpty() ? TEXT("") : TEXT(" "),
														   *Stacks,
														   *Effect.GetDurationString())));
			const FLinearColor Tint = Effect.IsBuff()	  ? PanelStyle::BuffColor
									  : Effect.IsDebuff() ? PanelStyle::DebuffColor
														  : PanelStyle::NeutralColor;
			Row->SetColorAndOpacity(FSlateColor(Tint));
			Row->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (bOverflow && i == RowCount - 1)
		{
			Row->SetText(FText::FromString(FString::Printf(TEXT("+%d more"), ActiveEffects.Num() - DetailedRows)));
			Row->SetColorAndOpacity(FSlateColor(PanelStyle::NeutralColor));
			Row->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			Row->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UCharacterPanelWidget::HandleHPChanged(int32 CurrentHP, int32 MaxHP)
{
	const float Percent = (MaxHP > 0) ? (static_cast<float>(CurrentHP) / static_cast<float>(MaxHP)) : 0.0f;
	SetBarSafe(HPBar, Percent);
	SetTextSafe(HPText, FString::Printf(TEXT("%s:%d/%d"), PanelLabels::HP, CurrentHP, MaxHP));
}

void UCharacterPanelWidget::HandleLoadoutChanged(int32 NewLoadoutIndex)
{
	ApplyStaticText();
}

void UCharacterPanelWidget::HandleActiveWeaponChanged(UWeaponData *NewWeapon)
{
	ApplyStaticText();
}

void UCharacterPanelWidget::HandleEPChanged(int32 CurrentEP, int32 MaxEP)
{
	RefreshEnergyBar();
}

void UCharacterPanelWidget::HandleBDEnergyAbsorbed(AActor *Actor, float AmountAbsorbed, ESpellElement AbsorbedElement)
{
	if (Actor != BoundActor.Get())
		return;
	RefreshEnergyBar();
	ApplyEnergyBarTint();
}

void UCharacterPanelWidget::HandleBDOverloadStateChanged(AActor *Actor, bool bIsOverloaded)
{
	if (Actor != BoundActor.Get())
		return;
	RefreshEnergyBar();
}

void UCharacterPanelWidget::HandleBDStacksChanged(AActor *Actor, ESpellElement Element, int32 NewStackCount)
{
	if (Actor != BoundActor.Get())
		return;
	RefreshEffectsList();
}

void UCharacterPanelWidget::HandleBDAlignmentChanged(AActor *Actor, ESpellElement OldElement, ESpellElement NewElement)
{
	if (Actor != BoundActor.Get())
		return;
	ApplyEnergyBarTint();
	RefreshEffectsList();
}

void UCharacterPanelWidget::HandleBDTransformed(AActor *Actor)
{
	if (Actor != BoundActor.Get())
		return;

	RefreshEnergyBar();
	ApplyEnergyBarTint();
	RefreshEffectsList();
}

void UCharacterPanelWidget::HandleStatusBuildupChanged(AActor *Target, float Current, float Max, ESpellElement PendingElement, AActor *Source)
{
	if (Target != BoundActor.Get())
	{
		return;
	}
	const float Percent = (Max > 0.0f) ? (Current / Max) : 0.0f;
	SetBarSafe(StatusBar, Percent);
	SetTextSafe(StatusText, FString::Printf(TEXT("%s:%d/%d"), PanelLabels::Status, FMath::TruncToInt(Current), FMath::TruncToInt(Max)));
	ApplyStatusBarTint(PendingElement, Source);
}

void UCharacterPanelWidget::ApplyStatusBarTint(ESpellElement PendingElement, AActor *Source)
{
	if (!StatusBar)
		return;

	if (PendingElement == ESpellElement::None || PendingElement == ESpellElement::Generic)
	{
		StatusBar->SetFillColorAndOpacity(ElementColors::GetColorForElement(PendingElement));
		return;
	}

	if (Source)
	{
		if (UBrokenDarknessManager::IsInBDForm(Source))
		{
			StatusBar->SetFillColorAndOpacity(
				UHybridSpellColors::GetHybridSpellColors(PendingElement).BlendedColor);
			return;
		}
	}

	StatusBar->SetFillColorAndOpacity(ElementColors::GetColorForElement(PendingElement));
}

void UCharacterPanelWidget::HandleEffectApplied(AActor *Target, const FActiveSkillEffect &Effect)
{
	if (Target != BoundActor.Get())
	{
		return;
	}
	RefreshEffectsList();
}

void UCharacterPanelWidget::HandleEffectRemoved(AActor *Target, const FActiveSkillEffect &Effect)
{
	if (Target != BoundActor.Get())
	{
		return;
	}
	RefreshEffectsList();
}

void UCharacterPanelWidget::HandleEffectDurationChanged(AActor *Target, const FActiveSkillEffect &Effect, int32 RemainingTurns)
{
	if (Target != BoundActor.Get())
	{
		return;
	}
	RefreshEffectsList();
}

void UCharacterPanelWidget::HandleHeldSnapshotChanged(AActor *Holder)
{
	if (Holder == BoundActor.Get())
	{
		RefreshEffectsList();
	}
}

void UCharacterPanelWidget::HandleDied(AActor *DeadActor)
{
	if (DeadActor != BoundActor.Get())
	{
		return;
	}
	SetRenderOpacity(PanelStyle::DeadPanelOpacity);
	TeardownPanel();
}

void UCharacterPanelWidget::RefreshEffectsList()
{
	USkillEffectManager *StatusMgr = BoundStatusManager.Get();
	AActor *Actor = BoundActor.Get();

	if (!StatusMgr || !Actor)
	{
		RebuildEffectsList(TArray<FActiveSkillEffect>());
		return;
	}

	TArray<FActiveSkillEffect> Effects = StatusMgr->GetHeldEffects(Actor);

	UCharacterDataComponent *CharComp = BoundCharData.Get();
	UBrokenDarknessManager *BDManager = BoundBDManager.Get();
	if (CharComp && BDManager && BDManager->IsTransformed())
	{
		const int32 StackCount = BDManager->GetCurrentStackCount();
		if (StackCount > 0)
		{
			const ESpellElement Element = BDManager->GetCurrentAlignment();
			const FString ElementName = WoRGameNames::GetElementName(Element).ToString();

			FActiveSkillEffect StackEntry;
			StackEntry.EffectName = ElementName;
			StackEntry.EffectType = ESkillEffectType::StatusMultiplierBuff;
			StackEntry.Element = Element;
			StackEntry.bCanStack = true;
			StackEntry.CurrentStacks = StackCount;
			StackEntry.MaxStacks = BDManager->GetMaxStacks();
			StackEntry.bPermanent = true;
			Effects.Add(StackEntry);
		}
	}

	RebuildEffectsList(Effects);
}

void UCharacterPanelWidget::SetBarSafe(UProgressBar *Bar, float Percent)
{
	if (Bar)
	{
		Bar->SetPercent(FMath::Clamp(Percent, 0.0f, 1.0f));
	}
}

void UCharacterPanelWidget::SetTextSafe(UTextBlock *Text, const FString &Value)
{
	if (Text)
	{
		Text->SetText(FText::FromString(Value));
	}
}

void UCharacterPanelWidget::RefreshEnergyBar()
{
	UCharacterDataComponent *CharComp = BoundCharData.Get();
	if (!CharComp)
	{
		SetBarSafe(EPBar, 0.0f);
		SetTextSafe(EPText, FString::Printf(TEXT("%s:--/--"), PanelLabels::EP));
		return;
	}

	if (CharComp->IsBrokenDarkness())
	{
		const int32 Current = CharComp->CurrentEP;
		const int32 Max = CharComp->MaxEP;
		const float Percent = (Max > 0)
								  ? FMath::Min(static_cast<float>(Current) / static_cast<float>(Max), 1.0f)
								  : 0.0f;

		SetBarSafe(EPBar, Percent);
		SetTextSafe(EPText, FString::Printf(TEXT("%s:%d/%d"), PanelLabels::Absorb, Current, Max));

		if (EPText && Max > 0 && Current > Max)
		{
			const float OverPct = static_cast<float>(Current) / static_cast<float>(Max);
			FLinearColor TextColor = FLinearColor::White;
			if (OverPct > CombatConstants::OVERLOAD_RED_THRESHOLD)
			{
				TextColor = FLinearColor::Red;
			}
			else if (OverPct > CombatConstants::OVERLOAD_ORANGE_THRESHOLD)
			{
				TextColor = FLinearColor(1.0f, 0.5f, 0.0f);
			}
			else if (OverPct > CombatConstants::OVERLOAD_YELLOW_THRESHOLD)
			{
				TextColor = FLinearColor::Yellow;
			}
			EPText->SetColorAndOpacity(FSlateColor(TextColor));
		}
		else if (EPText)
		{
			EPText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		}
		return;
	}

	{
		const int32 Current = CharComp->CurrentEP;
		const int32 Max = CharComp->MaxEP;
		const float Percent = (Max > 0) ? (static_cast<float>(Current) / static_cast<float>(Max)) : 0.0f;

		SetBarSafe(EPBar, Percent);
		SetTextSafe(EPText, FString::Printf(TEXT("%s:%d/%d"), PanelLabels::EP, Current, Max));

		if (EPText)
		{
			EPText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		}
	}
}

void UCharacterPanelWidget::ApplyEnergyBarTint()
{
	if (!EPBar)
		return;

	UCharacterDataComponent *CharComp = BoundCharData.Get();
	if (!CharComp || !CharComp->CharacterData)
	{
		EPBar->SetFillColorAndOpacity(FLinearColor::White);
		return;
	}

	FLinearColor BarColour = FLinearColor::White;

	if (CharComp->IsBrokenDarkness())
	{
		UBrokenDarknessManager *BDManager = BoundBDManager.Get();
		if (BDManager)
		{
			BarColour = UHybridSpellColors::GetHybridSpellColors(BDManager->GetActivePool()).BlendedColor;
		}
		else
		{
			BarColour = ElementColors::BrokenDarkness;
		}
		EPBar->SetFillColorAndOpacity(BarColour);
		return;
	}

	const ESpellElement Element = CharComp->CharacterData->GetElement();
	BarColour = ElementColors::GetColorForElement(Element);
	EPBar->SetFillColorAndOpacity(BarColour);
}

void UCharacterPanelWidget::RefreshEPBarVisibility()
{
	UCharacterDataComponent *CharComp = BoundCharData.Get();
	if (!CharComp || !CharComp->CharacterData)
		return;

	const bool bIsResonatorDormant =
		CharComp->CharacterData->CharacterClass == ECharacterClass::Resonator &&
		!CharComp->HasUsableEPTarget();

	const ESlateVisibility V = bIsResonatorDormant
								   ? ESlateVisibility::Collapsed
								   : ESlateVisibility::Visible;

	if (EPBar)
	{
		EPBar->SetVisibility(V);
	}
	if (EPText)
	{
		EPText->SetVisibility(V);
	}
}

void UCharacterPanelWidget::NativeOnMouseEnter(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	// TODO: repurpose page 1 in Roster mode for a loadout + full-stat preview -- both are UCharacterData reads, no runtime state needed.
	if (DisplayMode != EPanelDisplayMode::Live)
	{
		return;
	}
	OnPanelHovered.Broadcast(true);
}

void UCharacterPanelWidget::NativeOnMouseLeave(const FPointerEvent &InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	if (DisplayMode != EPanelDisplayMode::Live)
	{
		return;
	}
	OnPanelHovered.Broadcast(false);
}

FReply UCharacterPanelWidget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (DisplayMode != EPanelDisplayMode::Live)
	{
		return FReply::Unhandled();
	}
	OnPanelClicked.Broadcast();
	return FReply::Handled();
}
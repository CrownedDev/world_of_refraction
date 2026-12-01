
#include "UI/Party/PartyDisplayWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/CharacterData.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Trial/LevelDropPlacement.h"
#include "UI/Combat/CharacterPanelWidget.h"

namespace PartyDisplayConstants
{
	constexpr float CARD_GAP = 2.0f;

	ESlateVisibility GetDebugBoxVisibility(bool bShown)
	{
		return bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
	}
	bool bDebugBoxShown = false;
	FAutoConsoleVariableRef CVarDebugPartyBox(
		TEXT("wor.UI.DebugPartyBox"), bDebugBoxShown,
		TEXT("DEBUG (B-503g): 1 shows the old party cards (class, M/B/S, HP and EP bars) over the hub and trial HUD; 0 hides them."),
		FConsoleVariableDelegate::CreateLambda([](IConsoleVariable *)
		{
			for (TObjectIterator<UPartyDisplayWidget> It(RF_ClassDefaultObject | RF_ArchetypeObject); It; ++It)
			{
				if (It->IsConstructed())
				{
					It->SetVisibility(GetDebugBoxVisibility(bDebugBoxShown));
				}
			}
		}));
}

void UPartyDisplayWidget::NativeConstruct()
{
	Super::NativeConstruct();

	ClearFlags(RF_Transactional);

	EnsurePanels();

	if (UPartySessionSubsystem *PartySession = GetPartySession())
	{
		PartySession->OnPartyChanged.AddUniqueDynamic(this, &UPartyDisplayWidget::HandlePartyChanged);
	}

	RefreshFromParty();

	SetVisibility(PartyDisplayConstants::GetDebugBoxVisibility(PartyDisplayConstants::bDebugBoxShown));
}

void UPartyDisplayWidget::NativeDestruct()
{
	if (UPartySessionSubsystem *PartySession = GetPartySession())
	{
		PartySession->OnPartyChanged.RemoveDynamic(this, &UPartyDisplayWidget::HandlePartyChanged);
	}

	Super::NativeDestruct();
}

void UPartyDisplayWidget::EnsurePanels()
{
	if (Panels.Num() > 0)
	{
		return;
	}

	if (!PanelClass)
	{
		UE_LOG(LogTemp, Warning,
			   TEXT("[PartyDisplay] PanelClass unset on '%s' - no panels built (configure it on the WBP)"),
			   *GetName());
		return;
	}
	if (!CardContainer)
	{
		UE_LOG(LogTemp, Warning,
			   TEXT("[PartyDisplay] CardContainer missing on '%s' - no panels built (add a panel named CardContainer)"),
			   *GetName());
		return;
	}

	for (int32 i = 0; i < PartyConstants::MAX_PARTY_MEMBERS; ++i)
	{
		UCharacterPanelWidget *Panel = CreateWidget<UCharacterPanelWidget>(this, PanelClass);
		if (!Panel)
		{
			UE_LOG(LogTemp, Warning, TEXT("[PartyDisplay] CreateWidget failed for panel %d"), i);
			continue;
		}
		Panel->ClearFlags(RF_Transactional);

		UPanelSlot *PanelSlot = CardContainer->AddChild(Panel);
		if (UVerticalBoxSlot *VSlot = Cast<UVerticalBoxSlot>(PanelSlot))
		{
			VSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			VSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, PartyDisplayConstants::CARD_GAP));
			VSlot->SetHorizontalAlignment(HAlign_Left);
		}
		else if (UHorizontalBoxSlot *HSlot = Cast<UHorizontalBoxSlot>(PanelSlot))
		{
			HSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			HSlot->SetPadding(FMargin(0.0f, 0.0f, PartyDisplayConstants::CARD_GAP, 0.0f));
		}
		Panels.Add(Panel);
	}
	LastPanelNames.SetNum(Panels.Num());
}

void UPartyDisplayWidget::RefreshFromParty()
{
	const UPartySessionSubsystem *PartySession = GetPartySession();
	const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;

	for (int32 i = 0; i < Panels.Num(); ++i)
	{
		UCharacterPanelWidget *Panel = Panels[i];
		if (!Panel)
		{
			continue;
		}

		if (Party && i < Party->GetMemberCount())
		{
			const FPartyMember &Member = Party->Members[i];
			UCharacterData *Data = Member.CharacterData;
			Panel->SetVisibility(ESlateVisibility::Visible);
			const WoRLevelDrops::FShownPools Pools = WoRLevelDrops::GetShownPools(GetWorld(), Member);  // S-24
			Panel->InitialiseForData(Data, /*bIsLeader=*/i == 0, Member.CurrentHP, Member.CurrentEP, Member.IsBrokenDarkness(), Pools.MaxHP, Pools.MaxEP);
			LastPanelNames[i] = Data ? Data->Name : FString();
		}
		else
		{
			Panel->SetVacant();
			Panel->SetVisibility(ESlateVisibility::Collapsed);
			LastPanelNames[i] = FString();
		}
	}
}

UCharacterPanelWidget *UPartyDisplayWidget::GetPanel(int32 Index) const
{
	return Panels.IsValidIndex(Index) ? Panels[Index].Get() : nullptr;
}

FString UPartyDisplayWidget::GetPanelName(int32 Index) const
{
	return LastPanelNames.IsValidIndex(Index) ? LastPanelNames[Index] : FString();
}

void UPartyDisplayWidget::HandlePartyChanged(UParty * /*Party*/)
{
	RefreshFromParty();
}

UPartySessionSubsystem *UPartyDisplayWidget::GetPartySession() const
{
	const UGameInstance *GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
}

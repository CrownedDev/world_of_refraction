
#include "UI/Combat/CommandMenu/CombatCommandButtonWidget.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "Combat/Actions/ActionPipsText.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Styling/SlateColor.h"
#include "Engine/GameInstance.h"

void UCombatCommandButtonWidget::NativeConstruct()
{
    Super::NativeConstruct();

    ClearFlags(RF_Transactional);

    if (CommandButton)
    {
        CommandButton->OnClicked.AddDynamic(this, &UCombatCommandButtonWidget::HandleClicked);
        CommandButton->OnHovered.AddDynamic(this, &UCombatCommandButtonWidget::HandleHovered);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandButton] NativeConstruct: CommandButton is null. Check BindWidget in BP child."));
    }
}

void UCombatCommandButtonWidget::NativeDestruct()
{
    if (CommandButton)
    {
        CommandButton->OnClicked.RemoveDynamic(this, &UCombatCommandButtonWidget::HandleClicked);
        CommandButton->OnHovered.RemoveDynamic(this, &UCombatCommandButtonWidget::HandleHovered);
    }

    Super::NativeDestruct();
}

void UCombatCommandButtonWidget::SetData(const FPieMenuButtonData &InData)
{
    CurrentData = InData;
    bHasData = true;

    const bool bIsSectionHeader = (InData.Category == EPieMenuCategory::SectionHeader);

    if (LabelText)
    {
        const FText Named = InData.Quantity > 0
                                ? FText::Format(NSLOCTEXT("CombatCommandMenu", "ItemButton", "{0}x {1}"), FText::AsNumber(InData.Quantity), InData.DisplayName)
                                : InData.DisplayName;
        LabelText->SetText(ActionPipsText::WithCost(Named, InData.ActionCost));
        LabelText->SetColorAndOpacity(FSlateColor(InData.ButtonTint));
    }

    if (CommandButton)
    {
        CommandButton->SetIsEnabled(!bIsSectionHeader && InData.bEnabled);
    }

    OnDataChanged(InData);
}

void UCombatCommandButtonWidget::Show()
{
    SetVisibility(ESlateVisibility::Visible);
}

void UCombatCommandButtonWidget::Hide()
{
    SetVisibility(ESlateVisibility::Collapsed);
}

void UCombatCommandButtonWidget::HandleClicked()
{
    if (!bHasData)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandButton] HandleClicked: no data set — ignoring"));
        return;
    }

    if (CurrentData.Category == EPieMenuCategory::SectionHeader)
    {
        return;
    }

    UGameInstance *GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandButton] HandleClicked: no GameInstance"));
        return;
    }

    UCombatCommandMenuSubsystem *Subsystem = WoRFight::Get<UCombatCommandMenuSubsystem>(GI);
    if (!Subsystem)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatCommandButton] HandleClicked: subsystem not found"));
        return;
    }

    Subsystem->HandleSelection(CurrentData);
}

void UCombatCommandButtonWidget::NativeOnAddedToFocusPath(const FFocusEvent &InFocusEvent)
{
    Super::NativeOnAddedToFocusPath(InFocusEvent);
    HighlightOwnTarget();
}

void UCombatCommandButtonWidget::HandleHovered()
{
    if (HighlightOwnTarget() && CommandButton && !CommandButton->HasKeyboardFocus())
    {
        CommandButton->SetFocus();
    }
}

bool UCombatCommandButtonWidget::HighlightOwnTarget()
{
    AActor *Target = Cast<AActor>(CurrentData.DataReference);
    if (!bHasData || CurrentData.Category != EPieMenuCategory::Target || !CurrentData.Targets.IsEmpty() || !Target)
    {
        return false;
    }
    if (UCombatCommandMenuSubsystem *Subsystem = WoRFight::Get<UCombatCommandMenuSubsystem>(GetGameInstance()))
    {
        Subsystem->HighlightTarget(Target);
    }
    return true;
}

void UCombatCommandButtonWidget::DebugLogData() const
{
    UE_LOG(LogTemp, Log, TEXT("[CombatCommandButton] === Data ==="));
    UE_LOG(LogTemp, Log, TEXT("[CombatCommandButton] HasData: %s"), bHasData ? TEXT("yes") : TEXT("no"));
    UE_LOG(LogTemp, Log, TEXT("[CombatCommandButton] DisplayName: %s"), *CurrentData.DisplayName.ToString());
    UE_LOG(LogTemp, Log, TEXT("[CombatCommandButton] ButtonID: %s"), *CurrentData.ButtonID);
    UE_LOG(LogTemp, Log, TEXT("[CombatCommandButton] Enabled: %s"), CurrentData.bEnabled ? TEXT("yes") : TEXT("no"));
}
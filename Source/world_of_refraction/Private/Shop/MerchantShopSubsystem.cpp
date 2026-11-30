// MerchantShopSubsystem.cpp

#include "Shop/MerchantShopSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Merchant/MerchantData.h"
#include "UI/Menus/VendorScreenWidget.h"

void UMerchantShopSubsystem::OpenForMerchant(UMerchantData *Merchant, APawn *Instigator)
{
    if (!Merchant || !Instigator)
    {
        UE_LOG(LogTemp, Warning, TEXT("[MerchantShop] OpenForMerchant: null %s — ignored"),
               !Merchant ? TEXT("Merchant") : TEXT("Instigator"));
        return;
    }

    APlayerController *PC = Cast<APlayerController>(Instigator->GetController());
    if (!PC)
    {
        UE_LOG(LogTemp, Warning, TEXT("[MerchantShop] OpenForMerchant: %s has no PlayerController — ignored"),
               *Instigator->GetName());
        return;
    }

    if (IsOpen())
    {
        Close();
    }

    UE_LOG(LogTemp, Log, TEXT("[MerchantShop] Open: %s [%s] for %s"),
           *Merchant->GetName(),
           *UEnum::GetDisplayValueAsText(Merchant->MerchantType).ToString(),
           *Instigator->GetName());

    // D-193, Q-439
    if (UVendorScreenWidget::Open(PC, Merchant->MerchantType, Merchant))
    {
        return;
    }

    // OBSOLETE (B-456b): the old shop window, reached only when the vendor screen can't open (no root layout).
    UClass *WidgetClass = ShopWindowClass.LoadSynchronous();
    if (!WidgetClass)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[MerchantShop] ShopWindowClass not configured (NO_UI_YET) — shop window skipped."));
        return;
    }

    UUserWidget *Widget = CreateWidget<UUserWidget>(PC, WidgetClass);
    if (!Widget)
    {
        UE_LOG(LogTemp, Warning, TEXT("[MerchantShop] CreateWidget failed for %s — shop window skipped."),
               *WidgetClass->GetName());
        return;
    }

    ActiveWidget = Widget;
    ActiveMerchant = Merchant;
    ActivePawn = Instigator;
    Widget->AddToViewport();

    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(Widget->TakeWidget());
    PC->SetInputMode(InputMode);
    PC->SetShowMouseCursor(true);
    UGameplayStatics::SetGamePaused(GetGameInstance(), true);
    ModalController = PC;
    bModalActive = true;
}

void UMerchantShopSubsystem::Close()
{
    if (!IsOpen())
    {
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("[MerchantShop] Close: %s"),
           ActiveMerchant.IsValid() ? *ActiveMerchant->GetName() : TEXT("<unknown merchant>"));

    UUserWidget *Widget = ActiveWidget.Get();
    RestoreModal();
    if (Widget)
    {
        Widget->RemoveFromParent();
    }
}

void UMerchantShopSubsystem::HandleWindowDestroyed()
{
    if (!IsOpen())
    {
        return;
    }
    UE_LOG(LogTemp, Log, TEXT("[MerchantShop] Window removed outside Close - restoring game input"));
    RestoreModal();
}

void UMerchantShopSubsystem::RestoreModal()
{
    bModalActive = false;
    UGameplayStatics::SetGamePaused(GetGameInstance(), false);
    if (APlayerController *PC = ModalController.Get())
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->SetShowMouseCursor(false);
    }

    ActiveWidget = nullptr;
    ActiveMerchant = nullptr;
    ActivePawn = nullptr;
    ModalController = nullptr;
}

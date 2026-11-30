
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Containers/Ticker.h"
#include "Currency/CurrencyTypes.h"
#include "Merchant/MerchantData.h"
#include "ShopWindowWidget.generated.h"

class APawn;
class UButton;
class UCurrencyComponent;
class UEconomyService;
class UHorizontalBox;
class UListView;
class UMerchantShopSubsystem;
class UTextBlock;
class UVerticalBox;
struct FPurchaseCost;

/** UObject carrier for one shop line — UListView items must be UObjects and
 *  FMerchantStockEntry is a struct. Stock and cart lists both hold these; the
 *  3c row widgets read Entry off their list item. */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UShopEntryObject : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category = "Shop")
    FMerchantStockEntry Entry;

    TWeakObjectPtr<class UShopWindowWidget> ParentWindow;
};

UCLASS()
class WORLD_OF_REFRACTION_API UShopWindowWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    static FText GetCostLineText(const FPurchaseCost &Cost, ECurrencyType Place);

    /** Point the window at a merchant + purchaser and rebuild every pane. NativeConstruct
     *  self-resolves both from the subsystem; call explicitly only to re-target. */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void SetMerchant(UMerchantData *Merchant, APawn *PurchaserPawn);

    /** Append Entry to the cart and refresh cart list / totals / Confirm state.
     *  The 3c stock rows call this. */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void AddToCart(const FMerchantStockEntry &Entry);

    /** Remove the FIRST cart line matching Entry (same Asset, or same CrystalId).
     *  The 3c cart rows call this. */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void RemoveFromCart(const FMerchantStockEntry &Entry);

    /** Point the middle detail panel at Entry (rows call this on hover; null clears).
     *  Stock population defaults it to the first stock entry. */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void SetHoveredEntry(UShopEntryObject *Entry);

    /** Confirm: UEconomyService::Purchase(Purchaser, Cart). Success → clear cart + toast;
     *  failure → toast (should not fire — Confirm disables while unaffordable). */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void HandleConfirmClicked();

    /** Close: UMerchantShopSubsystem::Close() — restores input / cursor / unpause. */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void HandleCloseClicked();

    /** Detail panel [+ Add to Cart]: AddToCart(hovered entry). Disabled while nothing
     *  is hovered. Replaces the per-stock-row Add button (3e). */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void HandleDetailAddClicked();

    /** B-316 (D-111 buy-for) placeholder verb: who the cart is bought for, cycling the purchaser, then each other party member (AI-controlled ones included). */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void HandleBuyForClicked();

    FName GetBuyForKey() const { return BuyForKey; }

    /** Formatted snapshot: merchant, purchaser, cart lines, per-currency totals,
     *  affordability — inspectable without clicking through the UI. */
    UFUNCTION(BlueprintPure, Category = "Debug")
    FString GetShopString() const;

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> MerchantName;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> MerchantType;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UListView> StockList;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UListView> CartList;

    /** Per-currency totals table (3h): | Currency | Cost | Wallet | rows, one per
     *  currency the cart needs. C++ builds the rows into this panel (pool-once);
     *  the WBP only places the empty VerticalBox. */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UVerticalBox> CartTotalsPanel;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UButton> ConfirmButton;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UButton> CloseButton;

    /** Optional in the WBP; HandleBuyForClicked / wor.Shop.BuyFor cycle the receiver either way. */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UButton> BuyForButton;

    /** "Buying for: <name>". */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> BuyForText;

    /** Hidden by default; shown for TOAST_DURATION_SECONDS after Confirm. */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> ToastText;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> DetailName;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> DetailTier;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> DetailDescription;

    /** Per-type stat lines (attack/spell lists, damage numbers, scaling grades,
     *  effect NAMES — never effect numbers/durations). */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> DetailStats;

    /** Line cost of the hovered entry ("Cost: 50 P | Skill 13") — pinned above Add. */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> DetailCost;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UButton> DetailAddButton;

    /** Cart lines — the exact array handed to Purchase. */
    UPROPERTY(BlueprintReadOnly, Category = "Shop")
    TArray<FMerchantStockEntry> Cart;

private:

    UPROPERTY()
    TObjectPtr<UMerchantData> ActiveMerchant;

    TWeakObjectPtr<APawn> Purchaser;
    TWeakObjectPtr<UCurrencyComponent> PurchaserCurrency;

    FName BuyForKey;

    FText GetBuyForLabel() const;
    void RefreshBuyFor();

    /** ListView item objects — owned here so GC keeps them alive for the lists. */
    UPROPERTY()
    TArray<TObjectPtr<UShopEntryObject>> StockObjects;

    UPROPERTY()
    TArray<TObjectPtr<UShopEntryObject>> CartObjects;

    FTSTicker::FDelegateHandle ToastTickerHandle;

    TWeakObjectPtr<UShopEntryObject> HoveredEntry;

    void RefreshHeader();
    void RefreshStockList();
    void RefreshCartList();
    void RefreshTotals();
    void RefreshDetail();

    struct FTotalsRow
    {
        UHorizontalBox *Box = nullptr;
        UTextBlock *Label = nullptr;
        UTextBlock *CostCell = nullptr;
        UTextBlock *WalletCell = nullptr;
    };

    TArray<FTotalsRow> TotalsRows;

    void EnsureTotalsPool();
    UTextBlock *MakeTotalsCell(UHorizontalBox *Row, float FillFraction);

    void ShowToast(const FText &Message);
    void HideToast();

    UEconomyService *GetEconomyService() const;
    UMerchantShopSubsystem *GetShopSubsystem() const;

    /** CurrencyComponent::OnCurrencyChanged — any wallet movement refreshes totals/enable. */
    UFUNCTION()
    void HandleCurrencyChanged(ECurrencyType Currency, uint8 SubKey, int32 NewBalance);
};

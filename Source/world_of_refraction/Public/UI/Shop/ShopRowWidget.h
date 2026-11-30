
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "Blueprint/UserWidget.h"
#include "ShopRowWidget.generated.h"

class UButton;
class UEconomyService;
class UShopEntryObject;
class UTextBlock;
struct FMerchantStockEntry;

UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UShopRowWidget : public UUserWidget, public IUserObjectListEntry
{
    GENERATED_BODY()

public:
    /** The stock/cart line this row displays, or null before the list assigns one. */
    UFUNCTION(BlueprintPure, Category = "Shop")
    UShopEntryObject *GetEntryObject() const { return EntryObject.Get(); }

    /** Item display name per type: equipment / skill / evolution / crystal. */
    UFUNCTION(BlueprintPure, Category = "Shop")
    FText GetEntryName() const;

    /** Short tier letter ("F".."S"). */
    UFUNCTION(BlueprintPure, Category = "Shop")
    FText GetEntryTier() const;

    /** Units in this line ("×2" style raw number; stock shelves are 1). */
    UFUNCTION(BlueprintPure, Category = "Shop")
    FText GetEntryCount() const;

    /** Line cost (Count included) via PreviewCartCost — "120 P | Fire 25". */
    UFUNCTION(BlueprintPure, Category = "Shop")
    FText GetEntryCost() const;

    /** The item's long Description (crystals: tier-flavor sentence, no numbers).
     *  3e: consumed by the window's detail panel — rows no longer set tooltips. */
    UFUNCTION(BlueprintPure, Category = "Shop")
    FText GetEntryTooltip() const;

    static FText NameFor(const FMerchantStockEntry &Entry);
    static FText TierFor(const FMerchantStockEntry &Entry);
    static FText DescriptionFor(const FMerchantStockEntry &Entry);

    /** Stock row [+ Add]: ParentWindow->AddToCart(Entry) — window coalesces lines. */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void HandleAddClicked();

    /** Cart row [− Remove]: ParentWindow->RemoveFromCart(Entry) — decrements, 0 removes. */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void HandleRemoveClicked();

protected:
    virtual void NativeConstruct() override;

    virtual void NativeOnListItemObjectSet(UObject *ListItemObject) override;

    virtual void NativeOnMouseEnter(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

    /** BP hook for extra row visuals — fires every time the (pooled) row is re-bound. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnEntrySet(UShopEntryObject *Entry);

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> RowName;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> RowTier;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> RowCount;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UTextBlock> RowCost;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UButton> AddButton;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Shop|Widgets")
    TObjectPtr<UButton> RemoveButton;

private:
    TWeakObjectPtr<UShopEntryObject> EntryObject;

    void RefreshRowTexts();

    UEconomyService *GetEconomyService() const;
};

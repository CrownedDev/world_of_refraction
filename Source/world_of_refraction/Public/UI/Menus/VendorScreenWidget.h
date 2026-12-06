// D-193, D-181, D-016, Q-616b

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/Menus/VendorScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "VendorScreenWidget.generated.h"

class AActor;
class APlayerController;
class UBorder;
class UHorizontalBox;
class UWoRYesNoBox;
class UImage;
class UMerchantData;
class UScrollBox;
class UTextBlock;
class UUniformGridPanel;
class UWidget;

enum class EVendorRowClick : uint8
{
	Select,
	Add,
	Confirm
};

UCLASS()
class WORLD_OF_REFRACTION_API UVendorScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UVendorScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UVendorScreenWidget *Open(APlayerController *PC, EMerchantType Vendor, const UMerchantData *Merchant = nullptr);

	void SetVendor(EMerchantType InVendor, const UMerchantData *InMerchant = nullptr, AActor *InPayer = nullptr);

	void MoveRow(int32 Delta);
	void SelectRow(int32 Index, bool bScrollIntoView = true);
	void MoveTab(int32 Delta);
	void MoveMember(int32 Delta);
	void Confirm();
	void ToggleWholeStack();
	void AddFocusedToCart();
	void RemoveFocusedFromCart();
	void Purchase();
	void PressRepairAll();
	void MoveMergeTarget(int32 Delta);
	void MoveUpgradeTarget(int32 Delta);
	void PressBack() { HandleBackAction(); }
	void ClickRow(int32 Index, bool bOnAddButton);
	static EVendorRowClick GetRowClick(bool bBuy, bool bOnAddButton, bool bAlreadySelected);

	// Q-616b
	bool IsTileGrid() const { return WoRVendorScreen::HasTileGrid(GetTab()); }
	void MoveInGrid(int32 DeltaX, int32 DeltaY);
	void PickFilter(int32 Index);
	bool IsOnFilters() const { return bOnFilters && IsTileGrid(); }
	const TArray<FVendorGridFilter> &GetFilters() const { return Filters; }
	int32 GetFilterIndex() const { return FilterIndex; }
	const TArray<int32> &GetShownRows() const { return ShownRows; }
	// Q-616b
	void PressSecond();

	EMerchantType GetVendor() const { return Vendor; }
	EVendorScreenTab GetTab() const { return Tabs.IsValidIndex(TabIndex) ? Tabs[TabIndex] : EVendorScreenTab::Buy; }
	int32 GetServiceTabSlots() const { return ServiceTabs.Num(); }
	int32 GetMemberIndex() const { return MemberIndex; }
	int32 GetSelectedRow() const { return SelectedRow; }
	bool IsConfirming() const { return bConfirming; }
	bool IsConfirmingAll() const { return bConfirmingAll; }
	UWoRYesNoBox *GetYesNoBox() const { return YesNoBox; }
	bool IsWholeStack() const { return bWholeStack; }
	const FVendorScreenPage &GetPage() const { return Page; }
	const TArray<FVendorCartLine> &GetCart() const { return Cart; }
	const FText &GetStatus() const { return Status; }
	// S-31d: the middle panel's rule line as shown (empty when hidden), and the big picture's brush size against what it asks for
	FText GetRuleLine() const;
	FVector2D GetDetailPictureBrushSize() const;
	static float GetDetailPictureSize();
	// S-71: the line above the Stock panel and the empty-chip line inside it, as shown (empty when hidden)
	FText GetLineAboveStock() const;
	FText GetStockEmptyLine() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual bool NativeOnHandleBackAction() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	struct FRowWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UBorder> ElementMark;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> Sub;
		TWeakObjectPtr<UWidget> PipRow;
		TArray<TWeakObjectPtr<UBorder>> Pips;
		TWeakObjectPtr<UTextBlock> Tier;
		TWeakObjectPtr<UTextBlock> Count;
		TWeakObjectPtr<UImage> Icon;
		TWeakObjectPtr<UImage> TierBadge;
		TWeakObjectPtr<UBorder> AddButton;
	};

	struct FTileWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UImage> Icon;
		TWeakObjectPtr<UImage> IconCentre;
		TWeakObjectPtr<UTextBlock> Word;
		TWeakObjectPtr<UImage> TierBadge;
		TWeakObjectPtr<UTextBlock> TierText;
		TWeakObjectPtr<UTextBlock> Count;
		TWeakObjectPtr<UWidget> InCart;
		TWeakObjectPtr<UWidget> Lock;
	};

	void BuildTree();
	FRowWidgets BuildRow();
	FTileWidgets BuildTile(int32 Index);
	void RefreshGrid();
	void UpdateShownRows();
	int32 FindTileUnder(const FPointerEvent &MouseEvent) const;
	void ResetState();
	void RefreshData();
	void RefreshSelection(bool bScrollIntoView = true);
	void RefreshCart();
	bool IsBuy() const { return GetTab() == EVendorScreenTab::Buy; }
	bool IsItemSlots() const { return GetTab() == EVendorScreenTab::ItemSlots; }
	/** One row at a time, after a Yes / No ask, through WoRVendorScreen::RunService: the Spiritualist's and Blacksmith's services and the portal shop's buy (S-31). */
	bool IsAskedService() const
	{
		return GetTab() == EVendorScreenTab::Repair || GetTab() == EVendorScreenTab::Curses || GetTab() == EVendorScreenTab::Merge ||
			   GetTab() == EVendorScreenTab::Upgrade || GetTab() == EVendorScreenTab::SkillUpgrade || GetTab() == EVendorScreenTab::Release ||
			   GetTab() == EVendorScreenTab::PortalBuy;
	}
	bool HasMemberTabs() const
	{
		return GetTab() == EVendorScreenTab::Sell || GetTab() == EVendorScreenTab::Dismantle || GetTab() == EVendorScreenTab::Merge ||
			   GetTab() == EVendorScreenTab::Upgrade || GetTab() == EVendorScreenTab::SkillUpgrade;
	}
	void DoRepairAll();
	void AnswerAsk(bool bYes);
	void SyncYesNoBox();
	UWoRYesNoBox *GetOrMakeYesNoBox();
	FName MemberKey() const;
	const FVendorScreenRow *FocusedRow() const;
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;

	EMerchantType Vendor = EMerchantType::Blacksmith;
	TArray<EVendorScreenTab> Tabs;
	TArray<FLoadoutScreenMember> Members;
	FVendorScreenPage Page;
	int32 TabIndex = 0;
	int32 MemberIndex = 0;
	int32 SelectedRow = 0;
	bool bConfirming = false;
	bool bConfirmingAll = false;
	bool bWholeStack = false;
	TMap<ECrystalType, EItemTier> MergeTargets;
	TMap<FGuid, EItemTier> UpgradeTargets;
	FText Status;
	bool bStatusIsRefusal = false;
	TArray<FVendorGridFilter> Filters;
	int32 FilterIndex = 0;
	bool bOnFilters = false;
	TArray<int32> ShownRows;
	/** Buy: whose stock (held, so the stock lines the page and the cart point at stay loaded), whose wallet, and
	 *  what is picked so far. */
	UPROPERTY(Transient)
	TObjectPtr<const UMerchantData> Merchant;
	TWeakObjectPtr<AActor> Payer;
	TArray<FVendorCartLine> Cart;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> VendorLineText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ChipsText;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ServiceTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ServiceTabLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> MemberTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> MemberTabLabels;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EmptyText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StockEmptyText;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> RowScroll;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> DetailPanel;
	/** The details scroll in what the cart leaves. */
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> DetailScroll;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailTitle;
	// S-31c: the tier's hex badge beside a bought piece's name, in place of "(E)"
	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailTitleBadge;
	// S-31c: labelled details as label and value columns, built once and filled per refresh
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> DetailStatRows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> DetailStatLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> DetailStatValues;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> MemberTabRow;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PayLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailPay;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailLines;
	/** The middle's kind line, and Details' "what changes" lines. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailKind;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailChanges;
	// S-31b: a shortfall ("50 short"), orange and without the arrow
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailShort;
	// S-31b: the portal shop's big picture of the focused piece (mockup)
	UPROPERTY(Transient)
	TObjectPtr<UWidget> DetailPictureFrame;
	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailPicture;
	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailPictureCentre;
	// The thing's effect sentence beside its effect icon (shown when the icon table has that icon).
	UPROPERTY(Transient)
	TObjectPtr<UWidget> DetailEffectRow;
	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailEffectIcon;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailEffectText;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> BuyForButton;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BuyForText;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> CartPanel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CartLinesText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CartTotalText;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> PurchaseButton;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PurchaseText;
	UPROPERTY(Transient)
	TObjectPtr<UWoRYesNoBox> YesNoBox; // B-660: replaces the question text and its Confirm / Cancel hint
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RuleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WholeStackText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintsText;

	TArray<FRowWidgets> RowWidgets;

	// The grid's panel (in the rows' place), its heading, filters, tiles and legend.
	UPROPERTY(Transient)
	TObjectPtr<UWidget> GridColumnWidget;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GridTitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GridCountText;
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> FilterRow;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> FilterTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> FilterIcons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> FilterLabels;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> GridScroll;
	UPROPERTY(Transient)
	TObjectPtr<UUniformGridPanel> GridPanel;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> LegendCart;
	TArray<FTileWidgets> TileWidgets;
};

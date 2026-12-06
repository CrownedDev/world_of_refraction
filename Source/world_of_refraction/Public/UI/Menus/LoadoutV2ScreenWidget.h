// D-206, D-209, D-210, D-111, D-164, D-230, Q-633, Q-640

#pragma once

#include "CoreMinimal.h"
#include "Types/SlateEnums.h"
#include "UI/Menus/CharacterSheetModel.h"
#include "UI/Menus/InventoryScreenModel.h"
#include "UI/Menus/LoadoutCosmeticsModel.h"
#include "UI/Menus/LoadoutSavedModel.h"
#include "UI/Menus/LoadoutV2GridModel.h"
#include "UI/Menus/LoadoutV2InventoryModel.h"
#include "UI/Menus/LoadoutV2SkillsModel.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/Menus/LoadoutV2Model.h"
#include "Containers/Ticker.h"
#include "UI/Menus/MenuChipRow.h"
#include "UI/Menus/MenuFeel.h"
#include "UI/WoRActivatableWidget.h"
#include "LoadoutV2ScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UEditableTextBox;
class UHorizontalBox;
class UImage;
class UScrollBox;
class USoundBase;
class USizeBox;
class UTexture2D;
class UInventoryComponent;
class ULoadoutComponent;
class UTextBlock;
class UUniformGridPanel;
class UVerticalBox;
class UWidget;
class UWoRYesNoBox;

enum class ELoadoutV2Mode : uint8
{
	List,
	Options,
	Saved,
	ApparelItems,
	// OBSOLETE (B-633): the Add gear window's old first question, Weapon / Adapter / Evolution; the grid's kind selector asks it now.
	WindowKind,
	WindowSlots,
	WindowItems,
	// OBSOLETE (B-640): "Attach ...
	WindowAsk,
	SkillRows,
	SkillPicker,
	CosmeticChoices
};

enum class ELoadoutV2Tab : uint8
{
	Inventory,
	Weapons,
	Skills,
	Apparel,
	Cosmetics,
	Last = Cosmetics
};

enum ELoadoutV2TabChip : int32
{
	LoadoutV2Chip_Inventory,
	LoadoutV2Chip_Weapons,
	LoadoutV2Chip_Skills,
	LoadoutV2Chip_Apparel,
	LoadoutV2Chip_Cosmetics,
	LoadoutV2Chip_Count
};

enum class ELoadoutV2Slot : uint8
{
	MainHand,
	OffHand,
	Adapter,
	Evolution,
	Socket1,
	Socket2
};

enum class ELoadoutV2PieceKind : uint8
{
	Weapon,
	Adapter,
	Evolution,
	Crystal,
	Stone
};

enum class ELoadoutV2Option : uint8
{
	SetActive,
	Skills,
	SavedLoadouts,
	RemoveAllGear,
	Help,
	CosmeticsShortcuts
};

// Q-655
enum class ELoadoutV2PieceOption : uint8
{
	Swap,
	BreakDown,
	StripSockets
};

struct FLoadoutV2WindowItem
{
	FText Name;
	FText Line;
	FText Refusal;
	bool bEquipped = false;
	// D-248
	bool bWorn = false;
	// D-256
	bool IsSlotted() const { return bEquipped || bWorn; }
	// D-231
	bool bRestore = false;
	FWeaponInventoryEntry Weapon;
	// Q-655
	FWeaponInventoryEntry SetOffHand;
	bool IsSet() const { return SetOffHand.IsValid(); }
	FRingInventoryEntry Adapter;
	FEvolutionInventoryEntry Evolution;
	// D-230
	int32 Count = 1;
	FText TierText;
	FLoadoutScreenChoice Socket;
};

UCLASS(Config = Game)
class WORLD_OF_REFRACTION_API ULoadoutV2ScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	ULoadoutV2ScreenWidget(const FObjectInitializer &ObjectInitializer);

	static ULoadoutV2ScreenWidget *Open(APlayerController *PC);

	void MoveSelection(int32 Delta);
	bool MoveInDirection(int32 DeltaX, int32 DeltaY);
	void MoveMember(int32 Delta);
	int32 GetMemberIndex() const { return MemberIndex; }
	void SwitchTab(int32 Delta = 1);
	bool IsOnSkillsTab() const { return Mode == ELoadoutV2Mode::SkillRows || Mode == ELoadoutV2Mode::SkillPicker; }
	int32 GetSkillEntry() const;
	void ToggleSkillSection(int32 Entry);
	bool IsSkillSectionOpen(int32 Entry) const { return !ClosedSkillEntries.Contains(Entry); }
	void SetSkillsAllLearned(bool bAll);
	bool IsSkillsAllLearned() const { return bSkillsAllLearned; }
	const FLoadoutV2SkillsPage &GetSkillsPage() const { return SkillsPage; }
	const TArray<FLoadoutV2SkillRowRef> &GetSkillRows() const { return SkillRows; }
	bool IsGridPackedLeft() const;
	const TArray<FLoadoutScreenChoice> &GetSkillChoices() const { return SkillChoices; }
	void PressA();
	void PressCompare();
	void PressConfirm();
	/** S-58 step 2c: the lit line's options list (R / Y) for a screen that opens this one; held until activation, which resets to the list. */
	void RequestOptions();
	// D-207
	void PressSetActive();
	bool JumpToEntrySkills();
	int32 GetSkillsReturnLine() const { return SkillsReturnLine; }
	void ClickTabChip(int32 Chip);
	void ClickMemberChip(int32 Chip);
	void ClickLine(int32 Line);
	// Q-640b
	void ClickTile(int32 Tile);
	void DoubleClickTile(int32 Tile);
	void CommitRename(const FText &NewName);
	void PressBack() { HandleBackAction(); }

	// D-249
	int32 GetPageIndex() const;
	static constexpr int32 INVENTORY_PAGE = 0;
	static constexpr int32 EQUIPMENT_PAGE = 1;
	static constexpr int32 PAGE_COUNT = 5;
	bool IsOnInventoryPage() const { return !bLoadoutOpen; }
	bool IsOnInventoryKinds() const { return bOnInvKinds; }
	static ULoadoutV2ScreenWidget *OpenWithLoadout(APlayerController *PC);
	static ULoadoutV2ScreenWidget *OpenWithLoadoutOn(APlayerController *PC, FName CharacterKey);
	void SetStandingNote(const FText &Note);
	static FText PickMessageLine(const FText &StepMessage, const FText &Note) { return StepMessage.IsEmpty() ? Note : StepMessage; }
	bool IsLoadoutOpen() const { return bLoadoutOpen; }
	bool IsOnInventorySide() const { return !bOnLoadoutSide; }
	void ToggleLoadout();
	// OBSOLETE (B-598c: pages replace D-249's two sides; delete after Crown's PIE pass): always false now, the keys are on the page shown.
	bool FocusLoadoutSide();
	bool FocusInventorySide();
	void MoveInventoryTile(int32 DeltaX, int32 DeltaY);
	void MoveInventoryTab(int32 Delta);
	void CycleInventorySort();
	void PressEquipOn();
	void PressInventoryButton(int32 Button);
	void PressGive();
	// D-250
	bool IsOnPouch() const { return !bLoadoutOpen && InvTab == EInventoryScreenTab::Pouch; }
	static bool ShowsGridLegend(bool bPickGrid, EInventoryScreenTab BagTab) { return bPickGrid || BagTab != EInventoryScreenTab::Pouch; }
	void PressFightPick();
	bool IsGiving() const { return bGiving; }
	const TArray<FLoadoutScreenDetail> &GetInventoryFacts() const { return InvFacts; }
	struct FInventoryAction
	{
		FText Label;
		FText Refusal;
		FName Receiver;
	};
	const TArray<FInventoryAction> &GetInventoryActions() const { return InvActions; }
	static constexpr int32 ACTION_PRIMARY = 0;
	static constexpr int32 ACTION_GIVE = 1;
	static constexpr int32 ACTION_SELL = 2;
	// Q-655
	static constexpr int32 ACTION_PIECE = 3;
	// S-71: Convert to Essence's button when the shared verbs offer it (WoRInventoryScreen::BuildVerbs), else INDEX_NONE
	int32 GetConvertAction() const { return InvConvertAction; }
	bool IsInventoryPieceAsked() const;
	EInventoryScreenTab GetInventoryTab() const { return InvTab; }
	EInventoryScreenSort GetInventorySort() const { return InvSort; }
	int32 GetInventoryTile() const { return InvSelected; }
	bool IsOnInventoryFilters() const { return bOnInvFilters; }
	const FInventoryScreenPage &GetInventorySide() const { return InvPage; }
	int32 GetGridColumns() const { return WoRLoadoutV2Grid::COLUMNS; }

	// D-248
	bool IsGridOpen() const;
	// D-248
	static bool HasSlotGrid(ELoadoutV2Slot GearSlot);
	TArray<FLoadoutV2GridTile> GetGridTiles() const;
	const TArray<EWeaponType> &GetGridTypes() const { return GridTypes; }
	void MoveInGrid(int32 DeltaX, int32 DeltaY);
	void CycleGridFilter(int32 Delta);
	void ClickGridTab(int32 GridTab);
	// Q-614
	static TArray<ELoadoutV2PieceKind> GetSlotKinds(ELoadoutV2Slot GearSlot);
	static FText GetPieceKindName(ELoadoutV2PieceKind Kind);
	TArray<ELoadoutV2PieceKind> GetGridKinds() const;
	ELoadoutV2PieceKind GetGridKind() const;
	FText GetGridKindRefusal(ELoadoutV2PieceKind Kind) const;
	bool IsOnGridKinds() const { return bOnGridKinds && IsGridOpen(); }
	bool IsSkillGrid() const { return Mode == ELoadoutV2Mode::SkillPicker; }
	bool IsPickGrid() const { return IsGridOpen() || IsSkillGrid(); }
	int32 GetPickTileCount() const { return IsSkillGrid() ? SkillChoices.Num() : Items.Num(); }
	bool IsOnSkillFits() const { return bOnGridKinds && IsSkillGrid(); }
	void TurnGridKind(int32 Delta);
	void PickGridKind(int32 Index);

	const FLoadoutV2WeaponsPage &GetPage() const { return Page; }
	const TArray<FLoadoutV2ListRow> &GetListRows() const { return ListRows; }
	int32 FindListLine(ELoadoutV2ListRowKind Kind, int32 Index = INDEX_NONE) const;
	bool IsSectionOpen(ELoadoutV2ListRowKind Header, int32 Index = INDEX_NONE) const
	{
		return Header == ELoadoutV2ListRowKind::CosmeticHeader ? !ClosedCosmeticPlaces.Contains(Index)
			   : Header == ELoadoutV2ListRowKind::GearHeader	? bGearOpen
			   : Header == ELoadoutV2ListRowKind::ApparelHeader ? bApparelOpen
																: bItemsOpen;
	}
	bool IsOnApparelLine() const;
	// Q-641
	TArray<FCharacterSheetChange> GetLitStatChanges() const;
	ELoadoutV2Mode GetMode() const { return Mode; }
	bool IsSwapAsked() const { return SwapArmedLine != INDEX_NONE; }
	UWoRYesNoBox *GetYesNoBox() const { return YesNoBox; }
	// Q-655
	void OpenPieceOptions();
	void ClosePieceOptions();
	bool IsPieceOptionsOpen() const { return Mode == ELoadoutV2Mode::WindowItems && PieceOptionsLine != INDEX_NONE && PieceOptionsLine == Selected; }
	TArray<ELoadoutV2PieceOption> GetPieceOptions() const;
	int32 GetPieceOptionIndex() const { return PieceOption; }
	bool IsPieceOptionAsked() const { return bPieceOptionAsked; }
	void TurnPieceOption(int32 Delta);
	void PickPieceOption();
	bool IsAdding() const { return Mode == ELoadoutV2Mode::WindowKind || Mode == ELoadoutV2Mode::WindowSlots || Mode == ELoadoutV2Mode::WindowItems || Mode == ELoadoutV2Mode::WindowAsk; }
	const TArray<FLoadoutV2WindowItem> &GetItems() const { return Items; }
	const TArray<ELoadoutV2Slot> &GetSlots() const { return Slots; }
	const TArray<FLoadoutV2DetailLine> &GetDetails() const { return Details; }
	int32 GetSelected() const { return Selected; }
	const FText &GetMessage() const { return Message; }
	FText GetLineDetail(int32 Line) const;
	bool IsLineRefused(int32 Line) const;
	FText GetLineName(int32 Line) const;
	const FLoadoutV2Draft &GetDraft() const { return Draft; }
	const FText &GetStandingNote() const { return StandingNote; }
	const FLoadoutSavedList &GetSavedList() const { return Saved; }
	ELoadoutV2Tab GetTab() const { return Tab; }
	const FLoadoutV2InventoryPage &GetInventoryPage() const { return InventoryPage; }
	const TArray<FLoadoutScreenRow> &GetApparelRows() const { return ApparelRows; }
	const TArray<FLoadoutCosmeticRow> &GetCosmeticRows() const { return CosmeticRows; }
	const TArray<FLoadoutCosmeticChoice> &GetCosmeticChoices() const { return CosmeticChoices; }
	EInfusionLookKind GetCosmeticPlace() const;
	const FLoadoutCosmeticRow *GetCosmeticRow(int32 Line) const;
	bool IsRenaming() const { return bRenaming; }
	static bool IsSimpleView() { return bSimpleView; }
	EWoRMenuCue GetLastCue() const { return LastCue; }
	int32 GetFullRefreshCount() const { return FullRefreshCount; }
	int32 GetLightRefreshCount() const { return LightRefreshCount; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual void NativeOnFocusLost(const FFocusEvent &InFocusEvent) override;
	virtual void NativeOnDeactivated() override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent &InMouseEvent) override;
	// D-233
	virtual FReply NativeOnMouseWheel(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual bool NativeOnHandleBackAction() override;

private:
	void RefreshData();
	void RefreshView();
	void RefreshDetails();
	void StartHold(const FKey &Key, int32 DeltaX, int32 DeltaY);
	void StopHold();
	bool TickHold(float DeltaSeconds);
	FKey HeldKey;
	FIntPoint HeldDirection = FIntPoint::ZeroValue;
	FWoRHoldRepeat HoldRepeat;
	FTSTicker::FDelegateHandle HoldTicker;

	// UI_Theme 5a: a sound on every action: a move, a confirm, a back, a refusal.
	UPROPERTY(Config, EditDefaultsOnly, Category = "Sound")
	TSoftObjectPtr<USoundBase> MoveSound;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Sound")
	TSoftObjectPtr<USoundBase> ConfirmSound;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Sound")
	TSoftObjectPtr<USoundBase> BackSound;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Sound")
	TSoftObjectPtr<USoundBase> RefusedSound;
	/** The cues loaded so far, kept so they stay loaded. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> LoadedCueSounds;
	EWoRMenuCue LastCue = EWoRMenuCue::None;
	void PlayCue(EWoRMenuCue Cue);
	uint32 GetFocusKey() const;
	bool IsLitRefused() const;

	struct FItemFade
	{
		TWeakObjectPtr<UBorder> Item;
		FLinearColor From;
		FLinearColor To;
		float Elapsed = 0.0f;
	};
	struct FItemPress
	{
		TWeakObjectPtr<UBorder> Item;
		FLinearColor Normal;
		FLinearColor Darkened;
		float Elapsed = 0.0f;
	};
	UBorder *GetLitItem() const;
	void PressItem(UBorder *Item);
	void StartFeelTicker();
	bool TickFeel(float DeltaSeconds);
	float GetGridScrollTarget() const;
	TArray<FItemFade> ItemFades;
	TArray<FItemPress> ItemPresses;
	static constexpr float GRID_GLIDE_IDLE = -1.0f;
	float GridGlideFrom = 0.0f;
	float GridGlideTo = 0.0f;
	float GridGlideElapsed = GRID_GLIDE_IDLE;
	FTSTicker::FDelegateHandle FeelTicker;

	void RefreshSelection();
	void RefreshHover();
	void RefreshBox();
	void ScrollToSelection();
	FLinearColor GetLineColor(int32 Index, bool bSlotGrid) const;
	FLinearColor GetTileColor(int32 Index, bool bLocked, bool bSlotGrid) const;
	void SetItemColor(UBorder *Item, const FLinearColor &Color);
	int32 FullRefreshCount = 0;
	int32 LightRefreshCount = 0;
	uint32 GetHoverChipKey() const;
	uint32 HoverChipKey = 0;
	bool FindActive(ULoadoutComponent *&OutLoadout, UInventoryComponent *&OutInventory, const FCombatLoadout *&OutActive) const;

	int32 GetLineCount() const;
	// D-248
	FText GetLineSubName(int32 Line) const;
	struct FLineIcons
	{
		FLoadoutV2Icon Type;
		FLoadoutV2Icon Socket1;
		FLoadoutV2Icon Socket2;
		bool bHasTier = false;
		EItemTier Tier = EItemTier::F_Tier;
	};
	FLineIcons GetLineIcons(int32 Line) const;
	static UTexture2D *FindIcon(const FLoadoutV2Icon &Icon);
	FText GetLineTag(int32 Line) const;
	int32 GetBoxLine() const { return Selected; }
	TArray<FLoadoutV2DetailLine> BuildItemDetails(const FLoadoutV2WindowItem &Item) const;
	TArray<FLoadoutV2DetailLine> BuildSlotDetails(ELoadoutV2Slot GearSlot) const;
	FText GetTitle() const;
	FText GetHints() const;
	bool IsOnAddFrame() const;
	const FLoadoutV2Entry *GetFocusedEntry() const;

	bool PrepareWindow(const FLoadoutV2Entry *Entry);
	// Q-633
	void OpenWindowForNew();
	// D-230
	void OpenWindowForEntry(const FLoadoutV2Entry &Entry);
	bool IsReplacingKind() const;
	// Q-640
	bool FindWornEvolutionEntry(const FCombatLoadout &Active, FLoadoutV2Entry &OutEntry) const;
	FText CheckPickRules(const ULoadoutComponent &Loadout, const FCombatLoadout &Active, const FLoadoutV2Draft &Changed) const;
	// Q-633
	void CommitPick();
	void StayOnAppliedEntry(const FLoadoutV2Draft &Applied);
	void ResetDraftToLoadout();
	void StartDraft(ELoadoutV2DraftKind Kind);
	void BuildItems();
	void PickItem();
	bool PutPieceInDraft(ELoadoutV2Slot GearSlot, const FLoadoutV2WindowItem &Item);
	void RemoveEquipped();
	void ConfirmWindow();
	void ApplyWindowDraft();
	void CloseWindow();
	bool FindScreenRow(FLoadoutScreenRow &OutRow) const;
	// Q-648
	FText GetSocketSwapWarning(const FLoadoutV2WindowItem &Item) const;
	// D-285, D-284
	FText GetBondAsk(const FLoadoutV2WindowItem &Item) const;
	bool BuildLoadoutWithPick(const FLoadoutV2WindowItem &Item, const FCombatLoadout &Active, FCombatLoadout &OutAfter) const;
	void SyncYesNoBox();
	void AnswerAsk(bool bYes);
	UWoRYesNoBox *GetOrMakeYesNoBox();
	FText GetSlotName(ELoadoutV2Slot Slot) const;
	FText GetSlotValue(ELoadoutV2Slot Slot) const;

	void SelectOption();

	// D-249
	bool IsLoadoutAtTopLevel() const { return Mode == ELoadoutV2Mode::List || Mode == ELoadoutV2Mode::SkillRows; }
	bool IsInventoryGrid() const { return !bLoadoutOpen; }
	bool IsSocketGrid() const;
	void RefreshInventorySide();
	TArray<FLoadoutV2GridTile> GetInventoryTiles() const;
	int32 GetInventoryBoxTile() const { return InvSelected; }
	bool IsInventoryBox() const { return !bOnLoadoutSide && IsInventoryGrid(); }
	void SelectInventoryTab(EInventoryScreenTab NewTab);
	void SelectInventoryFilter(int32 Index);
	void ShowPage(int32 NewPage);
	bool IsAboveInventoryTiles() const { return bOnInvFilters || bOnInvKinds; }
	void RefreshRightPanel();
	bool BuildEquipCompare(FLoadoutV2Compare &OutResult, FText &OutEquippedName) const;
	bool bLoadoutOpen = false;
	bool bOnLoadoutSide = false;
	bool bOnInvFilters = false;
	bool bOnInvKinds = false;
	EInventoryScreenTab InvTab = EInventoryScreenTab::Gear;
	EInventoryScreenFilter InvFilter = EInventoryScreenFilter::All;
	EInventoryScreenSort InvSort = EInventoryScreenSort::Kind;
	TArray<EInventoryScreenFilter> InvFilters;
	FInventoryScreenPage InvPage;
	int32 InvSelected = 0;
	int32 HoveredInvTile = INDEX_NONE;
	int32 HoveredInvTab = INDEX_NONE;
	int32 GridColumnsLaidOut = 0;
	WoRMenuStyle::FChipRow InvTabChips;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> InvKindsPlate;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> InvKindUnderlines;
	// The Details column, and the middle panel's picture of the lit piece.
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RightSubText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RightNoteText;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> RightLines;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RightLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RightValues;
	/** B-598c piece 2: the Details column's buttons (a plate each: its key and verb, a reason under a greyed one). */
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> RightButtons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> RightButtonPlates;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RightButtonTexts;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RightButtonReasons;
	TArray<FLoadoutScreenDetail> InvFacts;
	TArray<FInventoryAction> InvActions;
	int32 InvConvertAction = INDEX_NONE;
	void PressConvertToEssence();
	bool bGiving = false;
	int32 GiveSelected = 0;
	FGuid PendingEquipGear;
	void RefreshInventoryActions();
	int32 FindRightButtonUnder(const FVector2D &ScreenPosition) const;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> BoxPictureFrame;
	UPROPERTY(Transient)
	TObjectPtr<UImage> BoxPicture;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> LoadoutTabsPanel;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> LoadoutButton;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LoadoutButtonText;

	// D-248
	void ApplyGridFilter();
	void RefreshGrid(bool bShown);
	// D-248
	// OBSOLETE (B-598c: the box is the fixed middle column, not on a canvas, so this returns at once; delete with WoRLoadoutV2Grid::PlaceCard after Crown's PIE pass).
	void PlaceBox(bool bGrid);
	void SettleViewNextFrame();
	bool bSettlePending = false;
	bool bSettlingView = false;
	/** The grid was scrolled by the wheel or its bar: the card is placed again beside its tile. */
	UFUNCTION()
	void HandleGridScrolled(float CurrentOffset);
	int32 FindTileUnder(const FVector2D &ScreenPosition) const;
	int32 FindGridTabUnder(const FVector2D &ScreenPosition) const;
	void LogGrid() const;
	void FilterSkillGrid();
	TArray<EWeaponType> GridTypes;
	bool bGridFiltered = false;
	EWeaponType GridFilter = EWeaponType::Sword;
	int32 GridPieceCount = 0;
	uint32 GridScrolledKey = 0;
	int32 HoveredGridTab = INDEX_NONE;
	void OpenSlot(int32 Index);
	void TurnEntryKind(ELoadoutV2DraftKind Kind);
	bool IsSocketSlot() const;
	bool bOnGridKinds = false;
	ELoadoutV2PieceKind SocketKind = ELoadoutV2PieceKind::Crystal;
	TArray<ELoadoutV2PieceKind> SocketKindsPresent;
	TMap<ELoadoutV2DraftKind, FLoadoutV2Draft> KindDrafts;
	WoRMenuStyle::FChipRow GridKindChips;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> GridKindsPlate;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> GridKindUnderlines;

	int32 FindLineUnder(const FVector2D &ScreenPosition) const;
	bool SetHovered(int32 MemberChip, int32 TabChip, int32 Line);

	void ShowTab(ELoadoutV2Tab NewTab);

	const FLoadoutV2Entry *GetRowEntry(int32 Line) const;
	const FLoadoutV2ListRow *GetListRow(int32 Line) const;
	void ToggleSection(ELoadoutV2ListRowKind Header, int32 Index = INDEX_NONE);
	void RefreshSkills();
	void PutPickedSkill();
	FText GetSkillsFullMessage() const;
	int32 GetPickedSlotNumber() const;
	void LogSkillsTab() const;
	FLoadoutV2SkillsPage SkillsPage;
	TSet<int32> ClosedSkillEntries;
	bool bSkillsAllLearned = false;
	WoRMenuStyle::FChipRow SkillFitsChips;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> SkillFitsPlate;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> SkillFitsUnderlines;
	TArray<FInventoryAction> SkillButtons;
	const TArray<FInventoryAction> &GetRightActions() const;
	int32 SkillsReturnLine = INDEX_NONE;
	TArray<FLoadoutV2SkillRowRef> SkillRows;
	int32 SkillRowSelected = 0;
	TArray<FLoadoutScreenChoice> SkillChoices;

	// D-230
	bool IsOnInventoryList() const { return Mode == ELoadoutV2Mode::List && Tab == ELoadoutV2Tab::Inventory; }
	const FLoadoutV2InventoryRow *GetInventoryRow(int32 Line) const { return IsOnInventoryList() && InventoryPage.Rows.IsValidIndex(Line) ? &InventoryPage.Rows[Line] : nullptr; }
	void RefreshInventory(const UInventoryComponent &Inventory, const FCombatLoadout &Active);
	void WearFromInventory();
	FLoadoutV2InventoryPage InventoryPage;

	int32 GetWornApparelCount() const;
	const FLoadoutScreenRow *GetFocusedApparelRow() const;
	FText GetApparelPlaceName(int32 Place) const;
	void OpenApparelItems();
	void BuildApparelItems();
	void PickApparel();

	void OpenCosmeticChoices();
	void PickCosmetic();

	void OpenSaved();
	void UseSaved();
	void DuplicateSaved();
	void StartRename();
	void CancelRename();
	UFUNCTION()
	void HandleNameCommitted(const FText &Text, ETextCommit::Type CommitMethod);

	TArray<FLoadoutScreenMember> Members;
	int32 MemberIndex = 0;
	FLoadoutV2WeaponsPage Page;
	TArray<FLoadoutV2ListRow> ListRows;
	bool bGearOpen = true;
	bool bItemsOpen = true;
	bool bApparelOpen = true;
	bool bLandOnPiece = true;
	bool bOptionsOnActivate = false;
	// S-58 step 3 (2c PIE): options another screen asked for; Back from them closes this one, back to that screen
	bool bBackClosesOptions = false;
	TArray<FLoadoutV2DetailLine> Details;
	ELoadoutV2Mode Mode = ELoadoutV2Mode::List;
	int32 Selected = 0;
	int32 ListSelected = 0;
	FText Message;
	bool bPushOutNote = false;
	FText StandingNote;
	FText LoadoutName;

	TArray<FLoadoutV2KindChoice> Kinds;
	bool bEditing = false;
	FLoadoutV2Entry EditEntry;
	FLoadoutV2Draft Draft;
	TArray<ELoadoutV2Slot> Slots;
	int32 SlotIndex = 0;
	TArray<FLoadoutV2WindowItem> Items;
	int32 PickedSocket = INDEX_NONE;
	bool bComparing = false;
	bool bRemoveArmed = false;
	FText RemoveAskText;
	// Q-648
	int32 SwapArmedLine = INDEX_NONE;
	int32 PieceOptionsLine = INDEX_NONE;
	int32 PieceOption = 0;
	bool bPieceOptionAsked = false;
	FText GetPieceOptionsLine() const;
	FGuid InvAskedGear;
	void PressInventoryPieceOption();
	bool bRemoveAllArmed = false;
	FLoadoutSavedList Saved;
	ELoadoutV2Tab Tab = ELoadoutV2Tab::Weapons;
	TArray<FLoadoutScreenRow> ApparelRows;
	TArray<FLoadoutCosmeticRow> CosmeticRows;
	TArray<FLoadoutCosmeticChoice> CosmeticChoices;
	TSet<int32> ClosedCosmeticPlaces;
	bool bRenaming = false;
	static bool bSimpleView;

	WoRMenuStyle::FChipRow MemberChips;
	WoRMenuStyle::FChipRow TabChips;
	int32 HoveredMemberChip = INDEX_NONE;
	int32 HoveredTabChip = INDEX_NONE;
	int32 HoveredLine = INDEX_NONE;
	double LastClickActionSeconds = 0.0;

	/** The loadout in use, top right ("Bruiser (2 of 5)"). */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LoadoutNameText;
	/** The details box's frame, hidden when the box has nothing to say. */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> DetailsBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;
	/** The saved loadout's new name; shown only while renaming (placeholder until the CommonUI screen, D-024). */
	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> NameBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CompareText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient)
	TObjectPtr<UWoRYesNoBox> YesNoBox; // B-660
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintsText;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ListBox;
	/** Crown (2026-11-18): a list longer than its panel scrolls inside it. */
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> ListScroll;
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> ListSizer;
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> ListArea;
	uint32 ScrolledViewKey = 0;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> LineRows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> LineNames;
	/** The quiet line under a row's name ("Sword (F)"), and the name column's box (narrower beside the grid). (D-248) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> LineSubNames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USizeBox>> LineNameColumns;
	/** The box round a row's name and quiet line: as wide as the name, up to the room the row gives it. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USizeBox>> LineNameSizers;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> LineDetails;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> LineTags;
	// A row's icons (made with the row, hidden until the icon table has a texture for them).
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> LineTypeIcons;
	/** On an adapter's type icon (its socket frame), its crystal's badge. (D-229) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> LineTypeCentres;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> LineSocket1Icons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> LineSocket2Icons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> LineTierIcons;
	/** The details box (or, in the window, the slots) on the right. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BoxTitleText;
	// The header: a quiet row above the title (the piece's icon and type), and the tier badge after the title.
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> BoxTypeRow;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BoxTypeText;
	UPROPERTY(Transient)
	TObjectPtr<UImage> BoxTitleIcon;
	UPROPERTY(Transient)
	TObjectPtr<UImage> BoxTitleTier;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> BoxLines;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> BoxTexts;
	// A box line is a row: its icon, its text, a tier badge.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UHorizontalBox>> BoxRows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> BoxIcons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> BoxTierIcons;

	// D-248 step 1: the grid's panel between the list and the box (hidden outside the grid), and its parts.
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> GridSizer;
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> BoxSizer;
	/** D-248 step 2: the thin frame around the details box; light while the box is the card beside a tile. */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> BoxFrame;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GridTitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GridCountText;
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> GridTabsRow;
	/** The grid's header line (the slot or tab, the count): with the tabs row, what stands above the tiles (PlaceBox). */
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> GridHeaderRow;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> GridTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> GridTabIcons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> GridTabLabels;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> GridScroll;
	UPROPERTY(Transient)
	TObjectPtr<UUniformGridPanel> GridTilePanel;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> GridTiles;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> GridTileIcons;
	/** The type in a word, shown on a tile whose type has no picture in the icon table. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> GridTileWords;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> GridTileTicks;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> GridTileLocks;
	/** B-598c piece 4: each tile's F badge (a picked fight item). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> GridTileFights;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> GridTileCounts;
	/** Each tile's tier badge (a skill's; a piece's tier stays in its text, D-248). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> GridTileTiers;
	/** The legend's words: a slot's "worn", the skill picker's "slotted already". */
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> GridLegendRow;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GridLegendWorn;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GridLegendLock;
};

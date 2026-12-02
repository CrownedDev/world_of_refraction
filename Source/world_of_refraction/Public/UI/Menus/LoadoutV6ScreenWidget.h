// S-58: Loadout v6 (docs/Design/screen_mockups/menus/loadout/v6/BUILD.md). Step 2: the overview; step 3: the gear view (A on an entry).
// Behind wor.UI.LoadoutV6 until Crown's PIE pass.
// TODO: S-58 steps 4-5: the skills view (Y inside an entry), the item picker; until then they open v2.

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/Menus/LoadoutV6GearModel.h"
#include "UI/Menus/LoadoutV6Model.h"
#include "UI/WoRActivatableWidget.h"
#include "LoadoutV6ScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UImage;
class UScrollBox;
class UTextBlock;
class UWidget;
class ULoadoutV2ScreenWidget;

UCLASS()
class WORLD_OF_REFRACTION_API ULoadoutV6ScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	ULoadoutV6ScreenWidget(const FObjectInitializer &ObjectInitializer);

	static bool IsOn();
	static ULoadoutV6ScreenWidget *Open(APlayerController *PC, FName CharacterKey = NAME_None);
	/** The Equipment page for the menus: v6 while wor.UI.LoadoutV6 is on, else v2 (OBSOLETE once v6 is the default, S-58 step 6). */
	static void OpenEquipment(APlayerController *PC, FName CharacterKey = NAME_None);

	void Load(FName CharacterKey);
	void MoveMember(int32 Delta);
	void MoveRow(int32 Delta);
	void PressSelect();
	void PressSetActive();
	void PressOptions();
	/** Q-S58 (a): Apparel and Cosmetics are still v2's pages. */
	ULoadoutV2ScreenWidget *OpenV2Page(int32 V2Page);

	// S-58 step 3: the gear view (BUILD.md §2): LB / RB slot, arrows piece, A equip, Y skills, B back to the overview
	bool IsInGear() const { return GearEntry != INDEX_NONE; }
	void MoveGearTab(int32 Delta);
	void MoveGearTile(int32 DeltaX, int32 DeltaY);
	void PressEquip();
	void LeaveGear();
	const TArray<FLoadoutV6GearTab> &GetGearTabs() const { return GearTabs; }
	int32 GetGearTab() const { return GearTab; }
	const TArray<FLoadoutV6GearTile> &GetGearTiles() const { return GearTiles; }
	int32 GetGearTile() const { return GearTile; }

	int32 GetMemberIndex() const { return MemberIndex; }
	int32 GetRow() const { return Row; }
	const TArray<FLoadoutV6Row> &GetRows() const { return Rows; }
	const FLoadoutV6MemberPages &GetPages() const { return Pages; }
	const FText &GetMessage() const { return Message; }

	static constexpr int32 APPAREL_V2_PAGE = 3;
	static constexpr int32 COSMETICS_V2_PAGE = 4;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Back from a v2 page opened on top: its changes show here. */
	virtual void NativeOnActivated() override;
	/** B in the gear view goes back to the overview, not out of the screen. */
	virtual bool NativeOnHandleBackAction() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void RefreshData();
	void Refresh();
	void RefreshHeader();
	void RefreshList();
	void RefreshSet(const FLoadoutV6SetView *View);
	void RefreshDetails(const FLoadoutV6SetView *View);
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;
	const FLoadoutV6Row *GetLitRow() const { return Rows.IsValidIndex(Row) ? &Rows[Row] : nullptr; }
	ULoadoutV2ScreenWidget *OpenV2() const;
	ULoadoutV2ScreenWidget *OpenV2OnLitRow(bool &bOutLanded);
	const FLoadoutV2Entry *GetGearEntry() const;
	const FLoadoutScreenMember *GetMember() const { return Members.IsValidIndex(MemberIndex) ? &Members[MemberIndex] : nullptr; }
	void RefreshGearTiles();
	void RefreshGear();
	void RefreshGearDetails();
	int32 FindTileUnder(const FPointerEvent &MouseEvent) const;

	TArray<FLoadoutScreenMember> Members;
	int32 MemberIndex = 0;
	FLoadoutV6MemberPages Pages;
	TArray<FLoadoutV6Row> Rows;
	int32 Row = INDEX_NONE;
	FText Message;

	// S-58 step 3: the gear view's entry (a Weapons page entry), its slot tabs and the lit slot's pieces
	int32 GearEntry = INDEX_NONE;
	TArray<FLoadoutV6GearTab> GearTabs;
	int32 GearTab = 0;
	TArray<FLoadoutV6GearTile> GearTiles;
	int32 GearTile = 0;
	// Q-648: the first A on a swap that loses a socketed piece only asks
	int32 SwapArmedTile = INDEX_NONE;

	// S-58 step 2b: built once (the TransBuffer gotcha), filled per refresh
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> MemberTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> MemberTabLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> PageTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PageTabLabels;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PlaceText;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> ListBox;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> RowBoxes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> RowFrames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> RowIconBoxes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> RowIcons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowNames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowLines;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> RowChipBoxes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowChips;
	// the small "Cells" before Gear's diamonds
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowChipLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowArrows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> PieceFrames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> PieceIcons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PiecePluses;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PiecePlaces;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PieceNames;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> SkillsHeader;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkillsCount;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> SkillFrames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> SkillNumberBoxes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SkillNumbers;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SkillNames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SkillSources;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SkillCosts;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailTitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailSub;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> StatRows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> StatLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> StatValues;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> DetailDivider;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailHint;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintsBar;

	// S-58 step 3: the gear view's middle panel and the compare panel's picture
	UPROPERTY(Transient)
	TObjectPtr<UWidget> SetPanel;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> GearPanel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GearTitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GearCells;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> GearTabBoxes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> GearTabLabels;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> GearGrid;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> GearGridRows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> TileBoxes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> TileFrames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> TileIcons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> TileTiers;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> TileTicks;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> TileLocks;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> TileCounts;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GearEmpty;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> DetailPictureBox;
	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailPicture;
};

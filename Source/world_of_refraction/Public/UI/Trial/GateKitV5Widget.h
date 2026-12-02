// S-33 step 2: the Gate's Starting equipment v5 overview (run/gate/kit/v5/BUILD.md §0, 0_overview.png), drawn from WoRGateKitV5.
// Behind wor.UI.GateKitV5 (default 0: the Gate still opens the old row page) until Crown's PIE pass.
// Step 3: the gear view (§1, 1_gear.png), A on a gear entry. Step 4: the skills view (§2, 2_skills.png), Y in the gear view or A on the Innate entry.
// Step 5: the item picker, A on an item row or + Add item (no mockup; laid out as the skills view, Q-S33 point 8).

#pragma once

#include "CoreMinimal.h"
#include "UI/Trial/GateKitV5Model.h"
#include "UI/Trial/GateKitModel.h"
#include "UI/WoRActivatableWidget.h"
#include "GateKitV5Widget.generated.h"

class APlayerController;
class UBorder;
class UImage;
class UScrollBox;
class UTextBlock;
class UWidget;

UCLASS()
class WORLD_OF_REFRACTION_API UGateKitV5Widget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UGateKitV5Widget(const FObjectInitializer &ObjectInitializer);

	static bool IsOn();
	static UGateKitV5Widget *Open(APlayerController *PC);
	/** The Gate's starting equipment page: v5 while wor.UI.GateKitV5 is on, else the old row page (OBSOLETE once v5 is the default). */
	static UObject *OpenStartingEquipment(APlayerController *PC);

	void Load();
	void MoveMember(int32 Delta);
	void MoveRow(int32 Delta);
	/** A on a gear entry opens its gear view, on the Innate entry its skills view, on an item row or + Add item the item picker. */
	void PressSelect();

	// S-33 step 3: the gear view (BUILD.md §1): LB / RB slot, arrows piece, A put in (saved at once), B back to the overview
	// Step 4: the skills view (§2) shares its tabs and grid: LB / RB skill place, arrows skill, A put in or swap; Y flips between the two
	bool IsInGear() const { return GearRow != INDEX_NONE && !bSkills && !bItems; }
	bool IsInSkills() const { return GearRow != INDEX_NONE && bSkills; }
	// Step 5: the item picker, A on an item row or + Add item: LB / RB item slot, arrows item, A put in / swap / take out
	bool IsInItems() const { return GearRow != INDEX_NONE && bItems; }
	void FlipSkills();
	void MoveGearTab(int32 Delta);
	void MoveGearTile(int32 DeltaX, int32 DeltaY);
	void PressPut();
	void LeaveGear();
	const TArray<FLoadoutV6GearTab> &GetGearTabs() const { return GearTabs; }
	int32 GetGearTab() const { return GearTab; }
	const TArray<FGateKitV5Tile> &GetGearTiles() const { return GearTiles; }
	int32 GetGearTile() const { return GearTile; }
	const FStartKitPick &GetPick() const { return Pick; }

	int32 GetMemberIndex() const { return MemberIndex; }
	int32 GetRow() const { return Row; }
	const TArray<FLoadoutV6Row> &GetRows() const { return Rows; }
	bool IsSet() const { return bSet; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Back from the old row page opened on top: its changes show here. */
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
	void RefreshGearTiles();
	void RefreshGear();
	void RefreshGearDetails();
	int32 FindTileUnder(const FPointerEvent &MouseEvent) const;
	const FGateKitMember *GetMember() const { return Members.IsValidIndex(MemberIndex) ? &Members[MemberIndex] : nullptr; }
	const FLoadoutV6Row *GetLitRow() const { return Rows.IsValidIndex(Row) ? &Rows[Row] : nullptr; }

	TArray<FGateKitMember> Members;
	int32 MemberIndex = 0;
	FStartKitPick Pick;
	bool bSet = false;
	bool bHasList = false;
	TArray<FLoadoutV6Row> Rows;
	int32 Row = INDEX_NONE;
	// step 2: the old row page A opened, read back on return for its member
	TWeakObjectPtr<class UGateKitWidget> OldPage;

	// S-33 step 3: the gear view's entry row, its slot tabs and the lit slot's starter choices; step 4: in the skills view, its places and skills
	bool IsInSet() const { return GearRow != INDEX_NONE; }
	bool HasGearView() const;
	bool HasSkillsView() const;
	/** The skills view's place A fills: the lit one, or the first empty one when the lit empty one is further on. */
	int32 GetTargetPlace() const;
	// the skills view and the item picker: numbered places as tabs, one grid for all of them
	bool IsNumbered() const { return bSkills || bItems; }
	void ClampGearTiles();
	int32 GearRow = INDEX_NONE;
	bool bSkills = false;
	bool bItems = false;
	// the member's pouch stacks, for the item rows and the picker
	TMap<FCrystalId, int32> Owned;
	TArray<FLoadoutV6GearTab> GearTabs;
	int32 GearTab = 0;
	TArray<FGateKitV5Tile> GearTiles;
	int32 GearTile = 0;

	// built once (the TransBuffer gotcha), filled per refresh
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> MemberTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> MemberTabLabels;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ClassText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SavedText;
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
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowChipLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowArrows;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SetTitle;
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
	TObjectPtr<UTextBlock> HintsBar;

	// S-33 step 3: the gear view's middle panel (shown instead of the set) and the right panel's picture
	UPROPERTY(Transient)
	TObjectPtr<UWidget> SetPanel;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> GearPanel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GearTitle;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> GearTabBoxes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> GearTabLabels;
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
	TObjectPtr<UTextBlock> GearEmpty;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GearHintText;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> DetailPictureBox;
	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailPicture;
};

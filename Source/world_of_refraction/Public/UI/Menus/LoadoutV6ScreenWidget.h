// S-58: Loadout v6 (docs/Design/screen_mockups/menus/loadout/v6/BUILD.md). Step 2: the overview; behind wor.UI.LoadoutV6 until Crown's PIE pass.
// TODO: S-58 steps 3-5: the gear view (A on an entry), the skills view (Y inside an entry), the item picker; until then they open v2.

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/Menus/LoadoutV6Model.h"
#include "UI/WoRActivatableWidget.h"
#include "LoadoutV6ScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UTextBlock;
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
	void OpenV2Page(int32 V2Page);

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
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void RefreshData();
	void Refresh();
	void FillLines(const TArray<TObjectPtr<UTextBlock>> &Lines, const TArray<FText> &Texts, int32 DimFrom = INDEX_NONE) const;
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;
	const FLoadoutV6Row *GetLitRow() const { return Rows.IsValidIndex(Row) ? &Rows[Row] : nullptr; }
	ULoadoutV2ScreenWidget *OpenV2() const;

	TArray<FLoadoutScreenMember> Members;
	int32 MemberIndex = 0;
	FLoadoutV6MemberPages Pages;
	TArray<FLoadoutV6Row> Rows;
	int32 Row = INDEX_NONE;
	FText Message;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MemberText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PageText;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> RowFrames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowNames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowLines;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowChips;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SetLines;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailTitle;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> DetailLines;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;
};

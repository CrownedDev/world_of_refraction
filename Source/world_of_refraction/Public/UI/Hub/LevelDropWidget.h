// D-102, D-156, D-214, Q-156, D-024, S-29 (run/rest_spot/v2 BUILD.md §2)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Character/EWorldPillar.h"
#include "UI/Hub/LevelUpScreenModel.h"
#include "UI/Menus/MenuChipRow.h"
#include "LevelDropWidget.generated.h"

class UCharacterData;
struct FPartyMember;
class UButton;
class UTextBlock;

/** Level up: one member at a time (LT / RT), Mind / Body / Spirit rows and the Rest point row (points sold here). */
UCLASS()
class WORLD_OF_REFRACTION_API ULevelDropWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static ULevelDropWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetLevelDropWidgetString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	/** S-19: keys and pad work the rows (WoRMenuStyle::HandleButtonListKey); previewed so a clicked button can't take Confirm. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;

private:
	static constexpr int32 REST_POINT_ROW = 3;

	int32 LitButton = 0;

	TArray<const FPartyMember *> GatherMembers() const;
	const FPartyMember *SelectedMember() const;
	// D-241
	FText MemberNameOf(const FPartyMember &Member) const;

	void MoveMember(int32 Delta);
	int32 GetWalletPrisms() const;
	FLevelUpInput MakeInput(const FPartyMember &Member, int32 Row) const;
	void PaintRows();
	void RefreshPanel(const FPartyMember &Member);

	void Place(EWorldPillar Pillar);
	void ActOnPillar(EWorldPillar Pillar);
	void Close();

	UFUNCTION()
	void HandleMindClicked();

	UFUNCTION()
	void HandleBodyClicked();

	UFUNCTION()
	void HandleSpiritClicked();

	/** The Rest point row: buy the member one point for run Prisms. (D-214, D-289) */
	UFUNCTION()
	void HandleBuyClicked();

	int32 MemberIndex = 0;

	FText StatusText;
	bool bStatusRefused = false;

	WoRMenuStyle::FChipRow MemberTabs;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY()
	TObjectPtr<UTextBlock> PointsText;

	UPROPERTY()
	TObjectPtr<UTextBlock> PrismsText;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> PillarSubTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> PillarLevelTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> PillarNextTexts;

	UPROPERTY()
	TObjectPtr<UTextBlock> RestPointName;

	UPROPERTY()
	TObjectPtr<UTextBlock> RestPointLine;

	UPROPERTY()
	TObjectPtr<UTextBlock> RestPointPrice;

	UPROPERTY()
	TObjectPtr<UTextBlock> PanelHeading;

	UPROPERTY()
	TObjectPtr<UTextBlock> PanelLine;

	UPROPERTY()
	TObjectPtr<UTextBlock> PanelShort;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	UPROPERTY()
	TObjectPtr<UTextBlock> HintBar;
};

// D-024, D-214, S-29 (run/rest_spot/v2 BUILD.md §1, §3, §4)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RestSpotWidget.generated.h"

class UTextBlock;
class UButton;
class UProgressBar;
class UWidget;
class UWoRYesNoBox;
class APlayerController;
class ATrialRestSpot;

/** The rest menu: rows on the left, the party restored in the middle, the lit row described on the right. */
UCLASS()
class WORLD_OF_REFRACTION_API URestSpotWidget : public UUserWidget
{
	GENERATED_BODY()
	friend class FMiniBossReviveSpec;

public:
	/** S-44: LitRow is the row lit on open (Back from a screen lights the row it was opened from). */
	static URestSpotWidget *Open(APlayerController *PC, int32 LitRow = 0);

	/** S-52b: true while this player's rest menu is on screen, so the field's interact prompt hides behind it. */
	static bool IsOpenFor(const APlayerController *PC);

	/** S-44: the row font size, down to a floor, whose width at that size (WidthAtSize) fits Width. */
	static int32 FitRowLabelFontSize(TFunctionRef<float(int32 FontSize)> WidthAtSize, float Width);
	static constexpr int32 ROW_LABEL_MIN_FONT_SIZE = 14;

	// Q-450
	void SetHostRevive(bool bCanRevive, int32 RevivalNumber, const FText &OpponentName);

	FString GetRestSpotWidgetString() const;

	FText GetReviveRowText() const;

	/** S-39: the header's "kind · trial" line. */
	FText GetSubtitle() const;

	/** S-39: the spot kind under the title: its service, else a mini-boss's spot, the entrance, or one in the wild. */
	static FText GetSpotKindName(const ATrialRestSpot *Spot);

	/** S-39: a screen opened from the rest menu comes back to it when the last screen closes (Back). */
	static void ReturnHereAfterScreens(APlayerController *PC, int32 LitRow = 0, int32 TicksLeft = SCREEN_SHOW_WAIT_TICKS);

	/** How many frames to wait for a pushed screen to show (its transition) before giving up the way back. */
	static constexpr int32 SCREEN_SHOW_WAIT_TICKS = 120;

	// Q-187e
	static void CastReviveVoteFor(APlayerController *PC, bool bYes);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	/** S-19: keys and pad work the rows (WoRMenuStyle::HandleButtonListKey); previewed so a clicked button can't take Confirm. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;

private:
	static constexpr int32 MAX_SIDE_LINES = 4;

	void Refresh();
	void RefreshParty();
	void RefreshSide();
	void SetSideLines(const TArray<TPair<FText, FText>> &Lines, const TArray<FLinearColor> &Colors);
	bool IsLit(const UButton *Button) const;
	bool IsVoteOpen() const;
	bool IsMyVoteTurn() const;
	int32 GetRevivalNumber() const;
	FText GetReviveOpponent() const;
	int32 GetRowIndex(const UButton *Row) const;
	int32 LitButton = 0;

	/** The level screen (place pillar points; B-447: they are bought from the trial NPC). */
	UFUNCTION()
	void HandleLevelUpClicked();

	UFUNCTION()
	void HandleInventoryClicked();

	/** Opens the shared Yes / No box with the leave text and the take-home table. (S-29) */
	UFUNCTION()
	void HandleLeaveClicked();

	void ConfirmLeave();

	/** Revive the mini-boss whose rest spot this is; while its vote is open, A answers Yes. (Q-187b, Q-187e) */
	UFUNCTION()
	void HandleReviveClicked();

	/** The revive vote changed (AWoRGameState::OnReviveVoteChanged): redraw. */
	UFUNCTION()
	void HandleReviveVoteChanged();
	/** The host hands the run over to the next player (shown only to a host with another player). */
	UFUNCTION()
	void HandleHandOverClicked();
	/** The host opens the invite screen (the party stays at the rest spot, so friends can be seated). */
	UFUNCTION()
	void HandleInviteClicked();

	/** The rest point's vendor (the Blacksmith at an anvil, the Spiritualist at a ritual tree). (D-214) */
	UFUNCTION()
	void HandleServiceClicked();

	/** S-31 (D-293.3): the run's starting rest spot sells the portal shop's goods, for the run. */
	UFUNCTION()
	void HandlePortalShopClicked();

	/** S-69 (D-303): the run's starting rest spot upgrades any owned gear or skill and merges crystals, through the hub's own pages. */
	UFUNCTION()
	void HandleUpgradeClicked();

	void Close();
	void CloseMenu();

	TWeakObjectPtr<const ATrialRestSpot> Spot;

	bool bConfirmingLeave = false;

	bool bHostCanRevive = false;
	int32 HostRevivalNumber = 0;
	FText HostOpponentName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SubtitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PrismsText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> LevelUpButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LevelUpBadge;

	UPROPERTY(Transient)
	TObjectPtr<UButton> InventoryButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ServiceButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ServiceLabel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> PortalShopButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> UpgradeButton;

	/** Revive, with its label and its "n of 3" badge. */
	UPROPERTY(Transient)
	TObjectPtr<UButton> ReviveButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReviveLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReviveBadge;

	/** Invite friends (the host only). */
	UPROPERTY(Transient)
	TObjectPtr<UButton> InviteButton;

	/** Hand over host. */
	UPROPERTY(Transient)
	TObjectPtr<UButton> HandOverButton;

	/** Extract; a client's row reads Leave. */
	UPROPERTY(Transient)
	TObjectPtr<UButton> LeaveButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LeaveLabel;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> PartyPanel;

	/** S-39: the right panel, hidden with the party panel under the Extract confirm (BUILD.md §4). */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> SidePanel;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> MemberRows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> MemberNames;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProgressBar>> HPBars;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> HPValues;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProgressBar>> EPBars;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> EPValues;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SideHeading;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SideBody;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> SideLineRows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SideLineLabels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SideLineValues;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SideFoot;

	/** The spot's points line (D-289), at the bottom of the Level up description. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SideNote;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintBar;

	/** Extract / Leave: the leave text, the Earned / You get table (host), the shared Yes / No box. (D-286) */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> ConfirmPanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ConfirmText;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> PayoutTable;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PayoutValues;

	UPROPERTY(Transient)
	TObjectPtr<UWoRYesNoBox> YesNoBox;
};

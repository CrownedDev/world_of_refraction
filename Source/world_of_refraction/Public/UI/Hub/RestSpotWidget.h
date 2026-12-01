// D-024, D-214

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RestSpotWidget.generated.h"

class UTextBlock;
class UButton;
class APlayerController;
class ATrialRestSpot;

UCLASS()
class WORLD_OF_REFRACTION_API URestSpotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static URestSpotWidget *Open(APlayerController *PC);

	// Q-450
	void SetHostRevive(bool bCanRevive, int32 RevivalNumber, const FText &OpponentName);

	FString GetRestSpotWidgetString() const;

	FText GetReviveRowText() const;

	// Q-187e
	static void CastReviveVoteFor(APlayerController *PC, bool bYes);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	/** S-19: keys and pad work the buttons (WoRMenuStyle::HandleButtonListKey); previewed so a clicked button can't take Confirm. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;

private:
	void Refresh();
	int32 LitButton = 0;

	/** The level screen (place pillar points; B-447: they are bought from the trial NPC). */
	UFUNCTION()
	void HandleLevelUpClicked();

	UFUNCTION()
	void HandleInventoryClicked();

	UFUNCTION()
	void HandleLeaveClicked();

	UFUNCTION()
	void HandleConfirmLeaveClicked();

	UFUNCTION()
	void HandleCloseClicked();

	/** Revive the mini-boss whose rest spot this is (shown only when it can be). (Q-187b) */
	UFUNCTION()
	void HandleReviveClicked();

	/** This player's answer to the open revive vote. (Q-187e) */
	UFUNCTION()
	void HandleVoteYesClicked();
	UFUNCTION()
	void HandleVoteNoClicked();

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

	void CloseMenu();

	TWeakObjectPtr<const ATrialRestSpot> Spot;

	/** What the service says here (a shrine: whether it sells points this run). */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ServiceText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ServiceButton;

	bool bConfirmingLeave = false;

	bool bHostCanRevive = false;
	int32 HostRevivalNumber = 0;
	FText HostOpponentName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PayoutText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ConfirmText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ConfirmButton;

	/** Revive, with its label (which revival, how many left). */
	UPROPERTY(Transient)
	TObjectPtr<UButton> ReviveButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReviveLabel;

	/** The vote's line and this player's two answers (placeholder until the real screen). (Q-187e) */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> VoteText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> VoteYesButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> VoteNoButton;
	/** Hand over host. */
	UPROPERTY(Transient)
	TObjectPtr<UButton> HandOverButton;
	/** Invite friends (the host only). */
	UPROPERTY(Transient)
	TObjectPtr<UButton> InviteButton;

	/** Leave, hidden on a client (with the run's earnings) until B-187e routes it to the host. */
	UPROPERTY(Transient)
	TObjectPtr<UButton> LeaveButton;
};

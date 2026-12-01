// D-102, D-156, D-214, Q-156, D-024

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Character/EWorldPillar.h"
#include "LevelDropWidget.generated.h"

class UCharacterData;
struct FPartyMember;
class UButton;
class UTextBlock;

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
	/** S-19: keys and pad work the buttons (WoRMenuStyle::HandleButtonListKey); previewed so a clicked button can't take Confirm. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;

private:
	int32 LitButton = 0;

	TArray<const FPartyMember *> GatherMembers() const;
	const FPartyMember *SelectedMember() const;
	// D-241
	FText MemberNameOf(const FPartyMember &Member) const;

	void Place(EWorldPillar Pillar);

	UFUNCTION()
	void HandleNextMemberClicked();

	UFUNCTION()
	void HandleMindClicked();

	UFUNCTION()
	void HandleBodyClicked();

	UFUNCTION()
	void HandleSpiritClicked();

	UFUNCTION()
	void HandleCloseClicked();

	/** Buy the member one point for run Prisms (only at this run's shrine). (D-214) */
	UFUNCTION()
	void HandleBuyClicked();

	int32 MemberIndex = 0;

	FText StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> WaitingText;

	UPROPERTY()
	TObjectPtr<UTextBlock> MemberText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	/** Buy a point and its label (the price follows the member); shown only at this run's shrine. */
	UPROPERTY()
	TObjectPtr<UButton> BuyButton;

	UPROPERTY()
	TObjectPtr<UTextBlock> BuyLabel;
};

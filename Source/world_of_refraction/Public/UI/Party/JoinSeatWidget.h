// D-150, D-024
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Party/Party.h"
#include "JoinSeatWidget.generated.h"

class UButton;
class UTextBlock;
class UParty;

UCLASS()
class WORLD_OF_REFRACTION_API UJoinSeatWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UJoinSeatWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetJoinSeatString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	static_assert(PartyConstants::MAX_PARTY_MEMBERS == 3, "Add a seat handler per party slot");
	UFUNCTION()
	void HandleSlot1Clicked();
	UFUNCTION()
	void HandleSlot2Clicked();
	UFUNCTION()
	void HandleRefuseClicked();
	UFUNCTION()
	void HandleCloseClicked();
	UFUNCTION()
	void HandlePartyChanged(UParty *Party);

	int32 FirstRequestPlayerId() const;
	void GiveSeat(int32 SlotIndex);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RequestsText;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SeatTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> SeatButtons;
};

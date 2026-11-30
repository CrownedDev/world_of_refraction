// D-024
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InviteWidget.generated.h"

class UButton;
class UTextBlock;
class APlayerController;

UCLASS()
class WORLD_OF_REFRACTION_API UInviteWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UInviteWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetInviteString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandlePreviousClicked();
	UFUNCTION()
	void HandleNextClicked();
	UFUNCTION()
	void HandleInviteClicked();
	UFUNCTION()
	void HandleHostClicked();
	UFUNCTION()
	void HandleSeatClicked();
	UFUNCTION()
	void HandleCloseClicked();

	void HandleFriendsRead();
	void Close();

	int32 PickedFriend = 0;
	FDelegateHandle FriendsReadHandle;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SessionText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FriendsText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InviteLabel;
	UPROPERTY(Transient)
	TObjectPtr<UButton> InviteButton;
	UPROPERTY(Transient)
	TObjectPtr<UButton> HostButton;
};

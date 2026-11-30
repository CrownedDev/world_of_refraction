// D-097, Q-239, D-024

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ItemSlotUpgradeWidget.generated.h"

class APlayerController;
class UButton;
class UCurrencyComponent;
class UPoolSubsystem;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UItemSlotUpgradeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UItemSlotUpgradeWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetItemSlotUpgradeString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	struct FMember
	{
		FName Key;
		FText Name;
	};

	TArray<FMember> GatherMembers() const;
	UPoolSubsystem *GetPool() const;

	UCurrencyComponent *GetWallet() const;

	UFUNCTION()
	void HandleNextClicked();

	UFUNCTION()
	void HandleBuyClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY()
	TObjectPtr<UTextBlock> MemberText;

	UPROPERTY()
	TObjectPtr<UButton> BuyButton;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	int32 MemberIndex = 0;
	FText Status;
};

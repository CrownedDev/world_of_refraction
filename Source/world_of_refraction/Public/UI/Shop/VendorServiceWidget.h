// D-177, D-193, D-016

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Shop/VendorServices.h"
#include "VendorServiceWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UVendorServiceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UVendorServiceWidget *Open(APlayerController *PC, EMerchantType Vendor);

	void Refresh();

	FString GetVendorServiceString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	TArray<EVendorService> GatherServices() const;
	TArray<FName> GatherMembers(TArray<FText> &OutNames) const;

	UFUNCTION()
	void HandleNextServiceClicked();
	UFUNCTION()
	void HandleNextMemberClicked();
	UFUNCTION()
	void HandleNextItemClicked();
	UFUNCTION()
	void HandleActClicked();
	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;
	UPROPERTY()
	TObjectPtr<UTextBlock> MemberText;
	UPROPERTY()
	TObjectPtr<UTextBlock> ItemText;
	UPROPERTY()
	TObjectPtr<UTextBlock> ActLabel;
	UPROPERTY()
	TObjectPtr<UButton> ActButton;
	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	EMerchantType Vendor = EMerchantType::Blacksmith;
	int32 ServiceIndex = 0;
	int32 MemberIndex = 0;
	int32 ItemIndex = 0;
	bool bConfirming = false;
	FText Status;
};

// D-024

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Character/Forms/CharacterFormData.h"
#include "CharacterFormWidget.generated.h"

class UCharacterFormSubsystem;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UCharacterFormWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UCharacterFormWidget *Open(APlayerController *PC);

	bool SelectNextForm();

	EFormSwitchRefusal WearSelected();
	EFormSwitchRefusal TakeOffSkin();
	bool PickBaseForm(EPlayerBaseForm Base);

	void ShowPage();

	UCharacterFormData *GetSelectedForm() const { return Selected; }
	const FText &GetTitle() const { return Title; }
	const FText &GetBody() const { return Body; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleNextClicked();

	UFUNCTION()
	void HandleWearClicked();

	UFUNCTION()
	void HandleTakeOffClicked();

	UFUNCTION()
	void HandleMannyClicked();

	UFUNCTION()
	void HandleQuinnClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UCharacterFormSubsystem *GetForms() const;
	void ShowStatus(const FText &InStatus);

	UPROPERTY()
	TObjectPtr<UCharacterFormData> Selected;

	FText Title;
	FText Body;
	FText Status;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY()
	TObjectPtr<UTextBlock> BodyText;
};

// D-024

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Field/FieldSkillTypes.h"
#include "FieldSkillPickerWidget.generated.h"

class UButton;
class UTextBlock;
class UFieldMovementComponent;

UCLASS()
class WORLD_OF_REFRACTION_API UFieldSkillPickerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UFieldSkillPickerWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetPickerString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	/** Next source (Innate -> Weapon -> Ring); the type list follows its element. Picks nothing yet. */
	UFUNCTION()
	void HandleSourceClicked();

	/** Picks the next movement type unlocked for the shown source's element (wrapping). */
	UFUNCTION()
	void HandleTypeClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UFieldMovementComponent *GetFieldMovement() const;

	TArray<EFieldMovementType> GetPickableTypes() const;

	EFieldSkillSource ShownSource = EFieldSkillSource::Innate;

	EFieldSkillRefusal LastRefusal = EFieldSkillRefusal::None;

	UPROPERTY()
	TObjectPtr<UTextBlock> SourceText;

	UPROPERTY()
	TObjectPtr<UTextBlock> TypeText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText;
};

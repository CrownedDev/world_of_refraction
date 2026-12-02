// D-024

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "YesNoBox.generated.h"

class UBorder;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UWoRYesNoBox : public UUserWidget
{
	GENERATED_BODY()

public:
	using FOnAnswer = TFunction<void(bool bYes)>;

	void Ask(const FText &Question, FOnAnswer OnAnswer);
	void Close();

	bool IsOpen() const { return bOpen; }
	bool IsYesLit() const { return bYesLit; }
	const FText &GetQuestion() const { return Question; }

	void Move();
	void Answer() { Choose(bYesLit); }
	void Choose(bool bYes);

	bool HandleKey(const FKey &Key);

	FString GetBoxString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void PushToWidgets();
	int32 FindAnswerUnder(const FPointerEvent &MouseEvent) const;

	bool bOpen = false;
	bool bYesLit = false;
	FText Question;
	FOnAnswer PendingAnswer;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> QuestionText;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> YesBox;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> NoBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;
	/** S-52: the hints take two rows, so a narrow panel doesn't cut them off. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ChooseHintText;
};

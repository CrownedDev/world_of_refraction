// YesNoBox.h
// B-660 (Crown, assessment finding #5): the small Yes / No box every ask that destroys, locks or can't be undone uses,
// in place of "press the same button again". As the title's delete (B-546): No lit first, Left / Right (D-pad, stick)
// move, Confirm (Enter, Space, A) picks, Back (Esc, Backspace, B) is No, a click picks. Placeholder until the CommonUI
// screens (D-024).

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

	/** Opens on Question (the ask's own text), No lit. OnAnswer runs once: Yes, or No (Back too). The box is closed
	 *  when it runs, so it may ask again. */
	void Ask(const FText &Question, FOnAnswer OnAnswer);
	/** Closes without an answer (the host moved on: another row, tab or member). */
	void Close();

	bool IsOpen() const { return bOpen; }
	bool IsYesLit() const { return bYesLit; }
	const FText &GetQuestion() const { return Question; }

	/** Left / Right: the other answer. */
	void Move();
	/** Confirm: the lit answer. */
	void Answer() { Choose(bYesLit); }
	/** A click on an answer, or Back (No). */
	void Choose(bool bYes);

	/** While open every key is the box's: Left / Right move, Confirm answers, Back is No, the rest do nothing. False
	 *  when closed (the host's keys). */
	bool HandleKey(const FKey &Key);

	/** Debug: open or not, the question and the lit answer. */
	FString GetBoxString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void PushToWidgets();
	/** 1 Yes, 0 No, INDEX_NONE neither. */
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
};

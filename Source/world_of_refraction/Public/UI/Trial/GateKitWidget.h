// D-288: the Gate's starting kit page. Placeholder until the CommonUI screen (D-024).

#pragma once

#include "CoreMinimal.h"
#include "UI/Trial/GateKitModel.h"
#include "UI/WoRActivatableWidget.h"
#include "GateKitWidget.generated.h"

class APlayerController;
class UBorder;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UGateKitWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UGateKitWidget(const FObjectInitializer &ObjectInitializer);

	static UGateKitWidget *Open(APlayerController *PC);

	void Load();
	void MoveMember(int32 Delta);
	void MoveRow(int32 Delta);
	/** Steps the lit row and saves the member's kit at once. */
	void ChangeRow(int32 Delta);

	int32 GetMemberIndex() const { return MemberIndex; }
	int32 GetRow() const { return Row; }
	const FStartKitPick &GetPick() const { return Pick; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void LoadMemberPick();
	void Refresh();
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;
	const FGateKitMember *GetMember() const { return Members.IsValidIndex(MemberIndex) ? &Members[MemberIndex] : nullptr; }

	TArray<FGateKitMember> Members;
	int32 MemberIndex = 0;
	int32 Row = 0;
	FStartKitPick Pick;
	bool bSet = false;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MemberText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StateText;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> RowFrames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowTexts;
};

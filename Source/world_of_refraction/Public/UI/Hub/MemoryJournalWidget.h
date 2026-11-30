// Q-194, D-100, Q-397b, D-024

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MemoryJournalWidget.generated.h"

class UButton;
class UMemoryJournalSubsystem;
class UMemoryJournalWidget;
class UStoryLinesData;
class UTextBlock;
class UVerticalBox;
struct FStoryConversation;

/** One Show / Hide button's quest (a button's click carries no data). (Q-397b, D-198) */
UCLASS()
class UJournalRevealAction : public UObject
{
	GENERATED_BODY()

public:
	FName QuestId;
	TWeakObjectPtr<UMemoryJournalWidget> Journal;

	UFUNCTION()
	void HandleClicked();
};

UCLASS()
class WORLD_OF_REFRACTION_API UMemoryJournalWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UMemoryJournalWidget *Open(APlayerController *PC);

	void SetStory(const TArray<UStoryLinesData *> &InStory);

	void ShowJournalPage();

	// Q-397b, D-196, D-198
	void ShowQuestsPage();

	// D-198, Q-397b
	bool ToggleQuestShown(FName QuestId);
	bool IsQuestRevealed(FName QuestId) const { return RevealedQuests.Contains(QuestId); }

	// Q-397b
	TArray<FName> GetMaskedQuestIds() const;

	// Q-397b
	void Close();

	bool HearNextVLine();

	bool SelectNextConversation();

	bool AdvanceConversation();

	const FText &GetTitle() const { return Title; }
	const FText &GetBody() const { return Body; }

	FString GetJournalWidgetString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleJournalClicked();

	UFUNCTION()
	void HandleQuestsClicked();

	UFUNCTION()
	void HandleVClicked();

	UFUNCTION()
	void HandleConversationsClicked();

	UFUNCTION()
	void HandleNextClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UMemoryJournalSubsystem *GetJournal() const;
	void SetPage(const FText &NewTitle, const FText &NewBody);
	void ShowConversationLine();

	int32 FindSelectedConversation(const TArray<const FStoryConversation *> &Unlocked) const;

	UPROPERTY()
	TArray<TObjectPtr<UStoryLinesData>> Story;

	FText Title;
	FText Body;

	enum class EPage : uint8
	{
		Journal,
		V,
		Conversation,
		Quests
	};
	EPage Page = EPage::Journal;
	FName SelectedConversation;
	int32 LineIndex = 0;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY()
	TObjectPtr<UTextBlock> BodyText;

	// Q-397b
	struct FSecretQuestRow
	{
		FName QuestId;
		FText MaskedName;
		bool bShown = false;
	};
	TArray<FSecretQuestRow> SecretQuests;
	TSet<FName> RevealedQuests;

	// D-198
	void RebuildRevealButtons();

	UPROPERTY()
	TObjectPtr<UVerticalBox> RevealBox;

	UPROPERTY()
	TArray<TObjectPtr<UJournalRevealAction>> RevealActions;
};

// D-100, D-171

#pragma once

#include "CoreMinimal.h"
#include "Conditions/WoRCondition.h"
#include "Engine/DataAsset.h"
#include "Memory/MemoryData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "HiddenQuestData.generated.h"

/** What kind of quest a quest asset is. Append only (assets store it). */
UENUM(BlueprintType)
enum class EQuestKind : uint8
{
	/** No hints (D-100, MemoryCatalogue §3.6). */
	Hidden = 0,
	/** The main story's, visible and tracked (§3.12). */
	Main = 1,
	/** Optional, visible and tracked (§3.13). */
	Side = 2
};

/** One way in: Memory, got at Depth (None: at any depth, and a memory for every character). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FHiddenQuestStart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TObjectPtr<UMemoryData> Memory = nullptr;

	/** Set per depth (Crown): a memory can start this quest for the character it is Deep for and not a Minor one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	EMemoryDepth Depth = EMemoryDepth::None;
};

/** One step: Conditions met at TimesInOneRun memory events within one run (the count resets at run end). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FHiddenQuestStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FWoRConditionSet Conditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (ClampMin = 1))
	int32 TimesInOneRun = 1;

	/** B-388: the goal shown in the journal while this step is in progress. B-397 (D-171): a found hidden quest shows
	 *  it too (validation warns when a hidden quest's step has none). TODO(Crown): content. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText Goal;

	/** Given when this step is done. (Q-378) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FMemoryReward> Rewards;

	/** For designers only; never shown (no hints, D-100). */
	UPROPERTY(EditAnywhere, Category = "Quest")
	FString DesignerNote;
};

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UHiddenQuestData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Saved progress keys by this; empty: the asset's name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName QuestId;

	/** Hidden (the default, no hints), or a visible Main / Side quest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	EQuestKind Kind = EQuestKind::Hidden;

	/** B-388: the quest's name in the journal and its notices (B-397: a found hidden quest's too; validation warns when
	 *  a hidden quest has none). TODO(Crown): content. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FHiddenQuestStart> Starts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FHiddenQuestStep> Steps;

	/** Unlocked when the last step is done; its rewards are the quest's (MemoryCatalogue §4). TODO(Crown): content. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TObjectPtr<UMemoryData> EndMemory = nullptr;

	FName GetQuestId() const;

	bool IsVisible() const { return Kind != EQuestKind::Hidden; }

	FText GetDisplayTitle() const;

	FText GetGoalAfter(int32 StepsDone) const;

	bool StartsFrom(const UMemoryData *Memory, EMemoryDepth Depth) const;

	static TArray<UHiddenQuestData *> GatherAll();

	static bool IsCatalogueReady();

	FString GetQuestString() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintQuest() const;

#if WITH_EDITOR
	// D-171
	virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};

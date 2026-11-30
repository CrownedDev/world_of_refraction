// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Combat/Actions/ActionStructs.h"
#include "Inventory/ItemEffectType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "ItemExecutor.generated.h"

class UCharacterDataComponent;
class UCharacterData;
class USkillEffectManager;

/**
 * FItemUseResult
 * Detailed result of using an item
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FItemUseResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	FString ErrorMessage;

	// Primary effect results
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 DamageDealt = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 HealingDone = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 EnergyRestored = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 SelfDamageTaken = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 BuffsApplied = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 DebuffsRemoved = 0;

	// Secondary effect results (S-tier)
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	bool bAppliedSecondaryEffect = false;

	// Character-specific bonuses
	UPROPERTY(BlueprintReadOnly, Category = "Result|Bonuses")
	int32 BrokenDarknessEnergyGained = 0;

	// Gamble results (Amethyst)
	UPROPERTY(BlueprintReadOnly, Category = "Result|Gamble")
	bool bWasGamble = false;

	UPROPERTY(BlueprintReadOnly, Category = "Result|Gamble")
	bool bGambleWon = false;

	UPROPERTY(BlueprintReadOnly, Category = "Result|Gamble")
	FString GambleOutcome;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnItemUsed, AActor *, User, FCrystalId, ItemId, const FItemUseResult &, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnGambleResult, AActor *, User, bool, bWon, const FString &, Outcome);

/**
 * UItemExecutor
 *
 * Handles all item execution logic including:
 * - All 10 crystal types with tier scaling
 * - Generic character resistance bonuses
 * - Broken Darkness energy bonuses
 * - Citrine self-damage
 * - S-tier secondary effects (burn DOT)
 * - Amethyst gambling
 * - Iolite tiered cleansing
 *
 * Usage:
 *   UItemExecutor* ItemExec = GetGameInstance()->GetSubsystem<UItemExecutor>();
 *   FItemUseResult Result = ItemExec->UseItem(User, Item, Target);
 */
UCLASS()
class WORLD_OF_REFRACTION_API UItemExecutor : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	/**
	 * Use an item on target(s)
	 * Handles all crystal types, bonuses, and special mechanics
	 */
	UFUNCTION(BlueprintCallable, Category = "Item Executor")
	FItemUseResult UseItem(AActor *User, FCrystalId Id, AActor *Target);

	/**
	 * Use an item on multiple targets (AOE items)
	 */
	UFUNCTION(BlueprintCallable, Category = "Item Executor")
	FItemUseResult UseItemMultiTarget(AActor *User, FCrystalId Id, const TArray<AActor *> &Targets);

	UPROPERTY(BlueprintAssignable, Category = "Item Executor|Events")
	FOnItemUsed OnItemUsed;

	UPROPERTY(BlueprintAssignable, Category = "Item Executor|Events")
	FOnGambleResult OnGambleResult;

private:

	void ExecuteDamageEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteDefyDeathEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteHealingStoneEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);
	void ExecuteHealthPotionEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	// D-282
	void ExecuteSecondWindEffect(AActor *User, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteEnergyRestoreEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ApplyStoneBuffEffect(AActor *User, AActor *Target, FCrystalId Id,
							   ESkillEffectType BuffType, ESkillEffectType DebuffType,
							   const FString &DisplaySuffix, FItemUseResult &OutResult);

	void ExecuteBonusTurnEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteResistanceBuffEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteDefenseBuffEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteCritBuffEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteSilenceEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteGambleEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteCleanseEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ExecuteStatusClearEffect(AActor *User, AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	void ApplyBrokenDarknessBonus(AActor *Target, FCrystalId Id, FItemUseResult &OutResult);

	UCharacterDataComponent *GetCharacterDataComponent(AActor *Actor) const;
	USkillEffectManager *GetSkillEffectManager() const;
	bool IsBrokenDarknessCharacter(AActor *Actor) const;

	bool IsAlly(AActor *User, AActor *Target) const;
};


#pragma once

#include "CoreMinimal.h"
#include "Field/FieldSkillTypes.h"
#include "Save/WoRSaveTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FieldSkillUnlockSubsystem.generated.h"

class USpellData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFieldSkillUnlocked, EFieldMovementType, Type, ESpellElement, Element);

UCLASS()
class WORLD_OF_REFRACTION_API UFieldSkillUnlockSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	bool RecordSpellTier(const USpellData *Spell, EItemTier Tier);

	int32 RecordFromPool();

	/** The best rank reached for Aura in Element (0 = never). */
	UFUNCTION(BlueprintPure, Category = "Field")
	int32 GetBestRank(EFieldAura Aura, ESpellElement Element) const;

	UFUNCTION(BlueprintPure, Category = "Field")
	bool IsUnlocked(EFieldMovementType Type, ESpellElement Element) const;

	/** Every type a source of Element may use, the dash first. */
	UFUNCTION(BlueprintPure, Category = "Field")
	TArray<EFieldMovementType> GetUnlockedTypes(ESpellElement Element) const;

	bool UnlockForDebug(EFieldMovementType Type, ESpellElement Element);

	// D-059
	FSavedFieldUnlocks Capture() const;
	void Restore(const FSavedFieldUnlocks &Saved);

	FString GetUnlocksString() const;

	UPROPERTY(BlueprintAssignable, Category = "Field")
	FOnFieldSkillUnlocked OnFieldSkillUnlocked;

private:
	UFUNCTION()
	void HandlePoolSkillsChanged(FName CharacterKey);

	bool RaiseRank(EFieldAura Aura, ESpellElement Element, int32 Rank);

	void BroadcastPendingUnlocks();

	static uint16 MakeKey(EFieldAura Aura, ESpellElement Element);

	TMap<uint16, int32> BestRanks;

	TArray<TPair<EFieldMovementType, ESpellElement>> PendingUnlocks;
};

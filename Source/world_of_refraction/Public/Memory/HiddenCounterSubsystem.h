
#pragma once

#include "CoreMinimal.h"
#include "Save/WoRSaveTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HiddenCounterSubsystem.generated.h"

class UCharacterData;

namespace HiddenCounters
{
	// D-084
	inline constexpr const TCHAR *PARRIES = TEXT("Parries");
	inline constexpr const TCHAR *KILLS = TEXT("Kills");
}

UCLASS()
class WORLD_OF_REFRACTION_API UHiddenCounterSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	void Add(FName Counter, const UCharacterData *Character, int32 Amount = 1);

	int32 Get(FName Counter, const UCharacterData *Character) const;

	// D-059
	FSavedCounters Capture() const;
	void Restore(const FSavedCounters &Saved);

	FString GetCountersString() const;

	static FName KeyFor(const UCharacterData *Character);

private:
	TMap<FName, TMap<FName, int32>> Counts;
};

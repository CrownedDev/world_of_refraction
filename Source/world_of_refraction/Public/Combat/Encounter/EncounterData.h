
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "EncounterData.generated.h"

class UCharacterData;
class UCharacterFormData;

namespace EncounterConstants
{
	constexpr int32 ENCOUNTER_MAX_ENEMIES = 3;
}

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UEncounterData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The enemy team, in battle-line order. Empty entries are skipped; past three are ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	TArray<TObjectPtr<UCharacterData>> Enemies;

	/** An authored character fought as a mini-boss. (D-091) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	TObjectPtr<UCharacterFormData> MiniBossForm;

	/** S-141: with a Mini-boss team rank, only this member fights as the mini-boss; its teammates are Normal (no form, so nothing
	 *  joins the Forms screen). Empty: the whole team takes the rank. A MiniBossForm's character still fights as a mini-boss too.
	 *  shortcut: when several teams are caught, BuildCaughtRoster fields each team's strongest member, which may not be this one;
	 *  make it prefer this member if a caught Mini-boss team ever fields without it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	TObjectPtr<UCharacterData> MiniBossMember;

	/** The team that takes the field: the authored enemies, empty entries skipped, at most three. */
	UFUNCTION(BlueprintPure, Category = "Encounter")
	TArray<UCharacterData *> GetEnemyRoster() const;

	static TArray<UCharacterData *> BuildOpposingRoster(const UEncounterData *Encounter, UCharacterData *Fallback);

	static TArray<UCharacterData *> BuildCaughtRoster(const TArray<TArray<UCharacterData *>> &CaughtTeams);

	static TArray<UCharacterData *> BuildCaughtRoster(const TArray<TArray<UCharacterData *>> &CaughtTeams, TArray<int32> &OutTeamIndices);

	// Q-224c
	static EEncounterRank GetMemberRank(const UEncounterData *Encounter, EEncounterRank TeamRank, const UCharacterData *Member);

	static EEncounterRank GetFightRank(const UEncounterData *Encounter, EEncounterRank PlacedRank, const TArray<UCharacterData *> &Fielded);

	FString GetEncounterString() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintEncounter() const;
};

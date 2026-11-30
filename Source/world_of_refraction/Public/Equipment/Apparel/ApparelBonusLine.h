// D-208, ER-24c

#pragma once

#include "CoreMinimal.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Character/EWorldPillar.h"
#include "ApparelBonusLine.generated.h"

struct FEquipmentStatBonus;
struct FRandomStream;

UENUM(BlueprintType)
enum class EApparelBonusKind : uint8
{
	None,
	SubStat,
	Pillar
};

/** The one rolled line on an apparel piece (saved with the piece, FSavedGearDetail::ApparelBonusLine). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FApparelBonusLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Apparel")
	EApparelBonusKind Kind = EApparelBonusKind::None;

	/** Kind SubStat: which one. */
	UPROPERTY(BlueprintReadOnly, Category = "Apparel")
	ESubStat SubStat = ESubStat::None;

	/** Kind Pillar: which one. */
	UPROPERTY(BlueprintReadOnly, Category = "Apparel")
	EWorldPillar Pillar = EWorldPillar::Mind;

	/** A sub-stat's points, or the pillar's percent. */
	UPROPERTY(BlueprintReadOnly, Category = "Apparel")
	float Value = 0.0f;

	bool IsSet() const { return Kind != EApparelBonusKind::None; }
	bool operator==(const FApparelBonusLine &Other) const
	{
		return Kind == Other.Kind && SubStat == Other.SubStat && Pillar == Other.Pillar && FMath::IsNearlyEqual(Value, Other.Value);
	}
};

namespace ApparelBonusLine
{
	// D-208
	constexpr float PILLAR_LINE_PERCENT = 5.0f;
	// D-208
	// TODO: tune with the stat pass.
	constexpr float SUB_STAT_LINE_POINTS = 2.0f;

	WORLD_OF_REFRACTION_API const TArray<ESubStat> &GetRollableSubStats();

	WORLD_OF_REFRACTION_API FApparelBonusLine Roll(FRandomStream &Stream);

	WORLD_OF_REFRACTION_API FApparelBonusLine RollFor(const FGuid &PersistentID);

	WORLD_OF_REFRACTION_API void AddTo(const FApparelBonusLine &Line, FEquipmentStatBonus &Lines);

	WORLD_OF_REFRACTION_API FText GetText(const FApparelBonusLine &Line);
}

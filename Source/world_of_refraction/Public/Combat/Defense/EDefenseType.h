
#pragma once

#include "CoreMinimal.h"
#include "EDefenseType.generated.h"

/**
 * Type of defense action chosen by defender
 */
UENUM(BlueprintType)
enum class EDefenseType : uint8
{
	None UMETA(DisplayName = "None"),
	/** Guard (D-084, B-168): a block on normal timing, a parry on Perfect timing. */
	Block UMETA(DisplayName = "Guard"),
	/** Legacy: a Parry press is a Guard press (GuardRules::Normalize). */
	Parry UMETA(DisplayName = "Parry (legacy: Guard)"),
	Dodge UMETA(DisplayName = "Dodge")
};

/** S-118 (Crown): what one impact came to for its defender; every attempt is shown and counted. */
UENUM(BlueprintType)
enum class EDefenseAttemptResult : uint8
{
	NoDefence UMETA(DisplayName = "No defence"),
	PerfectGuard UMETA(DisplayName = "Perfect Guard"),
	Guard UMETA(DisplayName = "Guard"),
	Dodge UMETA(DisplayName = "Dodge"),
	/** A press before the impact's window; it is used up and counts for no impact. */
	TooEarly UMETA(DisplayName = "Too early"),
	/** A press up to DEFENSE_TOO_LATE_SECONDS after an undefended impact; the hit still landed. */
	TooLate UMETA(DisplayName = "Too late")
};

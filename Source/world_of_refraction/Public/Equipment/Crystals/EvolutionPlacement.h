// D-147, Q-357b, D-141

#pragma once

#include "CoreMinimal.h"
#include "Combat/Actions/EActionType.h"
#include "Equipment/Crystals/FEvolutionAttachment.h"
#include "Infusion/EInfusionSourceOption.h"
#include "EvolutionPlacement.generated.h"

struct FRuntimeAttachedItem;

/** Where an evolution is attached (D-147). */
UENUM(BlueprintType)
enum class EEvolutionPlace : uint8
{
	Character,
	Weapon,
	Adapter,
	/** An apparel piece's socket (D-164). Gear: only passives, only on an L2 action. (Q-357d) */
	Apparel
};

/** One evolution and the place it is attached to. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FAttachedEvolution
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvolutionAttachment Attachment;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvolutionPlace Place = EEvolutionPlace::Character;
};

namespace WoREvolutionPlacement
{
	// D-147, Q-357b
	constexpr int32 GEAR_PASSIVES_CHARGE_LEVEL = 2;

	WORLD_OF_REFRACTION_API bool GivesPassives(EEvolutionPlace Place, int32 ChargeLevel);

	// D-147
	WORLD_OF_REFRACTION_API bool GivesStats(EEvolutionPlace Place);

	WORLD_OF_REFRACTION_API bool AppendFrom(const FRuntimeAttachedItem &Item, EEvolutionPlace Place, TArray<FAttachedEvolution> &Out);

	WORLD_OF_REFRACTION_API bool AppendCharacterSlot(const FEvolutionAttachment &Attachment, TArray<FAttachedEvolution> &Out);

	WORLD_OF_REFRACTION_API TArray<FAttachedEvolution> FilterPassives(const TArray<FAttachedEvolution> &Attached, int32 ChargeLevel);

	// Q-357b, Q-357d
	WORLD_OF_REFRACTION_API bool PowersAction(EEvolutionPlace Place, EActionType ActionType, EInfusionSourceOption Source);

	WORLD_OF_REFRACTION_API TArray<FAttachedEvolution> FilterForAction(const TArray<FAttachedEvolution> &Attached, EActionType ActionType,
																	   EInfusionSourceOption Source, int32 ChargeLevel);

	WORLD_OF_REFRACTION_API const TCHAR *GetPlaceName(EEvolutionPlace Place);
}

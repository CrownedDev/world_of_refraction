// D-013, D-093, Q-115

#pragma once

#include "CoreMinimal.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Crystals/FEvolutionAttachment.h"
#include "Skills/Definitions/ESpellElement.h"
#include "CarriedGearState.generated.h"

/** One weapon or ring's attachment as the fight left it (empty when destroyed). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FCarriedAttachment
{
	GENERATED_BODY()

	/** The weapon or ring asset the attachment sits on (ULoadoutComponent::FindAttachedItemByHolder). */
	UPROPERTY()
	TObjectPtr<UObject> Holder = nullptr;

	/** The owned item the attachment sits on. (D-111) */
	UPROPERTY()
	FGuid GearID;

	UPROPERTY()
	FRuntimeAttachedItem Attached;

	/** The item's stone socket, carried the same way (empty: none). (D-141) */
	UPROPERTY()
	FRuntimeAttachedItem StoneSocket;
};

USTRUCT()
struct WORLD_OF_REFRACTION_API FCarriedGearState
{
	GENERATED_BODY()

	/** False = nothing carried yet: the member starts from its authored gear. */
	UPROPERTY()
	bool bCarried = false;

	UPROPERTY()
	TArray<FCarriedAttachment> Attachments;

	/** The standalone primary-slot evolution (Broken Darkness), when the loadout has one. */
	UPROPERTY()
	bool bHasPrimaryEvolution = false;

	UPROPERTY()
	FEvolutionAttachment PrimaryEvolution;
};

/** A born Broken Darkness member's absorption pool as the fight left it. EP above max re-enters overload at once; strain and a non-born caster's transformation start fresh. (Q-115) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FCarriedAbsorptionState
{
	GENERATED_BODY()

	/** False = nothing carried: the pool starts on base Darkness. */
	UPROPERTY()
	bool bCarried = false;

	UPROPERTY()
	TArray<ESpellElement> AbsorbedElements;

	UPROPERTY()
	ESpellElement AlignmentElement = ESpellElement::Generic;

	UPROPERTY()
	int32 AbsorptionStacks = 0;

	UPROPERTY()
	int32 ConsecutiveAbsorptions = 0;

	/** EP above MaxEP (overload). The EP carry itself stops at MaxEP; this is the rest. */
	UPROPERTY()
	int32 OverloadEP = 0;
};

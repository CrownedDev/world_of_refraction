// D-004
// TODO(co-op): bPlayerDriven means "the LOCAL player"; remote players need an owner id.

#pragma once

#include "CoreMinimal.h"
#include "Character/CharacterDataComponent.h"
#include "GameFramework/Pawn.h"

namespace CombatControl
{
	inline bool IsPlayerDriven(const APawn *Pawn)
	{
		if (!Pawn)
		{
			return false;
		}
		if (Pawn->IsPlayerControlled())
		{
			return true;
		}
		const UCharacterDataComponent *CharComp = Pawn->FindComponentByClass<UCharacterDataComponent>();
		return CharComp && CharComp->bPlayerDriven;
	}

	inline bool IsPlayerDriven(const AActor *Actor)
	{
		return IsPlayerDriven(Cast<APawn>(Actor));
	}

	inline EAIDifficulty GetAISeatDifficulty(const AActor *Actor)
	{
		const UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		return CharComp ? CharComp->AISeatDifficulty : EAIDifficulty::Medium;
	}

	inline void SetAISeatDifficulty(AActor *Actor, EAIDifficulty Difficulty)
	{
		if (UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr)
		{
			CharComp->AISeatDifficulty = Difficulty;
		}
	}

	inline void SetPlayerDriven(AActor *Actor, bool bPlayerDriven)
	{
		if (UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr)
		{
			CharComp->bPlayerDriven = bPlayerDriven;
		}
	}
}

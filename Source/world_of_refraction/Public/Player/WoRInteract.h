
#pragma once

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"

namespace WoRInteract
{
	constexpr float HINT_DURATION = 1e9f;

	inline int32 HintKey(const UObject &Owner)
	{
		return static_cast<int32>(Owner.GetUniqueID());
	}

	inline void ShowHint(const UObject &Owner, const FColor &Color, const FString &Hint)
	{
		if (!GEngine)
		{
			return;
		}
		if (Hint.IsEmpty())
		{
			GEngine->RemoveOnScreenDebugMessage(HintKey(Owner));
			return;
		}
		GEngine->AddOnScreenDebugMessage(HintKey(Owner), HINT_DURATION, Color, Hint);
	}

	inline void HideHint(const UObject &Owner)
	{
		if (GEngine)
		{
			GEngine->RemoveOnScreenDebugMessage(HintKey(Owner));
		}
	}

	template <class TActor>
	TActor *FindNearestOverlapping(APawn *Pawn)
	{
		if (!Pawn)
		{
			return nullptr;
		}
		TArray<AActor *> Overlapping;
		Pawn->GetOverlappingActors(Overlapping, TActor::StaticClass());

		TActor *Nearest = nullptr;
		double NearestDistSquared = TNumericLimits<double>::Max();
		const FVector PawnLocation = Pawn->GetActorLocation();
		for (AActor *Actor : Overlapping)
		{
			const double DistSquared = FVector::DistSquared(PawnLocation, Actor->GetActorLocation());
			if (DistSquared < NearestDistSquared)
			{
				NearestDistSquared = DistSquared;
				Nearest = Cast<TActor>(Actor);
			}
		}
		return Nearest;
	}
}

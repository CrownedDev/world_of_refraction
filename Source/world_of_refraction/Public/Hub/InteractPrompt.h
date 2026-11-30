// D-181, D-062

#pragma once

#include "CoreMinimal.h"

enum class EInteractVerb : uint8
{
	None,
	Talk,
	Enter,
	Return,
	Invite,
	Dismiss,
	Open,
	Read,
	Challenge,
	PickUp,
	Rest
};

struct FInteractPrompt
{
	EInteractVerb Verb = EInteractVerb::None;
	FText What;

	FInteractPrompt() = default;
	FInteractPrompt(EInteractVerb InVerb, const FText &InWhat = FText::GetEmpty()) : Verb(InVerb), What(InWhat) {}

	bool IsEmpty() const { return Verb == EInteractVerb::None; }
};

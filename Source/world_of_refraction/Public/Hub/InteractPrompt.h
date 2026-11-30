// InteractPrompt.h
// B-443 (D-181, UIScreens #14): what the floating interact prompt says about the thing the player faces:
// a verb and what it is ("Talk" + "Blacksmith"; "Rest"; "Open" + "Chest"). Each interactable answers for itself;
// the verbs' words are one name table (WoRGameNames::GetInteractVerbName, D-062).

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

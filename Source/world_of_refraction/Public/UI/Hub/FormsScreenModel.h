// D-184, D-181, Q-444

#pragma once

#include "CoreMinimal.h"

class UCharacterFormData;
class UCharacterFormSubsystem;
class UWorld;
enum class EPlayerBaseForm : uint8;

struct FFormsScreenPiece
{
	FText Name;
	bool bKnown = false;
	bool bOwned = false;
	bool bWorn = false;
};

struct FFormsScreenRow
{
	UCharacterFormData *Form = nullptr;
	// D-234
	bool bBaseBody = false;
	EPlayerBaseForm BaseBody = EPlayerBaseForm(0);
	FText Name;
	FText Line;
	float Progress = 0.0f;
	bool bUnlocked = false;
	bool bWorn = false;
	bool bMet = true;
	FText Status;
	TArray<FFormsScreenPiece> Pieces;
};

struct FFormsScreenPage
{
	FText Title;
	FText WearingLine;
	TArray<FFormsScreenRow> Rows;
};

namespace WoRFormsScreen
{
	WORLD_OF_REFRACTION_API FFormsScreenPage BuildPage(const UCharacterFormSubsystem &Forms, const FText &CharacterName,
													   const UCharacterFormData *Worn, EPlayerBaseForm Body,
													   TFunctionRef<bool(const UObject *)> Owns, TFunctionRef<bool(const UObject *)> Wears);

	WORLD_OF_REFRACTION_API FFormsScreenPage BuildPage(const UCharacterFormSubsystem &Forms, const FText &CharacterName,
													   TFunctionRef<bool(const UObject *)> Owns, TFunctionRef<bool(const UObject *)> Wears);

	// D-238
	WORLD_OF_REFRACTION_API FFormsScreenPage BuildPage(UWorld *World, int32 MemberIndex = 0);

	WORLD_OF_REFRACTION_API int32 GetMemberCount(UWorld *World);

	WORLD_OF_REFRACTION_API FText Wear(UWorld *World, const FFormsScreenRow &Row, int32 MemberIndex = 0);

	WORLD_OF_REFRACTION_API FText SwitchBaseBody(UWorld *World, int32 MemberIndex = 0);

	WORLD_OF_REFRACTION_API FString GetFormsScreenString(UWorld *World);
}

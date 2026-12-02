// Q-229

#pragma once

#include "CoreMinimal.h"
#include "Combat/Actions/ActionStructs.h"
#include "CombatPickRequest.generated.h"

class AActor;
class USpellData;
class USkillDataBase;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FCombatPickRequest
{
	GENERATED_BODY()

	/** The character the pick is for (the server checks it has the turn and the sender controls it). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick")
	TObjectPtr<AActor> Actor = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick")
	EActionType ActionType = EActionType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick")
	TObjectPtr<USpellData> SpellData = nullptr;

	/** Attacks and abilities (the merged pointer, FAction::SkillData). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick")
	TObjectPtr<USkillDataBase> SkillData = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick")
	FCrystalId ItemData;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick")
	ESpellSource SpellSource = ESpellSource::Innate;

	/** D-301: the Broken Darkness pool tab it was picked from (FAction::BDCastPool). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick")
	ESpellElement BDCastPool = ESpellElement::None;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick")
	TArray<TObjectPtr<AActor>> Targets;

	/** The infusion commit: the source and level the menu stamped (level 0 = none). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick|Infusion")
	EInfusionSourceOption InfusionSource = EInfusionSourceOption::None;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick|Infusion")
	int32 InfusionLevel = 0;

	/** The pick is an Ice infusion from InfusionSource (FAction::bIceInfusion). (D-271) */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Pick|Infusion")
	bool bIceInfusion = false;

	static FCombatPickRequest FromAction(AActor *InActor, const FAction &Action);

	FAction ToAction() const;

	bool HasValidEnums() const;

	FString GetDebugString() const;
};

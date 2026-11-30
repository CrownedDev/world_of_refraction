
#pragma once

#include "CoreMinimal.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Effects/ESkillEffectTiming.h"

enum class EBreakSize : uint8
{
	Gate,
	Percent,
	ShareOfMaxHP,
	ShareOfMaxEP,
	OneShotShareOfMaxHP
};

struct FBreakRow
{
	ESkillEffectType Trigger;
	ESkillEffectType Applied;
	EBreakSize SizeKind;
	float Size;
	ESkillEffectTiming Timing;
	bool bDelayFirstExecution;
	ESkillEffectType AlsoApplied;
	// D-090
	float DamageShareOfMaxHP = 0.0f;
	// Q-170e
	int32 ActionsLostNow = 0;
	// Q-170e
	int32 ActionsLostNextTurn = 0;
};

namespace BreakTable
{
	constexpr float BREAK_GATE_VALUE = 1.0f;

	constexpr float BREAK_DOT_FALLBACK_DAMAGE = 30.0f;

	WORLD_OF_REFRACTION_API const TArray<FBreakRow> &Rows();

	// Q-170e
	WORLD_OF_REFRACTION_API const FBreakRow *For(ESkillEffectType Trigger);

	WORLD_OF_REFRACTION_API FString GetBreakTableString();
}

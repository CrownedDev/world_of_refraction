// D-162

#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatNotify.h"
#include "Combat/Camera/CombatCameraTypes.h"

class UAnimMontage;
class USkillDataBase;

namespace NotifyValidation
{
	// D-162
	constexpr float MIN_DEFENSE_READ_SECONDS = FCombatCameraRules::MinDefenseReadSeconds;

	struct FNotifyMark
	{
		ECombatNotifyFamily Family = ECombatNotifyFamily::Impact;
		int32 Index = 0;
		float Seconds = 0.0f;
		float TelegraphLeadSeconds = 0.0f;
	};

	struct FSkillArrays
	{
		int32 HitCount = 1;
		int32 CastCount = 0;
		int32 VFXCount = 0;
		bool bHitsMayComeFromCasts = false;
	};

	WORLD_OF_REFRACTION_API TArray<FNotifyMark> ReadMarks(const UAnimMontage *Montage, float PlayRate, float OffsetSeconds);

	WORLD_OF_REFRACTION_API TArray<FNotifyMark> ReadSkillMarks(const USkillDataBase &Skill);

	WORLD_OF_REFRACTION_API TArray<FString> CheckMarks(const TArray<FNotifyMark> &Marks, const FSkillArrays &Arrays);

	// TODO: one timeline at BaseAnimSpeed - the runner also multiplies spell speed and action mods, and a deferred ritual plays as its own arm turn at 1.0, so the seconds are approximate for ritual spells (index checks exact).
	WORLD_OF_REFRACTION_API bool FirstDefendableSeconds(const TArray<FNotifyMark> &Marks, float &OutSeconds);

	WORLD_OF_REFRACTION_API bool CinematicWindowFits(float WindowEndSeconds, float FirstDefendable);

	WORLD_OF_REFRACTION_API TArray<FString> CheckSkill(const USkillDataBase &Skill);

	WORLD_OF_REFRACTION_API TArray<FString> CheckSignatureSeconds(float SequenceSeconds, bool bBossSkill);

	WORLD_OF_REFRACTION_API TArray<FString> CheckSignatureSequence(const USkillDataBase &Skill, bool bBossSkill);

	WORLD_OF_REFRACTION_API FString GetValidationReportString();
}

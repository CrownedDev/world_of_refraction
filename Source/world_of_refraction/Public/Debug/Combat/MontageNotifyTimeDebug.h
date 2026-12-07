#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class UAnimMontage;
enum class ECombatNotifyFamily : uint8;

// S-97: read and move a montage's notify times from the console (unreal-mcp can't reach FAnimNotifyEvent times).
// wor.Anim.ListNotifies <montage path>; wor.Anim.SetNotifyTime <montage path> <index> <seconds>;
// wor.Anim.AddNotify <montage path> <Impact|Cast|VFX|SFX> <seconds>;
// wor.Anim.AddWarp <montage path> <start> <duration> [copy-from montage path] (all save the montage).
namespace WoRMontageNotifyTime
{
	/** One line per notify: index, class, name, time, duration (a notify state), a Combat Notify's telegraph lead. */
	WORLD_OF_REFRACTION_API FString GetNotifiesString(const UAnimMontage &Montage);

	/** Moves notify Index to Seconds (a notify state keeps its duration) and marks the montage dirty. Empty = done,
	 *  else why it was refused (no such notify, or a time outside 0..the montage length). The list re-sorts by time. */
	WORLD_OF_REFRACTION_API FString SetNotifyTime(UAnimMontage &Montage, int32 Index, float Seconds);

	/** S-101b: adds a Combat Notify of Family at Seconds, indexed after that family's existing notifies (Impact0, Impact1...),
	 *  and marks the montage dirty. Empty = done, else why it was refused (a time outside 0..the montage length, or before
	 *  one of the family's notifies: the index is its array position, so a family's notifies go in time order). */
	WORLD_OF_REFRACTION_API FString AddCombatNotify(UAnimMontage &Montage, ECombatNotifyFamily Family, float Seconds);

	/** S-101c: adds a motion warping window from Start for Duration and marks the montage dirty. Its settings are copied from
	 *  CopyFrom's warp window when given, else the game's own (skew warp to the WarpTarget ApproachWarp sets, the remaining
	 *  root motion subtracted). Empty = done, else why it was refused (outside the montage, a duration of 0 or less, a
	 *  window already there, or a CopyFrom without one). */
	WORLD_OF_REFRACTION_API FString AddWarpWindow(UAnimMontage &Montage, float Start, float Duration, const UAnimMontage *CopyFrom = nullptr);

	/** Saves the montage's package to disk; false for a transient montage or a failed save. */
	WORLD_OF_REFRACTION_API bool SaveMontage(UAnimMontage &Montage);
}

#endif

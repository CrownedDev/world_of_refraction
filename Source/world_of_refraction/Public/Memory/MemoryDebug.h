// MemoryDebug.h
// B-375 (MemoryCatalogue §6, HiddenQuests.md §3): why a memory did or did not fire. For any memory: who it is for
// (its scope and depths), each condition set with every condition marked met / not yet, for each player present (the
// host's part of the event and each co-op friend's, with the team's memories for PriorMemory, B-235e), and who would
// receive it now (Q-235d).
// Console: wor.Memory.Why <MemoryId> (out of a fight, the party now).

#pragma once

#include "CoreMinimal.h"
#include "Memory/MemoryConditions.h"

class UGameInstance;
class UMemoryData;

namespace MemoryDebug
{
	WORLD_OF_REFRACTION_API UMemoryData *FindMemory(FName MemoryId);

	WORLD_OF_REFRACTION_API FString GetScopeString(const UMemoryData &Memory);

	WORLD_OF_REFRACTION_API FString GetRoutesString(const UMemoryData &Memory, const FMemoryEvent &Event, const UMemoryJournalSubsystem *Journal,
													const TSet<FName> *KnownMemoryIds = nullptr);

	WORLD_OF_REFRACTION_API FString GetWhyString(const UGameInstance *GameInstance, const UMemoryData &Memory, const FMemoryEvent &Event);
}

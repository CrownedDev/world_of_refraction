// Q-235d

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

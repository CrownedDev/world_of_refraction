// D-129, D-064

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "WoRFightSubsystem.generated.h"

UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRFightSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	UGameInstance *GetGameInstance() const;
};

namespace WoRFight
{
	WORLD_OF_REFRACTION_API UWorld *FindWorld(const UObject *Context);

	WORLD_OF_REFRACTION_API UGameInstance *FindGameInstance(const UObject *Context);

	template <class TSubsystem>
	TSubsystem *Get(const UObject *Context)
	{
		if constexpr (TIsDerivedFrom<TSubsystem, UWorldSubsystem>::Value)
		{
			UWorld *World = FindWorld(Context);
			return World ? World->GetSubsystem<TSubsystem>() : nullptr;
		}
		else
		{
			UGameInstance *GameInstance = FindGameInstance(Context);
			return GameInstance ? GameInstance->GetSubsystem<TSubsystem>() : nullptr;
		}
	}

	WORLD_OF_REFRACTION_API FString GetFightSubsystemsString(const UWorld *World);
}

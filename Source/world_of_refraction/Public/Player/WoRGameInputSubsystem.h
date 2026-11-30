
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "WoRGameInputSubsystem.generated.h"

class UGameViewportClient;
struct FWorldContext;

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGameInputSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	bool RestoreGameInput(const FWorldContext &WorldContext);

	static void ApplyGameOnly(UGameViewportClient &Viewport);

private:
	void HandlePreLoadMap(const FWorldContext &WorldContext, const FString &MapName);
	void HandleSeamlessTravelStart(UWorld *World, const FString &MapName);
};

// D-064

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Math/RandomStream.h"
#include "BattleRandomSubsystem.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API UBattleRandomSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	int32 BeginBattle();

	void SeedStream(int32 NewSeed);

	int32 GetSeed() const { return Seed; }

	int32 GetDrawCount() const { return DrawCount; }

	static UBattleRandomSubsystem *Get(const UObject *WorldContext);

	static float FRand(const UObject *WorldContext);
	static float FRandRange(const UObject *WorldContext, float Min, float Max);
	static int32 RandRange(const UObject *WorldContext, int32 Min, int32 Max);
	static bool RandBool(const UObject *WorldContext);

private:
	FRandomStream Stream;
	int32 Seed = 0;
	int32 DrawCount = 0;
};

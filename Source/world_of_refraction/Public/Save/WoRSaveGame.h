// WoRSaveGame.h
// B-090: the one save slot per local player. Version-stamped through ULocalPlayerSaveGame;
// until the first public build a save below MIN_SUPPORTED_VERSION is wiped with a warning (D-060).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Save/WoRSaveTypes.h"
#include "WoRSaveGame.generated.h"

namespace WoRSaveVersion
{
	// D-138
	constexpr int32 LATEST = 45;  // D-141, D-145, D-138, D-150, D-154, D-155, D-160, D-170, Q-397, Q-098, D-175, Q-437, D-209, D-221, D-219, D-224, D-231, D-228, D-229, D-237, D-250, Q-250
	// D-060, D-138
	constexpr int32 MIN_SUPPORTED = LATEST;
}

UCLASS()
class WORLD_OF_REFRACTION_API UWoRSaveGame : public ULocalPlayerSaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FWoRSaveData Data;

	virtual int32 GetLatestDataVersion() const override { return WoRSaveVersion::LATEST; }
	virtual void HandlePostLoad() override;
	virtual void ResetToDefault() override;

	bool WasWiped() const { return bWiped; }
	int32 GetWipedFromVersion() const { return WipedFromVersion; }

private:
	UPROPERTY(Transient)
	bool bWiped = false;
	UPROPERTY(Transient)
	int32 WipedFromVersion = 0;
};

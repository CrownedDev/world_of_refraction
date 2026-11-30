// SaveSubsystem.h
// B-090: the save keystone. One slot per local player (UWoRSaveGame), loaded when the first
// local player joins (before any level's BeginPlay builds a party) and written:
//   - async at a fight's exit and a trial's exit (UTrialRunSubsystem),
//   - sync when the local player leaves (the game shutting down), before any subsystem deinitialises.
// What it saves (D-059, explicit structs): the party (members, formation, control; carried HP/EP,
// crystal wear and absorption only during a run), the trial run itself (B-208, Q-208: resumed
// when the save is loaded in the hub),
// the player's banked wallet (AWoRPlayerState; Gold is never banked) and the shared pool
// (UPoolSubsystem). The wallet also rides here across OpenLevel: the PlayerState banks it at
// EndPlay and takes it back at BeginPlay. Gold rides along too (B-178), in memory only: it is a
// run currency, never written to the slot, and cleared when a run starts and ends.
// B-398: the player's settings (FSavedSettings: the turn view; B-170e: End Turn button hidden), set in memory at once
// and written with the next save.
// Debug: wor.Save.Print, wor.Save.Now, wor.Save.Delete (SaveDebug.cpp).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/WoRSaveTypes.h"
#include "SaveSubsystem.generated.h"

class UWoRSaveGame;
class ULocalPlayer;
class UParty;
class UPartySessionSubsystem;
class UPoolSubsystem;
class UCurrencyComponent;
class UTrialRunSubsystem;
struct FActorsInitializedParams;
struct FPartyMember;
enum class ETurnViewStyle : uint8;
enum class EScreenShakeLevel : uint8;
enum class ETextSizeLevel : uint8;
enum class EPlayerBaseForm : uint8;

UCLASS()
class WORLD_OF_REFRACTION_API USaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static const TCHAR *SLOT_NAME;

	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	void LoadForPlayer(ULocalPlayer *LocalPlayer);

	bool SaveNow(UWorld *World, bool bAsync);

	// Q-234b
	bool AdoptCheckpoint(const FString &OldHostKey = FString(), const FString &NewHostKey = FString());

	bool AdoptCheckpointFrom(const FString &SlotName, const FString &OldHostKey = FString(), const FString &NewHostKey = FString());

	// Q-428
	static void RekeyRunForNewHost(FSavedRun &Run, const FString &OldHostKey, const FString &NewHostKey);

	bool IsPlayingHostCopy() const { return bPlayingHostCopy; }

	const FString &GetAdoptedSlotName() const { return AdoptedSlotName; }

	bool IsOwnSaveReturnWaiting() const { return OwnSaveReturnHandle.IsValid(); }

	// Q-234d
	void EndHandedOverRun();

	void CancelHandedOverRunEnd();

	// Q-234d
	bool ReturnToOwnSave();

	bool ReturnToOwnSaveFrom(const FString &SlotName);

	bool BuildOwnSaveFrom(const FString &SlotName, FWoRSaveData &OutData) const;

	// D-097
	static TMap<FName, EItemTier> MergeRunUpgradeMemory(const TMap<FName, EItemTier> &Own, const TMap<FName, EItemTier> &AtHandOver,
														const TMap<FName, EItemTier> &Played);

	void DeleteSave();

	void ResumeWrites() { bWritesStopped = false; }

	// D-229
	bool StartFreshGame(const FPartyMember &Leader, EPlayerBaseForm BaseForm, int32 Slot = INDEX_NONE);

	void BankWallet(const UCurrencyComponent *Wallet);

	void ApplyWalletTo(UCurrencyComponent *Wallet) const;

	void ClearRunGold(UWorld *World);

	int32 GetCarriedGold() const { return CarriedGold; }

	const FWoRSaveData &GetData() const;
	bool IsBoundToPlayer() const;

	bool HasSave() const;
	// D-060
	bool WasWiped() const;
	int32 GetWipedFromVersion() const;
	double GetPlaySeconds() const;

	FString GetAppliedTestSet() const;
	void SetAppliedTestSet(const FString &Fingerprint);

	// D-229

	static FString GetSlotName(int32 Index);
	int32 GetActiveSlot() const { return ActiveSlot; }
	bool HasSaveInSlot(int32 Index) const;
	// D-060
	bool ReadSlot(int32 Index, FWoRSaveData &OutData, double &OutPlaySeconds) const;
	bool WriteSlotData(int32 Index, const FWoRSaveData &Data);
	int32 FindFreeSlot(int32 MaxSlots) const;
	bool SwitchToSlot(int32 Index);
	void DeleteSlot(int32 Index);
	void StopWrites() { bWritesStopped = true; }

	// Q-600g
	ETurnViewStyle GetTurnViewStyle() const;
	static ETurnViewStyle ReadTurnViewStyle(const FSavedSettings &Settings);
	void SetTurnViewStyle(ETurnViewStyle Style);

	bool IsEndTurnButtonHidden() const;
	void SetEndTurnButtonHidden(bool bHidden);

	// D-207
	bool IsSwitchToSkillWeaponOn() const;
	void SetSwitchToSkillWeapon(bool bOn);
	// D-190
	EScreenShakeLevel GetScreenShakeLevel() const;
	void SetScreenShakeLevel(EScreenShakeLevel Level);

	// D-190, D-078
	bool IsFightCameraMovementOff() const;
	void SetFightCameraMovementOff(bool bOff);

	// D-262
	bool IsIntelKeyCycle() const;
	void SetIntelKeyCycle(bool bCycle);

	// D-264
	bool IsTurnOrderColumn() const;
	void SetTurnOrderColumn(bool bColumn);

	// D-264
	int32 GetTurnsShown() const;
	void SetTurnsShown(int32 Turns);

	// D-190
	bool IsHoldToConfirmOn() const;
	void SetHoldToConfirmOn(bool bOn);

	// D-190
	ETextSizeLevel GetTextSizeLevel() const;
	void SetTextSizeLevel(ETextSizeLevel Level);

	// D-190
	bool IsAIFinishesIdleTurnOn() const;
	void SetAIFinishesIdleTurnOn(bool bOn);

	// D-190
	bool IsElementLettersOn() const;
	void SetElementLettersOn(bool bOn);

	// Q-090
	static FSavedParty CaptureParty(const UParty *Party, bool bKeepVitals);
	static FSavedWallet CaptureWallet(const UCurrencyComponent *Wallet);
	static FSavedPool CapturePool(const UPoolSubsystem &Pool);

	static bool RestoreParty(const FSavedParty &Saved, UPartySessionSubsystem &PartySession);
	static void ApplyWallet(const FSavedWallet &Saved, UCurrencyComponent *Wallet);
	static int32 RestorePool(const FSavedPool &Saved, UPoolSubsystem &Pool);

	static FSavedRun CaptureRun(const UTrialRunSubsystem &TrialRun, int32 RunGold);
	static bool RestoreRun(const FSavedRun &Saved, UTrialRunSubsystem &TrialRun);
	static void RestoreSavedRunLayer(const FSavedRun &Saved, UPoolSubsystem &Pool);

	// Q-408
	bool WasClosedRunSettled() const { return bSettledClosedRun; }

private:
	void HandleLocalPlayerAdded(ULocalPlayer *LocalPlayer);
	void HandleLocalPlayerRemoved(ULocalPlayer *LocalPlayer);
	bool WriteSlot(bool bAsync);
	void CaptureInto(UWorld *World);
	void AddPlayTime();

	// Q-208
	void HandleWorldActorsInitialized(const FActorsInitializedParams &Params);
	void TryResumeRun(UWorld *World);
	// D-172, D-176, Q-408
	void SettleClosedRun(const FSavedRun &Run, UWorld *World);
	bool bSettledClosedRun = false;
	void DropRunVitals();

	void HandleOwnSaveReturnWorld(const FActorsInitializedParams &Params);

	FSavedRun PendingRun;
	FDelegateHandle WorldActorsInitializedHandle;
	FDelegateHandle OwnSaveReturnHandle;

	/** Always set: an unbound in-memory slot until a local player loads the real one. */
	UPROPERTY()
	TObjectPtr<UWoRSaveGame> SaveGame;

	FDelegateHandle LocalPlayerAddedHandle;
	FDelegateHandle LocalPlayerRemovedHandle;

	int32 CarriedGold = 0;

	bool bWritesStopped = false;
	double PlayClock = 0.0;

	// D-229
	int32 ActiveSlot = 0;
	void ResetGameInMemory(EPlayerBaseForm BaseForm);
	static int32 ReadLastSlot();
	static void WriteLastSlot(int32 Index);
	int32 GetSlotUserIndex() const;

	// Q-234b
	bool bPlayingHostCopy = false;

	FString AdoptedSlotName;

	TMap<FName, EItemTier> AdoptedUpgradeMemory;

	UWoRSaveGame *LoadOwnSaveGame(const FString &SlotName) const;
};

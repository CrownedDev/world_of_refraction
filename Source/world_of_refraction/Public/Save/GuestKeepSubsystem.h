// Q-561, D-046, D-103, D-237, D-219, D-224

#pragma once

#include "CoreMinimal.h"
#include "Character/PlayerPicks.h"
#include "Save/WoRSaveTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GuestKeepSubsystem.generated.h"

class UCurrencyComponent;

UCLASS()
class WORLD_OF_REFRACTION_API UGuestKeepSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	bool BeginJoin(int32 Slot, const FPlayerPicks &Picks, const UCurrencyComponent *Wallet);
	void NoteReportedWallet(const FSavedWallet &Reported, const UObject *Connection);
	void FoldCheckpoint(const FWoRSaveData &HostCopy, const UCurrencyComponent *Wallet);
	void FoldWallet(const UCurrencyComponent *Wallet, bool bLeaving);

	bool IsJoined() const { return JoinedSlot != INDEX_NONE; }
	int32 GetJoinedSlot() const { return JoinedSlot; }
	FString GetGuestKeepString() const;

	static bool CanFoldWallet(const FSavedWallet &Counted, const FSavedWallet &Now);
	static FSavedWallet AddWalletDelta(const FSavedWallet &Own, const FSavedWallet &Before, const FSavedWallet &Now);
	static const FSavedPartyMember *FindGuestMember(const FWoRSaveData &HostCopy, const FPlayerPicks &Picks);
	static bool FoldKeptLevels(FWoRSaveData &Own, const FSavedPartyMember &Member);
	static FName GetSavedMemberKey(const FSavedPartyMember &Member);
	// D-219, D-221, D-224
	static int32 FoldGearAndSkills(FWoRSaveData &Own, const FWoRSaveData &HostCopy, FName GuestKey, FName OwnKey);
	static FWoRSaveData MakeNewCharacterSave(const FPlayerPicks &Picks);

private:
	bool FoldIntoSlot(TFunctionRef<bool(FWoRSaveData &)> Fold);

	int32 JoinedSlot = INDEX_NONE;
	FPlayerPicks JoinedPicks;
	FSavedWallet CountedWallet;
	bool bHasCountedWallet = false;
	TWeakObjectPtr<const UObject> VisitConnection;
};

// GuestKeepSubsystem.h
// B-563 (Q-561, Crown 2026-11-17: a co-op guest keeps what it earns, as it would playing its own game). On the guest's
// machine: the character it joined a friend's game with (its own save slot and picks) and what goes back into that
// slot.
//   - Currencies: the run already pays every player's own wallet in full (D-046, D-103), and the guest's wallet starts
//     on the host from the guest's report (B-425). What it earned is the wallet now minus the wallet at connect, added
//     to the joined character's save (never another slot's balance copied in). Gold stays run-only (B-178).
//   - Kept run levels (D-237): the host settles them for every member at run end; its hub save reaches the guest as
//     the B-234 checkpoint copy. A settled copy (no run open) gives the guest's member's kept levels to its character.
//     A copy with a run open gives nothing but the wallet: leaving or the host quitting mid-run is a quit.
//   - Gear (D-219) and skills (D-224): B-564.
// A new character made to join gets a free slot of its own right away.
// Unproven without a second client: the hooks on a real client (checkpoint arrival, the slot writes). Debug:
// wor.Coop.PrintGuestKeep logs GetGuestKeepString.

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

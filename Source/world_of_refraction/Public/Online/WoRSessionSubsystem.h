// WoRSessionSubsystem.h
// B-233 part 1 (D-103, Q-233): host, find and join a co-op session through the online subsystem's session interface.
// The Null subsystem (LAN) until EOS is configured (DefaultEngine.ini [OnlineSubsystem]); the code is the same for
// EOS. Hosting opens the current hub level as a listen server; joining client-travels to the host.
// B-233b (Q-233b): invites from the platform's friends list (ReadFriends / InviteFriend; the Null subsystem has none, so
// LAN friends use Find); an accepted invite joins. The session stays open to joins (a hand-over's rejoin needs it); in a
// run the host seats a new friend only at a rest spot (URunStateComponent::AcceptJoin). EOS config is B-233c.
// Debug: wor.Session.Host / Find / Join <index> / Leave / Print (GetSessionString), wor.Session.Friends / Invite <index>.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "Interfaces/OnlineFriendsInterface.h"
#include "WoRSessionSubsystem.generated.h"

namespace WoRSession
{
	// D-150
	constexpr int32 MAX_PLAYERS = 3;

	WORLD_OF_REFRACTION_API FOnlineSessionSettings MakeHostSettings(bool bLAN);
}

DECLARE_MULTICAST_DELEGATE_OneParam(FOnWoRSessionResult, bool /*bSucceeded*/);

UCLASS()
class WORLD_OF_REFRACTION_API UWoRSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	bool HostSession();

	bool FindSessions();

	bool JoinFoundSession(int32 Index);

	void LeaveSession();

	int32 GetFoundSessionCount() const;

	int32 FindSessionIndexByOwner(const FString &OwnerId) const;

	FSimpleMulticastDelegate OnSessionsFound;

	FOnWoRSessionResult OnSessionCreated;

	FOnWoRSessionResult OnSessionJoined;

	FString GetSessionString() const;

	bool ReadFriends();
	TArray<FString> GetFriendNames() const;
	bool InviteFriend(int32 Index);
	bool IsHosting() const { return HostsSession(); }
	FSimpleMulticastDelegate OnFriendsRead;

private:
	IOnlineSessionPtr GetSessionInterface() const;
	bool IsLAN() const;

	void HandleCreateComplete(FName SessionName, bool bWasSuccessful);
	void HandleFindComplete(bool bWasSuccessful);
	void HandleJoinComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);

	bool JoinResult(const FOnlineSessionSearchResult &Result);
	void EnsureInviteBinding();
	void HandleInviteAccepted(const bool bWasSuccessful, const int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult &InviteResult);
	void HandleFriendsRead(int32 LocalUserNum, bool bWasSuccessful, const FString &ListName, const FString &ErrorStr);
	bool HostsSession() const;

	TSharedPtr<FOnlineSessionSearch> LastSearch;
	FDelegateHandle CreateHandle;
	FDelegateHandle FindHandle;
	FDelegateHandle JoinHandle;
	FDelegateHandle InviteAcceptedHandle;
	bool bHosting = false;
	TArray<TSharedRef<FOnlineFriend>> Friends;
};

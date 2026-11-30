// D-200, D-181

#pragma once

#include "CoreMinimal.h"

class UWorld;

struct FInviteFriendRow
{
	FText Name;
	FText Status;
	bool bInvited = false;
};

struct FInviteSeatRow
{
	FText Name;
	FText Who;
	bool bYours = false;
};

struct FInviteScreenPage
{
	FText Title;
	FText Subtitle;
	bool bHosting = false;
	TArray<FInviteFriendRow> Friends;
	FText FriendsNote;
	TArray<FInviteSeatRow> Seats;
	FText SessionAction;
};

namespace WoRInviteScreen
{
	WORLD_OF_REFRACTION_API FText GetSeatWho(bool bLeader, bool bAISeat, bool bHeld, const FString &ClaimantName, bool bHosting);

	WORLD_OF_REFRACTION_API FInviteScreenPage BuildPage(const TArray<FString> &FriendNames, const TSet<FString> &Invited, bool bHosting,
														TArray<FInviteSeatRow> Seats);

	WORLD_OF_REFRACTION_API FInviteScreenPage BuildPage(UWorld *World, const TSet<FString> &Invited);

	WORLD_OF_REFRACTION_API FText Invite(UWorld *World, int32 FriendIndex);

	WORLD_OF_REFRACTION_API FText ToggleHosting(UWorld *World);

	WORLD_OF_REFRACTION_API void ReadFriends(UWorld *World);

	WORLD_OF_REFRACTION_API FString GetInviteScreenString(UWorld *World);
}

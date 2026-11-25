// PoolInfusionLooks.cpp
// B-626c (Q-626c): the owned infusion looks and each character's picks, UPoolSubsystem's cosmetics half, kept out of
// PoolSubsystem.cpp. Owned by the party, picked per character per look key; no pick shows the default look.

#include "Pool/PoolSubsystem.h"
#include "Infusion/InfusionLookData.h"
#include "WoRLog.h"

bool UPoolSubsystem::GiveInfusionLook(const UInfusionLookData *Look)
{
	if (!Look || OwnsInfusionLook(Look))
	{
		return false;
	}
	OwnedInfusionLooks.Add(FSoftObjectPath(Look));
	UE_LOG(LogWoR, Log, TEXT("[Pool] Infusion look owned: %s (%s)"), *Look->GetName(), *Look->GetLookKey().ToString());
	OnInfusionLooksChanged.Broadcast(NAME_None);
	return true;
}

bool UPoolSubsystem::OwnsInfusionLook(const UInfusionLookData *Look) const
{
	return Look && OwnedInfusionLooks.Contains(FSoftObjectPath(Look));
}

TArray<const UInfusionLookData *> UPoolSubsystem::GetOwnedInfusionLooks(FName LookKey) const
{
	TArray<const UInfusionLookData *> Looks;
	for (const FSoftObjectPath &Path : OwnedInfusionLooks)
	{
		const UInfusionLookData *Look = Cast<UInfusionLookData>(Path.TryLoad());
		if (Look && Look->GetLookKey() == LookKey)
		{
			Looks.Add(Look);
		}
	}
	return Looks;
}

bool UPoolSubsystem::PickInfusionLook(FName CharacterKey, FName LookKey, const UInfusionLookData *Look)
{
	if (CharacterKey.IsNone() || (Look && (!OwnsInfusionLook(Look) || Look->GetLookKey() != LookKey)))
	{
		return false;
	}
	FPoolLookPicks &Mine = InfusionLookPicks.FindOrAdd(CharacterKey);
	if (Look)
	{
		Mine.Picks.Add(LookKey, FSoftObjectPath(Look));
	}
	else
	{
		Mine.Picks.Remove(LookKey);
	}
	UE_LOG(LogWoR, Log, TEXT("[Pool] %s wears %s for %s"), *CharacterKey.ToString(), Look ? *Look->GetName() : TEXT("the default"), *LookKey.ToString());
	OnInfusionLooksChanged.Broadcast(CharacterKey);
	return true;
}

const UInfusionLookData *UPoolSubsystem::GetPickedInfusionLook(FName CharacterKey, FName LookKey) const
{
	const FPoolLookPicks *Mine = InfusionLookPicks.Find(CharacterKey);
	const FSoftObjectPath *Path = Mine ? Mine->Picks.Find(LookKey) : nullptr;
	return Path ? Cast<UInfusionLookData>(Path->TryLoad()) : nullptr;
}

void UPoolSubsystem::RestoreInfusionLooks(const TArray<FSoftObjectPath> &Owned, const TMap<FName, FPoolLookPicks> &Picks)
{
	OwnedInfusionLooks = Owned;
	InfusionLookPicks = Picks;
}

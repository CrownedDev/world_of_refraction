// PoolInfusionLooks.cpp
// B-626c (Q-626c): the owned infusion looks and each character's picks, UPoolSubsystem's cosmetics half, kept out of
// PoolSubsystem.cpp. Owned by the party, picked per character per place (D-279) per look key; no pick shows the default look.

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

TMap<FName, FSoftObjectPath> *FPoolLookPicks::ForPlace(EInfusionLookKind Kind)
{
	return const_cast<TMap<FName, FSoftObjectPath> *>(static_cast<const FPoolLookPicks *>(this)->ForPlace(Kind));
}

const TMap<FName, FSoftObjectPath> *FPoolLookPicks::ForPlace(EInfusionLookKind Kind) const
{
	switch (Kind)
	{
	case EInfusionLookKind::Weapon:
		return &Weapon;
	case EInfusionLookKind::Ring:
		return &Hand;
	case EInfusionLookKind::Aura:
		return &Body;
	default:
		return nullptr;
	}
}

TArray<const UInfusionLookData *> UPoolSubsystem::GetOwnedInfusionLooks(EInfusionLookKind Place, FName LookKey) const
{
	TArray<const UInfusionLookData *> Looks;
	for (const FSoftObjectPath &Path : OwnedInfusionLooks)
	{
		const UInfusionLookData *Look = Cast<UInfusionLookData>(Path.TryLoad());
		if (Look && Look->GetLookKey() == LookKey && Look->CoversPlace(Place))
		{
			Looks.Add(Look);
		}
	}
	return Looks;
}

bool UPoolSubsystem::PickInfusionLook(FName CharacterKey, EInfusionLookKind Place, FName LookKey, const UInfusionLookData *Look)
{
	if (CharacterKey.IsNone() || Place == EInfusionLookKind::None ||
		(Look && (!OwnsInfusionLook(Look) || Look->GetLookKey() != LookKey || !Look->CoversPlace(Place))))
	{
		return false;
	}
	TMap<FName, FSoftObjectPath> &Mine = *InfusionLookPicks.FindOrAdd(CharacterKey).ForPlace(Place);
	if (Look)
	{
		Mine.Add(LookKey, FSoftObjectPath(Look));
	}
	else
	{
		Mine.Remove(LookKey);
	}
	UE_LOG(LogWoR, Log, TEXT("[Pool] %s wears %s for %s on the %s"), *CharacterKey.ToString(), Look ? *Look->GetName() : TEXT("the default"),
		   *LookKey.ToString(), *UEnum::GetDisplayValueAsText(Place).ToString());
	OnInfusionLooksChanged.Broadcast(CharacterKey);
	return true;
}

const UInfusionLookData *UPoolSubsystem::GetPickedInfusionLook(FName CharacterKey, EInfusionLookKind Place, FName LookKey) const
{
	const FPoolLookPicks *Mine = InfusionLookPicks.Find(CharacterKey);
	const TMap<FName, FSoftObjectPath> *InPlace = Mine ? Mine->ForPlace(Place) : nullptr;
	const FSoftObjectPath *Path = InPlace ? InPlace->Find(LookKey) : nullptr;
	return Path ? Cast<UInfusionLookData>(Path->TryLoad()) : nullptr;
}

void UPoolSubsystem::RestoreInfusionLooks(const TArray<FSoftObjectPath> &Owned, const TMap<FName, FPoolLookPicks> &Picks)
{
	OwnedInfusionLooks = Owned;
	InfusionLookPicks = Picks;
}

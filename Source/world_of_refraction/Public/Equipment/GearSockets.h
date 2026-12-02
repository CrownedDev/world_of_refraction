// D-141

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/EAttachedItemKind.h"

enum class EGearSocket : uint8
{
	None,
	Element,
	Stone,
};

namespace GearSockets
{
	// D-141
	inline EGearSocket SocketFor(EAttachedItemKind Kind)
	{
		switch (Kind)
		{
		case EAttachedItemKind::Crystal:
		case EAttachedItemKind::Evolution:
			return EGearSocket::Element;
		case EAttachedItemKind::AugmentStone:
			return EGearSocket::Stone;
		default:
			return EGearSocket::None;
		}
	}

	// D-231
	template <typename TGear>
	bool IsCrystalFixed(const TGear &Gear)
	{
		return Gear.bPrebuilt && !Gear.bCrystalRemovable && !Gear.AttachedItem.IsEmpty();
	}

	// D-231
	inline bool AcceptsCrystal(ECrystalType Accepted, ECrystalType Crystal)
	{
		return Accepted == ECrystalType::None || !CrystalTypeHelpers::IsGemType(Crystal) || Crystal == Accepted;
	}

	// Q-S68 (D-252): a stone used up in a fight, never put in a weapon's or adapter's socket (apparel takes no stones, ApparelRules::CanSocket)
	inline bool IsConsumeOnly(ECrystalType Type)
	{
		return Type == ECrystalType::HealingStone;
	}

	inline const TCHAR *GetSocketName(EGearSocket Socket)
	{
		switch (Socket)
		{
		case EGearSocket::Element:
			return TEXT("element");
		case EGearSocket::Stone:
			return TEXT("stone");
		default:
			return TEXT("none");
		}
	}
}

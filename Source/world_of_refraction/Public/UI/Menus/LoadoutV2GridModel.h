// D-248

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Inventory/ItemTier.h"
#include "UI/WoRIcon.h"

struct FLoadoutV2GridTile
{
	FWoRIcon Icon;
	int32 Count = 1;
	bool bWorn = false;
	bool bLocked = false;
	// D-250
	bool bFightItem = false;
	bool bHasTier = false;
	EItemTier Tier = EItemTier::F_Tier;
};

namespace WoRLoadoutV2Grid
{
	constexpr int32 COLUMNS = 5;
	// OBSOLETE (B-598c: one grid width now; delete after Crown's PIE pass): D-249's whole-width row.
	constexpr int32 COLUMNS_WIDE = 14;

	WORLD_OF_REFRACTION_API TArray<EWeaponType> GetTypesPresent(TConstArrayView<EWeaponType> Types);

	WORLD_OF_REFRACTION_API int32 Move(int32 Index, int32 Count, int32 Columns, int32 DeltaX, int32 DeltaY);

	// D-248
	WORLD_OF_REFRACTION_API FText GetTypeTierLine(const FText &TypeName, EItemTier Tier);

	struct FRowParts
	{
		bool bTypeIcon = false;
		bool bTierBadge = false;
		int32 SocketBadges = 0;
		bool bDetail = false;
		bool bTag = false;
	};

	struct FRowSizes
	{
		float RowWidth = 0.0f;
		float TypeIcon = 0.0f;
		float Badge = 0.0f;
		float Detail = 0.0f;
		float Tag = 0.0f;
		float MinName = 0.0f;
	};

	WORLD_OF_REFRACTION_API float GetRowNameRoom(const FRowParts &Parts, const FRowSizes &Sizes);

	// D-248

	WORLD_OF_REFRACTION_API FVector2D GetTilePosition(int32 Index, int32 Columns, float RowPitch, float Padding, float ScrollOffset);

	WORLD_OF_REFRACTION_API float ScrollToRow(float Offset, int32 Row, float RowPitch, float ViewHeight);

	struct FCardPlace
	{
		FVector2D Position = FVector2D::ZeroVector;
		bool bLeft = false;
		bool bUp = false;
	};

	WORLD_OF_REFRACTION_API FCardPlace PlaceCard(const FVector2D &TilePosition, float TileSize, const FVector2D &CardSize, const FVector2D &ViewSize, float Gap);

	WORLD_OF_REFRACTION_API FString GetGridString(const TArray<FLoadoutV2GridTile> &Tiles, int32 Columns, int32 Selected);
}

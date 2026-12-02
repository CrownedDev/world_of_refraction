// D-193, D-181

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Durability/GearRepair.h"
#include "Inventory/ItemTier.h"
#include "Shop/VendorServices.h"
#include "Skills/Definitions/ESpellElement.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/Menus/PauseMenuModel.h"
#include "UI/WoRIcon.h"

class AActor;
class UMerchantData;
class USkillDataBase;

enum class EVendorScreenTab : uint8
{
	Buy,
	Sell,
	Dismantle,
	ItemSlots,
	Repair,
	Curses,
	Merge,
	Upgrade,
	SkillUpgrade,
	// D-285
	Release,
	// S-31: the portal shop's buy, one piece at a time with a Yes / No ask, for the payer's inventory (no cart, no member)
	PortalBuy
};

struct FVendorScreenChange
{
	FText Label;
	FText Old;
	FText New;
	bool bBetter = true;
};

// S-31b: the portal shop's fixed chips (mockup): every weapon, every adapter, every item, every apparel
enum class EVendorStockGroup : uint8
{
	None,
	Weapon,
	Adapter,
	Item,
	Apparel
};

struct FVendorGridFilter
{
	EWoRIconKind Kind = EWoRIconKind::None;
	EWeaponType WeaponType = EWeaponType::Sword;
	EVendorStockGroup Group = EVendorStockGroup::None;

	bool IsAll() const { return Kind == EWoRIconKind::None && Group == EVendorStockGroup::None; }
	bool operator==(const FVendorGridFilter &Other) const
	{
		return Group == Other.Group && Kind == Other.Kind && (Kind != EWoRIconKind::WeaponType || WeaponType == Other.WeaponType);
	}
};

struct FVendorScreenRow
{
	WoRVendorServices::FVendorRow Row;
	FMerchantStockEntry Stock;
	FText Name;
	FText Tier;
	FText KindLine;
	ESpellElement Element = ESpellElement::None;
	FText Pay;
	FText PayMoney;
	TArray<FLoadoutScreenDetail> Details;
	FText Note;
	FWoRIcon Icon;
	bool bTierBadge = false;
	EItemTier TierValue = EItemTier::F_Tier;
	FWoRIcon EffectIcon;
	FText Refusal;
	FName Member;
	int32 Slots = 0;
	int32 SlotsMax = 0;
	GearRepair::FWornPiece Piece;
	FText State;
	bool bStateIsBad = false;
	FName CurseId;
	EItemTier UpgradeTo = EItemTier::F_Tier;
	TArray<FVendorScreenChange> Changes;
	TWeakObjectPtr<const USkillDataBase> Skill;
	// S-31b: this row's own rule line, in place of the page's (an item comes home; bought gear doesn't)
	FText Rule;
};

struct FVendorScreenPage
{
	TArray<FVendorScreenRow> Rows;
	FText EmptyNote;
	FText Intro;
	FText Rule;
	FText AllPay;
	FText AllRefusal;
};

struct FVendorCartLine
{
	FMerchantStockEntry Stock;
	FName For;
	FText ForName;
	FText Name;
};

struct FVendorCartSummary
{
	FText Total;
	FText After;
	FText Refusal;
};

namespace WoRVendorScreen
{
	// D-193
	WORLD_OF_REFRACTION_API TArray<EVendorScreenTab> GetTabs(EMerchantType Vendor);
	WORLD_OF_REFRACTION_API FText GetTabName(EVendorScreenTab Tab);

	WORLD_OF_REFRACTION_API bool IsBuilt(EVendorScreenTab Tab);

	WORLD_OF_REFRACTION_API bool GetService(EVendorScreenTab Tab, EVendorService &OutService);

	WORLD_OF_REFRACTION_API FText GetVendorLine(EMerchantType Vendor);

	WORLD_OF_REFRACTION_API FVendorScreenPage BuildPage(UWorld *World, EMerchantType Vendor, EVendorScreenTab Tab, FName Member);

	WORLD_OF_REFRACTION_API FVendorScreenPage BuildBuyPage(UWorld *World, const UMerchantData *Merchant, AActor *Payer, FName Member,
														   const TArray<FVendorCartLine> &Cart);

	/** S-31 (D-293.3): WoRPortalShop::GetRunStock as rows; Changes say what a buy does ("In the inventory" and the wallet, before and after). */
	WORLD_OF_REFRACTION_API FVendorScreenPage BuildPortalShopPage(UWorld *World, AActor *Payer);

	WORLD_OF_REFRACTION_API FText AddToCart(AActor *Payer, const FVendorScreenRow &Row, const FLoadoutScreenMember &Member, TArray<FVendorCartLine> &Cart);

	WORLD_OF_REFRACTION_API bool RemoveFromCart(const FVendorScreenRow &Row, FName Member, TArray<FVendorCartLine> &Cart);

	WORLD_OF_REFRACTION_API FVendorCartSummary BuildCartSummary(UWorld *World, AActor *Payer, const TArray<FVendorCartLine> &Cart);

	WORLD_OF_REFRACTION_API FText GetCartLineText(UWorld *World, const FVendorCartLine &Line);

	WORLD_OF_REFRACTION_API FText PurchaseCart(UWorld *World, AActor *Payer, TArray<FVendorCartLine> &Cart);

	WORLD_OF_REFRACTION_API FVendorScreenPage BuildItemSlotsPage(UWorld *World, AActor *Payer);

	WORLD_OF_REFRACTION_API FText GetItemSlotConfirmText(const FVendorScreenRow &Row);

	WORLD_OF_REFRACTION_API FText BuyItemSlot(UWorld *World, AActor *Payer, const FVendorScreenRow &Row);

	WORLD_OF_REFRACTION_API FVendorScreenPage BuildRepairPage(UWorld *World, AActor *Payer);

	WORLD_OF_REFRACTION_API FVendorScreenPage BuildCursesPage(UWorld *World, AActor *Payer);

	// Q-656
	WORLD_OF_REFRACTION_API int32 GetReleasePrice(EItemTier Tier);

	// D-285, D-024
	WORLD_OF_REFRACTION_API FVendorScreenPage BuildReleasePage(UWorld *World, AActor *Payer);

	WORLD_OF_REFRACTION_API FVendorScreenPage BuildMergePage(UWorld *World, FName Member, const TMap<ECrystalType, EItemTier> &Targets);

	WORLD_OF_REFRACTION_API EItemTier StepMergeTarget(EItemTier Current, int32 Delta);

	// Q-609, Q-616
	WORLD_OF_REFRACTION_API FVendorScreenPage BuildUpgradePage(UWorld *World, FName Member, const TMap<FGuid, EItemTier> &Targets);

	WORLD_OF_REFRACTION_API int32 GetUpgradeCost(EItemTier From, EItemTier To);

	WORLD_OF_REFRACTION_API EItemTier StepUpgradeTarget(EItemTier From, EItemTier Current, int32 Delta);

	// Q-616c
	WORLD_OF_REFRACTION_API FVendorScreenPage BuildSkillUpgradePage(UWorld *World, FName Member);

	WORLD_OF_REFRACTION_API FText GetConfirmText(EVendorScreenTab Tab, const FVendorScreenRow &Row);

	WORLD_OF_REFRACTION_API FText RunService(UWorld *World, AActor *Payer, FName Member, EVendorScreenTab Tab, const FVendorScreenRow &Row);

	WORLD_OF_REFRACTION_API FText GetDoneText(EVendorScreenTab Tab, const FVendorScreenRow &Row);

	WORLD_OF_REFRACTION_API FText GetRepairAllConfirmText(const FVendorScreenPage &Page);

	WORLD_OF_REFRACTION_API FText RepairAll(UWorld *World, AActor *Payer);

	WORLD_OF_REFRACTION_API const UMerchantData *FindMerchant(const UWorld *World, EMerchantType Vendor);

	WORLD_OF_REFRACTION_API int32 GetTakeCount(const FVendorScreenRow &Row, bool bWholeStack);

	// S-31b: the portal shop shows only the place's currency, with the diamond mark
	WORLD_OF_REFRACTION_API TArray<FPauseMenuChip> BuildChips(const UWorld *World, EMerchantType Vendor);

	WORLD_OF_REFRACTION_API FString GetVendorScreenString(UWorld *World, EMerchantType Vendor, AActor *Payer = nullptr);

	// Q-616b

	WORLD_OF_REFRACTION_API bool HasTileGrid(EVendorScreenTab Tab);

	WORLD_OF_REFRACTION_API TArray<FVendorGridFilter> GetGridFilters(const TArray<FVendorScreenRow> &Rows, EVendorScreenTab Tab);

	WORLD_OF_REFRACTION_API EVendorStockGroup GetStockGroup(const FVendorScreenRow &Row);

	WORLD_OF_REFRACTION_API bool PassesFilter(const FVendorScreenRow &Row, const FVendorGridFilter &Filter);

	WORLD_OF_REFRACTION_API FWoRIcon GetFilterIcon(const FVendorGridFilter &Filter);

	WORLD_OF_REFRACTION_API FText GetGridTitle(EVendorScreenTab Tab);

	WORLD_OF_REFRACTION_API FText GetGridCount(EMerchantType Vendor, EVendorScreenTab Tab, int32 Count);
}

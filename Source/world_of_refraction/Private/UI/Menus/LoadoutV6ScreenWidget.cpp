// S-58

#include "UI/Menus/LoadoutV6ScreenWidget.h"

#include "Algo/IndexOf.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Party/Party.h"
#include "Player/WoRHubController.h"
#include "Skills/Definitions/SpellData.h"
#include "UI/Menus/LoadoutV2GridModel.h"
#include "UI/Menus/LoadoutV2ScreenWidget.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/WoRIconTable.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRLoadoutV6Screen"

namespace LoadoutV6ScreenStyle
{
	// S-58 step 2b: the look of 1_overview.png in the shared menu style (no new art)
	using namespace WoRMenuStyle;
	constexpr float ListWidth = 560.0f;
	constexpr float DetailsWidth = 480.0f;
	constexpr float PanelPadding = 24.0f;
	constexpr float RowPadding = 9.0f;
	constexpr float RowGap = 6.0f;
	// the set's piece and skill rows are slimmer than the list's
	constexpr float SlimRowPaddingY = RowPadding * 0.5f;
	constexpr float PieceIconInset = 2.0f;
	constexpr float ArrowGap = 4.0f;
	constexpr float ChipGap = 12.0f;
	constexpr float ChipPaddingX = 9.0f;
	constexpr float ChipPaddingY = 3.0f;
	constexpr float IconBoxSize = 48.0f;
	constexpr float PieceIconSize = 30.0f;
	constexpr float PlaceWidth = 120.0f;
	// S-58 step 2c: the lit-row arrow and the cells diamonds at 1_overview.png's size
	// S-58 step 3 (2c PIE 28): the diamonds and the arrow larger again, the "Cells" word small
	constexpr float ArrowWidth = 44.0f;
	constexpr int32 ArrowFontSize = TitleFontSize;
	constexpr int32 CellsFontSize = TitleFontSize;
	constexpr float CornerRadius = 3.0f;
	constexpr float OutlineWidth = 1.0f;
	constexpr float DividerHeight = 1.0f;
	// shortcut: fixed pools, built once (the TransBuffer gotcha); raise them if a list ever runs past its pool
	constexpr int32 MaxListRows = 32;
	constexpr int32 MaxSetPieces = 8;
	constexpr int32 MaxSkillRows = 16;
	constexpr int32 MaxStatRows = 16;
	const TCHAR *const ArrowGlyph = TEXT("▶");
	// S-58 step 3: 2_gear.png's slot tabs, 5-wide piece grid and the compare panel's picture
	constexpr int32 MaxGearTabs = 4;
	constexpr int32 GearColumns = WoRLoadoutV2Grid::COLUMNS;
	constexpr int32 MaxGearRows = 8;
	constexpr int32 MaxGearTiles = GearColumns * MaxGearRows;
	// S-58 3c (step 3 PIE): 2_gear.png's sizes: smaller slot tabs that fit the panel, bigger tiles and pictures, the tier as a round chip,
	// and at least four rows of boxes (dim past the last piece)
	constexpr float GearTabPaddingX = TabPaddingX * 0.5f;
	constexpr float GearTabPaddingY = TabPaddingY * 0.5f;
	constexpr int32 GearTabFontSize = SmallFontSize;
	constexpr float TileSize = 100.0f;
	constexpr float TileIconSize = 60.0f;
	constexpr float TileInset = 6.0f;
	constexpr float TileGap = 14.0f;
	constexpr float TierChipSize = 22.0f;
	constexpr int32 MinGridRows = 4;
	constexpr float PictureSize = 160.0f;
	constexpr float PictureInset = PanelPadding;
	constexpr float PictureIconSize = PictureSize - 2.0f * PictureInset;
	const TCHAR *const TickGlyph = TEXT("✓");
	inline const FLinearColor LockedIconTint(1.0f, 1.0f, 1.0f, 0.35f);

	// S-58 step 4: a skill's own icon, else a spell's element gem, else the stone socket (skills have little art yet)
	UTexture2D *GetSkillIcon(const USkillDataBase *Skill)
	{
		const USpellData *Spell = Cast<USpellData>(Skill);
		UTexture2D *Texture = Skill ? Skill->Icon.Get() : nullptr;
		Texture = Texture ? Texture : Spell ? WoRIcons::GetLooseGem(Spell->Element) : nullptr;
		// S-58 3c: the stone socket has no picture in the table yet; the empty socket stands in
		Texture = Texture ? Texture : WoRIcons::GetStoneSocket();
		return Texture ? Texture : WoRIcons::GetEmptySocket();
	}

	// S-58 step 5: as the item rows: its own picture, else its effect's, else the stone socket, else the empty socket
	UTexture2D *GetItemIcon(const FInventoryScreenTile &Tile)
	{
		UTexture2D *Texture = WoRIcons::Find(Tile.Icon);
		Texture = Texture ? Texture : WoRIcons::Find(Tile.EffectIcon);
		Texture = Texture ? Texture : WoRIcons::GetStoneSocket();
		return Texture ? Texture : WoRIcons::GetEmptySocket();
	}

	UOverlaySlot *AddLayer(UOverlay *Overlay, UWidget *Layer, EHorizontalAlignment HAlign, EVerticalAlignment VAlign)
	{
		UOverlaySlot *LayerSlot = Overlay->AddChildToOverlay(Layer);
		LayerSlot->SetHorizontalAlignment(HAlign);
		LayerSlot->SetVerticalAlignment(VAlign);
		return LayerSlot;
	}

	TAutoConsoleVariable<int32> CVarLoadoutV6(TEXT("wor.UI.LoadoutV6"), 0,
											  TEXT("S-58: 1 opens the menus' Equipment page as Loadout v6 (BUILD.md); 0 keeps v2. Default 0 until Crown's PIE pass."));

	FSlateRoundedBoxBrush MakeBox(const FLinearColor &Fill, const FLinearColor &Outline)
	{
		return FSlateRoundedBoxBrush(Fill, CornerRadius, Outline, OutlineWidth);
	}

	// the boxes the grid shows for Count pieces: whole rows, at least MinGridRows of them; none when there's nothing
	int32 GetShownTiles(int32 Count)
	{
		return Count == 0 ? 0 : FMath::Max(MinGridRows, FMath::DivideAndRoundUp(Count, GearColumns)) * GearColumns;
	}

	UBorder *MakeBorder(UWidgetTree *Tree, const FLinearColor &Fill, const FLinearColor &Outline, const FMargin &Padding, UWidget *Content)
	{
		UBorder *Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Border->SetBrush(MakeBox(Fill, Outline));
		Border->SetPadding(Padding);
		Border->SetVerticalAlignment(VAlign_Top);
		Border->SetContent(Content);
		return Border;
	}

	// A label left and a value right, as the details' stat rows and the section headers
	UHorizontalBox *MakeSplitRow(UWidgetTree *Tree, UTextBlock *Left, UTextBlock *Right)
	{
		UHorizontalBox *Line = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(Line, Left)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Right->SetJustification(ETextJustify::Right);
		AddToRow(Line, Right);
		return Line;
	}
}

ULoadoutV6ScreenWidget::ULoadoutV6ScreenWidget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

bool ULoadoutV6ScreenWidget::IsOn()
{
	return LoadoutV6ScreenStyle::CVarLoadoutV6.GetValueOnGameThread() > 0;
}

ULoadoutV6ScreenWidget *ULoadoutV6ScreenWidget::Open(APlayerController *PC, FName CharacterKey)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV6] No AWoRHubController with a root layout - is RootLayoutClass set?"));
		return nullptr;
	}
	ULoadoutV6ScreenWidget *Screen = Cast<ULoadoutV6ScreenWidget>(Root->PushToMenu(ULoadoutV6ScreenWidget::StaticClass()));
	if (Screen)
	{
		Screen->Load(CharacterKey);
	}
	return Screen;
}

void ULoadoutV6ScreenWidget::OpenEquipment(APlayerController *PC, FName CharacterKey)
{
	if (IsOn() && Open(PC, CharacterKey))
	{
		return;
	}
	CharacterKey.IsNone() ? ULoadoutV2ScreenWidget::OpenWithLoadout(PC) : ULoadoutV2ScreenWidget::OpenWithLoadoutOn(PC, CharacterKey);
}

void ULoadoutV6ScreenWidget::Load(FName CharacterKey)
{
	Members = WoRLoadoutScreen::BuildMembers(GetWorld());
	MemberIndex = FMath::Max(0, Algo::IndexOfByPredicate(Members, [CharacterKey](const FLoadoutScreenMember &Member) { return Member.Key == CharacterKey; }));
	Row = INDEX_NONE;
	Message = FText::GetEmpty();
	RefreshData();
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] Opened on character %d of %d"), MemberIndex, Members.Num());
}

void ULoadoutV6ScreenWidget::RefreshData()
{
	// S-58 step 3: the gear view's entry is found again by kind and place, as v2's StayOnAppliedEntry, not by its index
	const FLoadoutV2Entry *Before = GetGearEntry();
	const TOptional<FLoadoutV2Entry> GearWas = Before ? TOptional<FLoadoutV2Entry>(*Before) : TOptional<FLoadoutV2Entry>();
	Pages =Members.IsValidIndex(MemberIndex) ? WoRLoadoutV6::BuildMemberPages(GetWorld(), Members[MemberIndex]) : FLoadoutV6MemberPages();
	Rows = Pages.bFound ? WoRLoadoutV6::BuildOverviewRows(Pages) : TArray<FLoadoutV6Row>();
	if (Rows.Num() > LoadoutV6ScreenStyle::MaxListRows)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV6] %d rows, the list shows %d (raise MaxListRows)"), Rows.Num(), LoadoutV6ScreenStyle::MaxListRows);
		Rows.SetNum(LoadoutV6ScreenStyle::MaxListRows);
	}
	if (!Rows.IsValidIndex(Row) || Rows[Row].IsHeader())
	{
		Row = Rows.IndexOfByPredicate([](const FLoadoutV6Row &Each) { return !Each.IsHeader(); });
	}
	// the entry may have gone (a v2 page closed on top): back to the overview; else its pieces are read again
	if (GearWas.IsSet())
	{
		GearEntry = Pages.Weapons.Entries.IndexOfByPredicate([&GearWas](const FLoadoutV2Entry &Each)
															 { return Each.Kind == GearWas->Kind && Each.Place == GearWas->Place && Each.AdapterIndex == GearWas->AdapterIndex; });
		UE_CLOG(GearEntry == INDEX_NONE, LogWoRUI, Log, TEXT("[LoadoutV6] %s is gone: back to the overview"), *GearWas->Name.ToString());
		bInSkills = bInSkills && GearEntry != INDEX_NONE;
		const int32 EntryRow = Rows.IndexOfByPredicate([this](const FLoadoutV6Row &Each) { return Each.Kind == ELoadoutV6RowKind::Entry && Each.Index == GearEntry; });
		Row = EntryRow != INDEX_NONE ? EntryRow : Row;
	}
	else if (bInSkills)
	{
		// S-58 step 4: the innate list's skills view stays on the Innate row while the member has one
		const int32 InnateRow = Rows.IndexOfByPredicate([](const FLoadoutV6Row &Each) { return Each.Kind == ELoadoutV6RowKind::Innate; });
		bInSkills = InnateRow != INDEX_NONE;
		Row = bInSkills ? InnateRow : Row;
	}
	else if (bInItems)
	{
		// S-58 step 5: the light stays on its item; the list lights that item's row, or "+ Add item" for one not picked
		RefreshItemTiles();
		const FCrystalId *Id = ItemTiles.IsValidIndex(ItemTile) ? &ItemTiles[ItemTile].Row.Item : nullptr;
		const int32 ItemRow = !Id ? INDEX_NONE
								  : Rows.IndexOfByPredicate([this, Id](const FLoadoutV6Row &Each)
															{ return Each.Kind == ELoadoutV6RowKind::Item && Pages.Weapons.Items.IsValidIndex(Each.Index) &&
																	 Pages.Weapons.Items[Each.Index].Piece.Crystal.Id == *Id; });
		const int32 AddRow = Rows.IndexOfByPredicate([](const FLoadoutV6Row &Each) { return Each.Kind == ELoadoutV6RowKind::AddItem; });
		Row = ItemRow != INDEX_NONE ? ItemRow : AddRow != INDEX_NONE ? AddRow : Row;
	}
	if (IsInGear())
	{
		RefreshGearTiles();
	}
	else if (IsInSkills())
	{
		RefreshSkillsView();
	}
	Refresh();
}

void ULoadoutV6ScreenWidget::MoveMember(int32 Delta)
{
	if (Members.Num() > 1)
	{
		MemberIndex = (MemberIndex + Delta + Members.Num()) % Members.Num();
		Row = INDEX_NONE;
		GearEntry = INDEX_NONE;
		bInSkills = false;
		bInItems = false;
		Message = FText::GetEmpty();
		RefreshData();
	}
}

void ULoadoutV6ScreenWidget::MoveRow(int32 Delta)
{
	for (int32 Step = 1; Step <= Rows.Num() && Row != INDEX_NONE; ++Step)
	{
		const int32 Next = ((Row + Delta * Step) % Rows.Num() + Rows.Num()) % Rows.Num();
		if (!Rows[Next].IsHeader())
		{
			Row = Next;
			break;
		}
	}
	Message = FText::GetEmpty();
	Refresh();
}

ULoadoutV2ScreenWidget *ULoadoutV6ScreenWidget::OpenV2() const
{
	return Members.IsValidIndex(MemberIndex) ? ULoadoutV2ScreenWidget::OpenWithLoadoutOn(GetOwningPlayer(), Members[MemberIndex].Key)
											 : ULoadoutV2ScreenWidget::OpenWithLoadout(GetOwningPlayer());
}

ULoadoutV2ScreenWidget *ULoadoutV6ScreenWidget::OpenV2OnLitRow(bool &bOutLanded)
{
	bOutLanded = false;
	// S-58 step 2b (PIE 11, 12): v2 keeps its last page, so go to Equipment and land on the row lit here
	ULoadoutV2ScreenWidget *V2 = OpenV2Page(ULoadoutV2ScreenWidget::EQUIPMENT_PAGE);
	const FLoadoutV6Row *Lit = GetLitRow();
	const int32 Line = !V2 || !Lit ? INDEX_NONE
					   : Lit->Kind == ELoadoutV6RowKind::Entry ? V2->FindListLine(ELoadoutV2ListRowKind::Entry, Lit->Index)
					   : Lit->Kind == ELoadoutV6RowKind::Item  ? V2->FindListLine(ELoadoutV2ListRowKind::Item, Lit->Index)
					   : Lit->Kind == ELoadoutV6RowKind::AddGear ? V2->FindListLine(ELoadoutV2ListRowKind::AddFrame)
																 : INDEX_NONE;
	if (Line != INDEX_NONE)
	{
		V2->MoveSelection(Line - V2->GetSelected());
		bOutLanded = true;
	}
	UE_CLOG(V2 && Lit && Line == INDEX_NONE, LogWoRUI, Log, TEXT("[LoadoutV6] row %d has no v2 line: v2 opens on its first line"), Row);
	return V2;
}

void ULoadoutV6ScreenWidget::PressSelect()
{
	const FLoadoutV6Row *Lit = GetLitRow();
	if (!Lit)
	{
		return;
	}
	// S-58 step 4: the innate list has no gear: A opens its skills view (bd/1_skills_refractor.png)
	if (Lit->Kind == ELoadoutV6RowKind::Innate)
	{
		OpenSkills(WoRLoadoutV6Skills::INNATE_ENTRY);
		return;
	}
	// S-58 step 3: A on an entry opens its gear view (BUILD.md §2)
	const bool bEntry = Lit->Kind == ELoadoutV6RowKind::Entry && Pages.Weapons.Entries.IsValidIndex(Lit->Index);
	if (bEntry && !WoRLoadoutV6Gear::BuildTabs(Pages.Loadout, Pages.Weapons.Entries[Lit->Index]).IsEmpty())
	{
		GearEntry = Lit->Index;
		GearTab = 0;
		GearTile = 0;
		Message = FText::GetEmpty();
		RefreshGearTiles();
		UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] Gear view on %s: %d slots"), *Pages.Weapons.Entries[GearEntry].Name.ToString(), GearTabs.Num());
		Refresh();
		return;
	}
	// S-58 step 5: A on an item row or "+ Add item" opens the items view (BUILD.md, Items)
	if (Lit->Kind == ELoadoutV6RowKind::Item || Lit->Kind == ELoadoutV6RowKind::AddItem)
	{
		OpenItems(Lit->Kind == ELoadoutV6RowKind::Item ? Lit->Index : INDEX_NONE);
		return;
	}
	// TODO: S-58: + Add gear's picker; v2's Equipment page does it until then (the evolution line has its gear view since step 5b)
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] Select on row %d: v2's Equipment page"), Row);
	bool bLanded = false;
	OpenV2OnLitRow(bLanded);
}

const FLoadoutV2Entry *ULoadoutV6ScreenWidget::GetGearEntry() const
{
	return Pages.Weapons.Entries.IsValidIndex(GearEntry) ? &Pages.Weapons.Entries[GearEntry] : nullptr;
}

void ULoadoutV6ScreenWidget::RefreshGearTiles()
{
	using namespace LoadoutV6ScreenStyle;
	const FLoadoutV2Entry *Entry = GetGearEntry();
	const FLoadoutScreenMember *Member = GetMember();
	GearTabs = Entry ? WoRLoadoutV6Gear::BuildTabs(Pages.Loadout, *Entry) : TArray<FLoadoutV6GearTab>();
	GearTab = GearTabs.IsEmpty() ? 0 : FMath::Clamp(GearTab, 0, GearTabs.Num() - 1);
	GearTiles = Entry && Member && GearTabs.IsValidIndex(GearTab) ? WoRLoadoutV6Gear::BuildTiles(GetWorld(), *Member, *Entry, GearTabs[GearTab].Slot) : TArray<FLoadoutV6GearTile>();
	if (GearTiles.Num() > MaxGearTiles)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV6] %d pieces, the grid shows %d (raise MaxGearTiles)"), GearTiles.Num(), MaxGearTiles);
		GearTiles.SetNum(MaxGearTiles);
	}
	GearTile = GearTiles.IsEmpty() ? 0 : FMath::Clamp(GearTile, 0, GearTiles.Num() - 1);
	SwapArmedTile = INDEX_NONE;
	UE_LOG(LogWoRUI, Verbose, TEXT("[LoadoutV6] %s"), *WoRLoadoutV6Gear::GetTilesString(GearTabs, GearTab, GearTiles));
}

void ULoadoutV6ScreenWidget::MoveGearTab(int32 Delta)
{
	if (!IsInGear() || GearTabs.Num() < 2)
	{
		return;
	}
	GearTab = (GearTab + Delta + GearTabs.Num()) % GearTabs.Num();
	GearTile = 0;
	Message = FText::GetEmpty();
	RefreshGearTiles();
	Refresh();
}

void ULoadoutV6ScreenWidget::MoveGearTile(int32 DeltaX, int32 DeltaY)
{
	if (!IsInGear() || GearTiles.IsEmpty())
	{
		return;
	}
	GearTile = WoRLoadoutV2Grid::Move(GearTile, GearTiles.Num(), LoadoutV6ScreenStyle::GearColumns, DeltaX, DeltaY);
	SwapArmedTile = INDEX_NONE;
	Message = FText::GetEmpty();
	Refresh();
}

void ULoadoutV6ScreenWidget::PressEquip()
{
	const FLoadoutV2Entry *Entry = GetGearEntry();
	const FLoadoutScreenMember *Member = GetMember();
	if (!Entry || !Member || !GearTiles.IsValidIndex(GearTile) || !GearTabs.IsValidIndex(GearTab))
	{
		return;
	}
	const FLoadoutV6GearTile Tile = GearTiles[GearTile];
	const ELoadoutV6GearSlot GearSlot = GearTabs[GearTab].Slot;
	if (Tile.IsLocked() || Tile.bEquipped)
	{
		Message = Tile.bEquipped ? LOCTEXT("AlreadyInSlot", "It's in this slot.") : Tile.Refusal;
		Refresh();
		return;
	}
	if (SwapArmedTile != GearTile)
	{
		// Q-648, as v2: a swap that loses the socketed piece asks first
		const FText Warning = WoRLoadoutV6Gear::GetSwapWarning(GetWorld(), *Member, *Entry, GearSlot, Tile);
		if (!Warning.IsEmpty())
		{
			SwapArmedTile = GearTile;
			Message = FText::Format(LOCTEXT("SwapAgain", "{0} Equip again to swap."), Warning);
			Refresh();
			return;
		}
	}
	SwapArmedTile = INDEX_NONE;
	const FText EntryName = Entry->Name;
	Message = WoRLoadoutV6Gear::Equip(GetWorld(), *Member, *Entry, GearSlot, Tile);
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] %s: %s into %s's %s%s"), *Member->Name.ToString(), *Tile.Name.ToString(), *EntryName.ToString(),
		   *WoRLoadoutV6Gear::GetSlotName(GearSlot).ToString(), Message.IsEmpty() ? TEXT("") : *(TEXT(" refused: ") + Message.ToString()));
	const FText Kept = Message;
	RefreshData();
	Message = Kept;
	if (Kept.IsEmpty())
	{
		// the piece just put in is the slot's ticked tile, first
		GearTile = 0;
	}
	Refresh();
}

void ULoadoutV6ScreenWidget::LeaveGear()
{
	GearEntry = INDEX_NONE;
	GearTabs.Reset();
	GearTiles.Reset();
	SwapArmedTile = INDEX_NONE;
	Message = FText::GetEmpty();
	Refresh();
}

void ULoadoutV6ScreenWidget::OpenSkills(int32 WeaponEntry)
{
	GearEntry = WeaponEntry;
	bInSkills = true;
	SkillsTab = 0;
	SkillsArmed = 0;
	SkillTile = 0;
	Message = FText::GetEmpty();
	RefreshSkillsView();
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] Skills view on %s: %d tabs, %d skills"), *SkillsView.Title.ToString(), SkillsView.Tabs.Num(), SkillsView.Tiles.Num());
	Refresh();
}

void ULoadoutV6ScreenWidget::RefreshSkillsView()
{
	using namespace LoadoutV6ScreenStyle;
	const FLoadoutScreenMember *Member = GetMember();
	SkillsView = Member ? WoRLoadoutV6Skills::BuildView(GetWorld(), *Member, Pages, GearEntry, SkillsTab, SkillsArmed) : FLoadoutV6SkillsView();
	SkillsTab = SkillsView.Tab;
	SkillsArmed = SkillsView.Armed;
	if (SkillsView.Tiles.Num() > MaxGearTiles)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV6] %d skills, the grid shows %d (raise MaxGearRows)"), SkillsView.Tiles.Num(), MaxGearTiles);
		SkillsView.Tiles.SetNum(MaxGearTiles);
	}
	SkillTile = SkillsView.Tiles.IsEmpty() ? 0 : FMath::Clamp(SkillTile, 0, SkillsView.Tiles.Num() - 1);
	UE_LOG(LogWoRUI, Verbose, TEXT("[LoadoutV6] %s"), *WoRLoadoutV6Skills::GetViewString(SkillsView));
}

void ULoadoutV6ScreenWidget::MoveSkillTab(int32 Delta)
{
	if (!IsInSkills() || SkillsView.Tabs.Num() < 2)
	{
		return;
	}
	SkillsTab = (SkillsTab + Delta + SkillsView.Tabs.Num()) % SkillsView.Tabs.Num();
	SkillsArmed = 0;
	SkillTile = 0;
	Message = FText::GetEmpty();
	RefreshSkillsView();
	Refresh();
}

void ULoadoutV6ScreenWidget::MoveSkillTile(int32 DeltaX, int32 DeltaY)
{
	if (!IsInSkills() || SkillsView.Tiles.IsEmpty())
	{
		return;
	}
	// the picked place stays picked while the light moves to the skill to swap in
	SkillTile = WoRLoadoutV2Grid::Move(SkillTile, SkillsView.Tiles.Num(), LoadoutV6ScreenStyle::GearColumns, DeltaX, DeltaY);
	Message = FText::GetEmpty();
	Refresh();
}

void ULoadoutV6ScreenWidget::PressPut()
{
	const FLoadoutScreenMember *Member = GetMember();
	if (!IsInSkills() || !Member || !SkillsView.Tiles.IsValidIndex(SkillTile))
	{
		return;
	}
	const FLoadoutV6SkillTile Tile = SkillsView.Tiles[SkillTile];
	// BUILD.md §3b: A on a numbered one picks it; with one picked, A on another numbered one swaps the two (step 4 PIE check 50);
	// A on the picked one again takes it off
	if (Tile.IsPlaced() && SkillsArmed == 0)
	{
		SkillsArmed = Tile.Number;
		Message = FText::GetEmpty();
		RefreshSkillsView();
		Refresh();
		return;
	}
	const bool bSwap = Tile.IsPlaced() && SkillsArmed != Tile.Number;
	const FText Place = WoRLoadoutV6Skills::GetPlaceName(SkillsView, bSwap ? SkillsArmed : Tile.IsPlaced() ? Tile.Number : SkillsView.Target);
	FText Refusal;
	if (bSwap)
	{
		TArray<FLoadoutV6SkillEdit> Edits;
		if (WoRLoadoutV6Skills::MakeSwap(SkillsView, SkillsArmed, Tile.Number, Edits, Refusal))
		{
			Refusal = WoRLoadoutV6Skills::ApplyAll(GetWorld(), *Member, Edits);
		}
	}
	else
	{
		FLoadoutV6SkillEdit Edit;
		if (WoRLoadoutV6Skills::MakeEdit(SkillsView, Tile, Edit, Refusal))
		{
			Refusal = WoRLoadoutV6Skills::Apply(GetWorld(), *Member, Edit);
		}
	}
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] %s: %s %s %s%s"), *Member->Name.ToString(), *Tile.Name.ToString(), bSwap ? TEXT("swaps with") : Tile.IsPlaced() ? TEXT("off") : TEXT("into"),
		   *Place.ToString(), Refusal.IsEmpty() ? TEXT("") : *(TEXT(" refused: ") + Refusal.ToString()));
	SkillsArmed = Refusal.IsEmpty() ? 0 : SkillsArmed;
	RefreshData();
	Message = Refusal;
	// the light follows the skill to its new place
	const int32 Moved = SkillsView.Tiles.IndexOfByPredicate([&Tile](const FLoadoutV6SkillTile &Each) { return Each.Skill == Tile.Skill && !Each.bCopy; });
	SkillTile = Moved != INDEX_NONE ? Moved : SkillTile;
	Refresh();
}

void ULoadoutV6ScreenWidget::LeaveSkills()
{
	bInSkills = false;
	GearEntry = INDEX_NONE;
	SkillsArmed = 0;
	SkillsView = FLoadoutV6SkillsView();
	Message = FText::GetEmpty();
	Refresh();
}

void ULoadoutV6ScreenWidget::OpenItems(int32 ItemIndex)
{
	GearEntry = INDEX_NONE;
	bInSkills = false;
	bInItems = true;
	Message = FText::GetEmpty();
	ItemTiles.Reset();
	ItemTile = 0;
	RefreshItemTiles();
	// the item row's own tile lit, or for "+ Add item" the first not picked
	const FCrystalId *Lit = Pages.Weapons.Items.IsValidIndex(ItemIndex) ? &Pages.Weapons.Items[ItemIndex].Piece.Crystal.Id : nullptr;
	const int32 Found = Lit ? ItemTiles.IndexOfByPredicate([Lit](const FInventoryScreenTile &Each) { return Each.Row.Item == *Lit; })
							: ItemTiles.IndexOfByPredicate([](const FInventoryScreenTile &Each) { return !Each.bFightItem; });
	ItemTile = Found != INDEX_NONE ? Found : 0;
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] Items view: %d item(s), %d of %d slot(s) picked"), ItemTiles.Num(), Pages.Weapons.Items.Num(), Pages.Weapons.ItemSlots);
	Refresh();
}

void ULoadoutV6ScreenWidget::RefreshItemTiles()
{
	using namespace LoadoutV6ScreenStyle;
	const FLoadoutScreenMember *Member = GetMember();
	const TOptional<FCrystalId> Was = ItemTiles.IsValidIndex(ItemTile) ? TOptional<FCrystalId>(ItemTiles[ItemTile].Row.Item) : TOptional<FCrystalId>();
	ItemTiles = Member ? WoRLoadoutV6::BuildItemTiles(GetWorld(), Member->Key) : TArray<FInventoryScreenTile>();
	if (ItemTiles.Num() > MaxGearTiles)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV6] %d items, the grid shows %d (raise MaxGearRows)"), ItemTiles.Num(), MaxGearTiles);
		ItemTiles.SetNum(MaxGearTiles);
	}
	const int32 Found = Was.IsSet() ? ItemTiles.IndexOfByPredicate([&Was](const FInventoryScreenTile &Each) { return Each.Row.Item == *Was; }) : INDEX_NONE;
	ItemTile = Found != INDEX_NONE ? Found : ItemTiles.IsEmpty() ? 0 : FMath::Clamp(ItemTile, 0, ItemTiles.Num() - 1);
	TArray<FString> Names;
	for (const FInventoryScreenTile &Each : ItemTiles)
	{
		Names.Add(FString::Printf(TEXT("%s x%d%s"), *Each.Name.ToString(), Each.Row.Count, Each.bFightItem ? TEXT(" (picked)") : TEXT("")));
	}
	UE_LOG(LogWoRUI, Verbose, TEXT("[LoadoutV6] Items: %s"), *FString::Join(Names, TEXT(", ")));
}

void ULoadoutV6ScreenWidget::MoveItemTile(int32 DeltaX, int32 DeltaY)
{
	if (!IsInItems() || ItemTiles.IsEmpty())
	{
		return;
	}
	ItemTile = WoRLoadoutV2Grid::Move(ItemTile, ItemTiles.Num(), LoadoutV6ScreenStyle::GearColumns, DeltaX, DeltaY);
	Message = FText::GetEmpty();
	Refresh();
}

FText ULoadoutV6ScreenWidget::GetItemRefusal(const FInventoryScreenTile &Tile) const
{
	const FLoadoutScreenMember *Member = GetMember();
	return Member ? WoRInventoryScreen::GetFightPickRefusal(GetWorld(), Member->Key, Tile) : FText::GetEmpty();
}

void ULoadoutV6ScreenWidget::PressPick()
{
	const FLoadoutScreenMember *Member = GetMember();
	if (!IsInItems() || !Member || !ItemTiles.IsValidIndex(ItemTile))
	{
		return;
	}
	const FInventoryScreenTile Tile = ItemTiles[ItemTile];
	// D-117 / D-250: the pouch's own pick, as the inventory page's; a refusal shows on the right
	const FText Refusal = GetItemRefusal(Tile);
	const bool bChanged = Refusal.IsEmpty() && WoRInventoryScreen::ToggleFightPick(GetWorld(), Member->Key, Tile);
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] %s: %s %s%s"), *Member->Name.ToString(), *Tile.Name.ToString(), Tile.bFightItem ? TEXT("left in the bag") : TEXT("picked for a fight"),
		   Refusal.IsEmpty() ? (bChanged ? TEXT("") : TEXT(" (no change)")) : *(TEXT(" refused: ") + Refusal.ToString()));
	if (bChanged)
	{
		RefreshData();
	}
	Message = Refusal;
	Refresh();
}

void ULoadoutV6ScreenWidget::LeaveItems()
{
	bInItems = false;
	ItemTiles.Reset();
	ItemTile = 0;
	Message = FText::GetEmpty();
	Refresh();
}

bool ULoadoutV6ScreenWidget::NativeOnHandleBackAction()
{
	if (IsInItems())
	{
		LeaveItems();
		return true;
	}
	if (IsInSkills())
	{
		LeaveSkills();
		return true;
	}
	if (IsInGear())
	{
		LeaveGear();
		return true;
	}
	return Super::NativeOnHandleBackAction();
}

void ULoadoutV6ScreenWidget::PressOptions()
{
	// Q-S58 (b): v2's options list for the lit row, as v2's own R / Y on its Equipment page; only on a row v2 has, so it never acts on another
	bool bLanded = false;
	ULoadoutV2ScreenWidget *V2 = OpenV2OnLitRow(bLanded);
	if (V2 && bLanded)
	{
		// S-58 step 2c (PIE 18): v2's activation comes after this and resets to its list, so v2 opens the options once it is active
		V2->RequestOptions();
	}
}

ULoadoutV2ScreenWidget *ULoadoutV6ScreenWidget::OpenV2Page(int32 V2Page)
{
	ULoadoutV2ScreenWidget *V2 = OpenV2();
	for (int32 Step = 0; V2 && V2->GetPageIndex() != V2Page && Step < ULoadoutV2ScreenWidget::PAGE_COUNT; ++Step)
	{
		V2->SwitchTab(1);
	}
	UE_CLOG(V2 && V2->GetPageIndex() != V2Page, LogWoRUI, Warning, TEXT("[LoadoutV6] v2 shows page %d, not %d"), V2->GetPageIndex(), V2Page);
	return V2;
}

void ULoadoutV6ScreenWidget::PressSetActive()
{
	const FLoadoutV6Row *Lit = GetLitRow();
	const FLoadoutV2Entry *Entry = Lit && Lit->Kind == ELoadoutV6RowKind::Entry && Pages.Weapons.Entries.IsValidIndex(Lit->Index) ? &Pages.Weapons.Entries[Lit->Index] : nullptr;
	if (!Entry || Entry->Kind != ELoadoutV2EntryKind::Weapon || !Members.IsValidIndex(MemberIndex))
	{
		Message = LOCTEXT("SetActiveNotWeapon", "Only a weapon entry can be set active.");
		Refresh();
		return;
	}
	// D-207, as ULoadoutV2ScreenWidget::PressSetActive
	FLoadoutScreenRow ActiveRow;
	ActiveRow.Kind = ELoadoutScreenRowKind::Weapon;
	ActiveRow.Place = Entry->Place == ELoadoutV2Place::Secondary ? ELoadoutScreenPlace::Secondary : ELoadoutScreenPlace::Primary;
	ActiveRow.bActive = WoRLoadoutV6::IsInHand(Pages.Weapons, Lit->Index);
	const FText Name = Entry->Name;
	Message = WoRLoadoutScreen::SetRowActive(GetWorld(), Members[MemberIndex], ActiveRow);
	UE_CLOG(Message.IsEmpty(), LogWoRUI, Log, TEXT("[LoadoutV6] %s: %s set active"), *Members[MemberIndex].Name.ToString(), *Name.ToString());
	RefreshData();
}

TSharedRef<SWidget> ULoadoutV6ScreenWidget::RebuildWidget()
{
	using namespace LoadoutV6ScreenStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
		Screen->SetBrushColor(ScreenColor);
		Screen->SetPadding(FMargin(ScreenPadding));
		WidgetTree->RootWidget = Screen;
		UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Screen->SetContent(Main);

		// Header: boxed member tabs (LT / RT), "Class · n of N" at the right; boxed page tabs (LB / RB) below
		UHorizontalBox *MemberRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(MemberRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeySubTabPrev", "{SubTabPrev}")), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
		for (int32 Index = 0; Index < PartyConstants::MAX_PARTY_MEMBERS; ++Index)
		{
			UTextBlock *Label = nullptr;
			MemberTabs.Add(MakeTab(WidgetTree, Label));
			MemberTabLabels.Add(Label);
			AddToRow(MemberRow, MemberTabs.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
		}
		AddToRow(MemberRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeySubTabNext", "{SubTabNext}")), FMargin(TabGap, 0.0f, 0.0f, 0.0f));
		PlaceText = MakeText(WidgetTree, NameFontSize, TextColor, true);
		PlaceText->SetJustification(ETextJustify::Right);
		AddToRow(MemberRow, PlaceText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToColumn(Main, MemberRow);

		UHorizontalBox *PageRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(PageRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabPrev", "{TabPrev}")), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
		for (const FText &PageName : {LOCTEXT("PageEquipment", "Equipment"), LOCTEXT("PageApparel", "Apparel"), LOCTEXT("PageCosmetics", "Cosmetics")})
		{
			UTextBlock *Label = nullptr;
			PageTabs.Add(MakeTab(WidgetTree, Label));
			PageTabLabels.Add(Label);
			Label->SetText(PageName);
			AddToRow(PageRow, PageTabs.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
		}
		UTextBlock *Later = MakeText(WidgetTree, SmallFontSize, OffColor);
		Later->SetText(LOCTEXT("PageLater", "later"));
		AddToRow(PageRow, Later, FMargin(0.0f, 0.0f, TabGap, 0.0f), VAlign_Top);
		AddToRow(PageRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabNext", "{TabNext}")), FMargin(TabGap, 0.0f, 0.0f, 0.0f));
		AddToColumn(Main, PageRow, FMargin(0.0f, SectionGap, 0.0f, SectionGap));

		// Three panels, full height and top-aligned, the same for every member
		UHorizontalBox *Body = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ListBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		for (int32 Index = 0; Index < MaxListRows; ++Index)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UImage *Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			UBorder *IconBox = MakeBorder(WidgetTree, ScreenColor, OffColor, FMargin(RowPadding), Icon);
			IconBox->SetHorizontalAlignment(HAlign_Center);
			IconBox->SetVerticalAlignment(VAlign_Center);
			UWidget *SizedIconBox = MakeSized(WidgetTree, IconBoxSize, IconBoxSize, IconBox);
			AddToRow(Line, SizedIconBox, FMargin(0.0f, 0.0f, ChipGap, 0.0f));
			UVerticalBox *Words = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UTextBlock *Name = MakeText(WidgetTree, RowFontSize, TextColor, true);
			UTextBlock *Sub = MakeText(WidgetTree, SmallFontSize, DimColor);
			AddToColumn(Words, Name);
			AddToColumn(Words, Sub);
			AddToRow(Line, Words)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *ChipLabel = MakeText(WidgetTree, SmallFontSize, DimColor, true);
			ChipLabel->SetText(LOCTEXT("CellsLabel", "Cells"));
			AddToRow(Line, ChipLabel, FMargin(ChipGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
			RowChipLabels.Add(ChipLabel);
			UTextBlock *Chip = MakeText(WidgetTree, SmallFontSize, TextColor, true);
			UBorder *ChipBox = MakeBorder(WidgetTree, ScreenColor, TextColor, FMargin(ChipPaddingX, ChipPaddingY), Chip);
			AddToRow(Line, ChipBox, FMargin(ChipGap, 0.0f, 0.0f, 0.0f), VAlign_Bottom);
			UBorder *Frame = MakeBorder(WidgetTree, PlateColor, OffColor, FMargin(RowPadding), Line);
			Frame->SetVerticalAlignment(VAlign_Center);

			UHorizontalBox *Box = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			AddToRow(Box, Frame)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *Pointer = MakeText(WidgetTree, ArrowFontSize, CyanColor);
			Pointer->SetText(FText::AsCultureInvariant(ArrowGlyph));
			AddToRow(Box, MakeSized(WidgetTree, ArrowWidth, 0.0f, Pointer), FMargin(ArrowGap, 0.0f, 0.0f, 0.0f));
			ListBox->AddChild(Box);
			UScrollBoxSlot *BoxSlot = Cast<UScrollBoxSlot>(Box->Slot);
			if (BoxSlot)
			{
				BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, RowGap));
			}
			RowBoxes.Add(Box);
			RowFrames.Add(Frame);
			RowIconBoxes.Add(SizedIconBox);
			RowIcons.Add(Icon);
			RowNames.Add(Name);
			RowLines.Add(Sub);
			RowChipBoxes.Add(ChipBox);
			RowChips.Add(Chip);
			RowArrows.Add(Pointer);
		}
		AddToRow(Body, MakeSized(WidgetTree, ListWidth, 0.0f, ListBox), FMargin(0.0f), VAlign_Fill);

		UVerticalBox *SetColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock *SetTitle = MakeText(WidgetTree, RowFontSize, TextColor, true);
		SetTitle->SetText(LOCTEXT("SetTitle", "In this set"));
		AddToColumn(SetColumn, SetTitle, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		for (int32 Index = 0; Index < MaxSetPieces; ++Index)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UOverlay *Holder = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UImage *Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			UTextBlock *Plus = MakeText(WidgetTree, LineFontSize, OffColor);
			Plus->SetText(LOCTEXT("PiecePlus", "+"));
			Holder->AddChildToOverlay(Icon);
			UOverlaySlot *PlusSlot = Holder->AddChildToOverlay(Plus);
			PlusSlot->SetHorizontalAlignment(HAlign_Center);
			PlusSlot->SetVerticalAlignment(VAlign_Center);
			UBorder *IconBox = MakeBorder(WidgetTree, ScreenColor, OffColor, FMargin(PieceIconInset), Holder);
			AddToRow(Line, MakeSized(WidgetTree, PieceIconSize, PieceIconSize, IconBox), FMargin(0.0f, 0.0f, ChipGap, 0.0f));
			UTextBlock *Place = MakeText(WidgetTree, SmallFontSize, DimColor);
			AddToRow(Line, MakeSized(WidgetTree, PlaceWidth, 0.0f, Place));
			UTextBlock *Name = MakeText(WidgetTree, LineFontSize, TextColor, true);
			AddToRow(Line, Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UBorder *Frame = MakeBorder(WidgetTree, PlateColor, OffColor, FMargin(RowPadding, SlimRowPaddingY), Line);
			AddToColumn(SetColumn, Frame, FMargin(0.0f, RowGap, 0.0f, 0.0f));
			PieceFrames.Add(Frame);
			PieceIcons.Add(Icon);
			PiecePluses.Add(Plus);
			PiecePlaces.Add(Place);
			PieceNames.Add(Name);
		}
		UTextBlock *SkillsTitle = MakeText(WidgetTree, LineFontSize, DimColor, true);
		SkillsTitle->SetText(LOCTEXT("SkillsTitle", "Skills"));
		SkillsCount = MakeText(WidgetTree, LineFontSize, DimColor, true);
		SkillsHeader = MakeSplitRow(WidgetTree, SkillsTitle, SkillsCount);
		AddToColumn(SetColumn, SkillsHeader, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
		for (int32 Index = 0; Index < MaxSkillRows; ++Index)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UTextBlock *Number = MakeText(WidgetTree, SmallFontSize, TextColor, true);
			UBorder *NumberBox = MakeBorder(WidgetTree, FocusColor, CyanColor, FMargin(0.0f), Number);
			NumberBox->SetHorizontalAlignment(HAlign_Center);
			NumberBox->SetVerticalAlignment(VAlign_Center);
			AddToRow(Line, MakeSized(WidgetTree, PieceIconSize, PieceIconSize, NumberBox), FMargin(0.0f, 0.0f, ChipGap, 0.0f));
			UTextBlock *Name = MakeText(WidgetTree, LineFontSize, TextColor, true);
			AddToRow(Line, Name, FMargin(0.0f, 0.0f, ChipGap, 0.0f));
			UTextBlock *Source = MakeText(WidgetTree, LineFontSize, TextColor);
			AddToRow(Line, Source)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *Cost = MakeText(WidgetTree, SmallFontSize, DimColor, true);
			AddToRow(Line, Cost, FMargin(ChipGap, 0.0f, 0.0f, 0.0f));
			UBorder *Frame = MakeBorder(WidgetTree, PlateColor, OffColor, FMargin(RowPadding, SlimRowPaddingY), Line);
			AddToColumn(SetColumn, Frame, FMargin(0.0f, RowGap, 0.0f, 0.0f));
			SkillFrames.Add(Frame);
			SkillNumberBoxes.Add(NumberBox);
			SkillNumbers.Add(Number);
			SkillNames.Add(Name);
			SkillSources.Add(Source);
			SkillCosts.Add(Cost);
		}
		// S-58 step 3 (2_gear.png): the entry's name and cells, the slot tabs (LB / RB), the owned pieces 5 wide, the hint; shown instead of the set
		UVerticalBox *GearColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		GearTitle = MakeText(WidgetTree, RowFontSize, TextColor, true);
		GearCells = MakeText(WidgetTree, LineFontSize, DimColor, true);
		AddToColumn(GearColumn, MakeSplitRow(WidgetTree, GearTitle, GearCells), FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		UHorizontalBox *GearTabRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(GearTabRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyGearPrev", "{TabPrev}")), FMargin(0.0f, 0.0f, TabGap, 0.0f), VAlign_Center);
		for (int32 Index = 0; Index < MaxGearTabs; ++Index)
		{
			UTextBlock *Label = nullptr;
			GearTabBoxes.Add(MakeTab(WidgetTree, Label));
			GearTabBoxes.Last()->SetPadding(FMargin(GearTabPaddingX, GearTabPaddingY));
			FSlateFontInfo TabFont = Label->GetFont();
			TabFont.Size = GearTabFontSize;
			Label->SetFont(TabFont);
			GearTabLabels.Add(Label);
			AddToRow(GearTabRow, GearTabBoxes.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
		}
		SkillPips = MakeText(WidgetTree, LineFontSize, DimColor);
		AddToRow(GearTabRow, SkillPips, FMargin(0.0f, 0.0f, TabGap, 0.0f), VAlign_Center);
		AddToRow(GearTabRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyGearNext", "{TabNext}")), FMargin(0.0f), VAlign_Center);
		AddToColumn(GearColumn, GearTabRow, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		GearTabStrip = GearTabRow;
		GearGrid = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		for (int32 GridRow = 0; GridRow < MaxGearRows; ++GridRow)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			for (int32 Column = 0; Column < GearColumns; ++Column)
			{
				UOverlay *Layers = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
				// S-58 step 5 (3c PIE 63): the icon in a box of its own size, centred in the whole tile
				UImage *Icon = MakeIcon(WidgetTree, TileIconSize);
				AddLayer(Layers, MakeSized(WidgetTree, TileIconSize, TileIconSize, Icon), HAlign_Center, VAlign_Center);
				UTextBlock *Tier = MakeText(WidgetTree, SmallFontSize, ScreenColor, true);
				Tier->SetJustification(ETextJustify::Center);
				UBorder *TierChip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				TierChip->SetBrush(FSlateRoundedBoxBrush(DimColor, TierChipSize * 0.5f));
				TierChip->SetPadding(FMargin(0.0f));
				TierChip->SetHorizontalAlignment(HAlign_Center);
				TierChip->SetVerticalAlignment(VAlign_Center);
				TierChip->SetContent(Tier);
				AddLayer(Layers, MakeSized(WidgetTree, TierChipSize, TierChipSize, TierChip), HAlign_Left, VAlign_Bottom);
				UTextBlock *Tick = MakeText(WidgetTree, LineFontSize, CyanColor, true);
				Tick->SetText(FText::AsCultureInvariant(TickGlyph));
				AddLayer(Layers, Tick, HAlign_Left, VAlign_Top);
				UWidget *Lock = MakeTileLock(WidgetTree);
				AddLayer(Layers, Lock, HAlign_Right, VAlign_Top);
				UTextBlock *Count = MakeText(WidgetTree, SmallFontSize, TextColor, true);
				AddLayer(Layers, Count, HAlign_Right, VAlign_Bottom);
				UTextBlock *Number = MakeText(WidgetTree, SmallFontSize, TextColor, true);
				Number->SetJustification(ETextJustify::Center);
				UBorder *NumberBadge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				NumberBadge->SetBrush(MakeBox(FocusColor, CyanColor));
				NumberBadge->SetPadding(FMargin(0.0f));
				NumberBadge->SetHorizontalAlignment(HAlign_Center);
				NumberBadge->SetVerticalAlignment(VAlign_Center);
				NumberBadge->SetContent(Number);
				AddLayer(Layers, MakeSized(WidgetTree, TierChipSize, TierChipSize, NumberBadge), HAlign_Right, VAlign_Top);
				// not MakeBorder: its top alignment goes into the content slot as the content is set, and the tile's layers must fill it
				UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				Frame->SetBrush(MakeBox(PlateColor, OffColor));
				Frame->SetPadding(FMargin(TileInset));
				Frame->SetContent(Layers);
				UWidget *Box = MakeSized(WidgetTree, TileSize, TileSize, Frame);
				AddToRow(Line, Box, FMargin(0.0f, 0.0f, TileGap, 0.0f));
				TileBoxes.Add(Box);
				TileFrames.Add(Frame);
				TileIcons.Add(Icon);
				TileTiers.Add(Tier);
				TileTicks.Add(Tick);
				TileLocks.Add(Lock);
				TileCounts.Add(Count);
				TileNumbers.Add(Number);
			}
			GearGrid->AddChild(Line);
			if (UScrollBoxSlot *LineSlot = Cast<UScrollBoxSlot>(Line->Slot))
			{
				LineSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, TileGap));
			}
			GearGridRows.Add(Line);
		}
		AddToColumn(GearColumn, GearGrid)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		GearEmpty = MakeText(WidgetTree, LineFontSize, OffColor);
		GearEmpty->SetText(LOCTEXT("GearEmpty", "Nothing you own goes here."));
		AddToColumn(GearColumn, GearEmpty);
		GearHintText = MakeHintText(WidgetTree, SmallFontSize, DimColor);
		GearHintText->SetAutoWrapText(true);
		AddToColumn(GearColumn, GearHintText, FMargin(0.0f, LineGap, 0.0f, 0.0f));

		UVerticalBox *Middle = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddToColumn(Middle, SetColumn);
		AddToColumn(Middle, GearColumn)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SetPanel = SetColumn;
		GearPanel = GearColumn;
		UBorder *MiddleBox = MakeBorder(WidgetTree, PanelColor, OffColor, FMargin(PanelPadding), Middle);
		MiddleBox->SetVerticalAlignment(VAlign_Fill);
		AddToRow(Body, MiddleBox, FMargin(SectionGap, 0.0f), VAlign_Fill)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		UVerticalBox *DetailColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		DetailTitle = MakeWrappedText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(DetailColumn, DetailTitle);
		DetailSub = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
		// S-58 3c (step 3 PIE): a gap under the name, as 2_gear.png ("Main hand · Sword" sat cramped against it)
		AddToColumn(DetailColumn, DetailSub, FMargin(0.0f, RowGap, 0.0f, SectionGap));
		// S-58 step 3: the gear view's picture of the piece under the cursor
		DetailPicture = MakeIcon(WidgetTree, PictureIconSize);
		UBorder *PictureFrame = MakeBorder(WidgetTree, ScreenColor, OffColor, FMargin(PictureInset), DetailPicture);
		PictureFrame->SetHorizontalAlignment(HAlign_Center);
		PictureFrame->SetVerticalAlignment(VAlign_Center);
		DetailPictureBox = MakeSized(WidgetTree, PictureSize, PictureSize, PictureFrame);
		AddToColumn(DetailColumn, DetailPictureBox, FMargin(0.0f, 0.0f, 0.0f, SectionGap))->SetHorizontalAlignment(HAlign_Center);
		for (int32 Index = 0; Index < MaxStatRows; ++Index)
		{
			UTextBlock *Label = MakeText(WidgetTree, LineFontSize, DimColor);
			UTextBlock *Value = MakeText(WidgetTree, LineFontSize, TextColor, true);
			UHorizontalBox *Line = MakeSplitRow(WidgetTree, Label, Value);
			AddToColumn(DetailColumn, Line, FMargin(0.0f, LineGap, 0.0f, 0.0f));
			StatRows.Add(Line);
			StatLabels.Add(Label);
			StatValues.Add(Value);
		}
		UBorder *Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Divider->SetBrushColor(OffColor);
		USizeBox *DividerBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		DividerBox->SetHeightOverride(DividerHeight);
		DividerBox->AddChild(Divider);
		DetailDivider = DividerBox;
		AddToColumn(DetailColumn, DetailDivider, FMargin(0.0f, SectionGap, 0.0f, LineGap));
		DetailHint = MakeHintText(WidgetTree, SmallFontSize, DimColor);
		DetailHint->SetAutoWrapText(true);
		AddToColumn(DetailColumn, DetailHint);
		DetailAction = MakeHintText(WidgetTree, SmallFontSize, CyanColor);
		DetailAction->SetAutoWrapText(true);
		AddToColumn(DetailColumn, DetailAction, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		SetShown(DetailAction, false);
		AddToRow(Body, MakeSized(WidgetTree, DetailsWidth, 0.0f, MakeBorder(WidgetTree, PanelColor, CyanColor, FMargin(PanelPadding), DetailColumn)),
				 FMargin(0.0f), VAlign_Fill);
		AddToColumn(Main, Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		MessageText = MakeWrappedText(WidgetTree, SmallFontSize, WarnColor);
		AddToColumn(Main, MessageText, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		HintsBar = MakeHintBar(WidgetTree);
		AddToColumn(Main, HintsBar)->SetHorizontalAlignment(HAlign_Right);
	}
	TSharedRef<SWidget> Built = Super::RebuildWidget();
	Refresh();
	return Built;
}

void ULoadoutV6ScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (!Members.IsEmpty())
	{
		Message = FText::GetEmpty();
		RefreshData();
	}
}

UWidget *ULoadoutV6ScreenWidget::NativeGetDesiredFocusTarget() const
{
	return const_cast<ULoadoutV6ScreenWidget *>(this);
}

void ULoadoutV6ScreenWidget::Refresh()
{
	using namespace LoadoutV6ScreenStyle;
	if (!PlaceText)
	{
		return;
	}
	RefreshHeader();
	RefreshList();
	SetShown(SetPanel, !IsInGrid());
	SetShown(GearPanel, IsInGrid());
	// S-58 step 4: the skills view's footer (3_skills.png, bd/): LB / RB names the school or pool; the innate list has no gear for Y
	const bool bPools = !SkillsView.Tabs.IsEmpty() && SkillsView.Tabs[0].Kind == ELoadoutV6SkillTabKind::Pool;
	const FText SkillsHints = SkillsView.Tabs.IsEmpty() ? LOCTEXT("SkillsHints", "←→↑↓  Skill        {Confirm}  Put in        {Second}  Gear        {Back}  Back")
							  : bPools					? LOCTEXT("PoolHints", "{Tabs}  Pool        ←→↑↓  Spell        {Confirm}  Put in        {Back}  Back")
													: LOCTEXT("SchoolHints", "{Tabs}  School        ←→↑↓  Spell        {Confirm}  Put in        {Back}  Back");
	WoRKeyHints::SetHint(HintsBar, IsInItems()	  ? LOCTEXT("ItemsHints", "←→↑↓  Item        {Confirm}  Pick        {Back}  Back")
								   : IsInSkills() ? SkillsHints
								   : IsInGear() ? LOCTEXT("GearHints", "{Tabs}  Slot        ←→↑↓  Piece        {Confirm}  Equip        {Second}  Skills        {Back}  Back")
												: LOCTEXT("Hints", "{SubTabs}  Member        {Tabs}  Page        Up / Down  Entry        {Confirm}  Select        {SetActive}  Set active        {Second}  Options        {Back}  Back"));
	SetShown(DetailAction, false);  // the skills view shows it
	if (IsInGear())
	{
		RefreshGear();
		RefreshGearDetails();
	}
	else if (IsInSkills())
	{
		RefreshSkills();
		RefreshSkillDetails();
	}
	else if (IsInItems())
	{
		RefreshItems();
		RefreshItemDetails();
	}
	else
	{
		const FLoadoutV6Row *Lit = GetLitRow();
		const bool bEntry = Lit && Lit->Kind == ELoadoutV6RowKind::Entry && Pages.Weapons.Entries.IsValidIndex(Lit->Index);
		const bool bInnate = Lit && Lit->Kind == ELoadoutV6RowKind::Innate;
		const FLoadoutV6SetView View = bEntry	 ? WoRLoadoutV6::BuildSetView(Pages.Loadout, Pages.Class, Pages.Weapons, Pages.Skills, Lit->Index)
									   : bInnate ? WoRLoadoutV6::BuildInnateSetView(Pages)
												 : FLoadoutV6SetView();
		RefreshSet(bEntry || bInnate ? &View : nullptr);
		RefreshDetails(bEntry || bInnate ? &View : nullptr);
	}
	MessageText->SetText(Message);
	MessageText->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void ULoadoutV6ScreenWidget::RefreshHeader()
{
	using namespace LoadoutV6ScreenStyle;
	UE_CLOG(Members.Num() > MemberTabs.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d members, %d tabs"), Members.Num(), MemberTabs.Num());
	for (int32 Index = 0; Index < MemberTabs.Num(); ++Index)
	{
		const bool bShown = Members.IsValidIndex(Index);
		SetShown(MemberTabs[Index], bShown);
		if (bShown)
		{
			MemberTabLabels[Index]->SetText(Members[Index].Name);
			MemberTabs[Index]->SetBrushColor(Index == MemberIndex ? FocusColor : PlateColor);
			MemberTabLabels[Index]->SetColorAndOpacity(FSlateColor(Index == MemberIndex ? TextColor : DimColor));
		}
	}
	// Equipment is this screen; Apparel opens v2's page; Cosmetics comes later (Q-S58 a)
	for (int32 Index = 0; Index < PageTabs.Num(); ++Index)
	{
		PageTabs[Index]->SetBrushColor(Index == 0 ? FocusColor : PlateColor);
		PageTabLabels[Index]->SetColorAndOpacity(FSlateColor(Index == 0 ? TextColor : Index == PageTabs.Num() - 1 ? OffColor : DimColor));
	}
	const FLoadoutScreenMember *Member = Members.IsValidIndex(MemberIndex) ? &Members[MemberIndex] : nullptr;
	PlaceText->SetText(Member ? FText::Format(LOCTEXT("Place", "{0}  ·  {1} of {2}"), WoRGameNames::GetCharacterClassName(Member->Class), MemberIndex + 1, Members.Num())
							  : LOCTEXT("NoMembers", "No party members"));
}

void ULoadoutV6ScreenWidget::RefreshList()
{
	using namespace LoadoutV6ScreenStyle;
	for (int32 Index = 0; Index < RowBoxes.Num(); ++Index)
	{
		const FLoadoutV6Row *Each = Rows.IsValidIndex(Index) ? &Rows[Index] : nullptr;
		SetShown(RowBoxes[Index], Each != nullptr);
		if (!Each)
		{
			continue;
		}
		const bool bLit = Index == Row;
		const bool bAdd = Each->Kind == ELoadoutV6RowKind::AddGear || Each->Kind == ELoadoutV6RowKind::AddItem;
		const bool bHeader = Each->IsHeader();
		RowFrames[Index]->SetBrush(bHeader ? MakeBox(FLinearColor::Transparent, FLinearColor::Transparent)
								   : bLit  ? MakeBox(FocusColor, CyanColor)
								   : bAdd  ? MakeBox(FLinearColor::Transparent, OffColor)
										   : MakeBox(PlateColor, OffColor));
		RowFrames[Index]->SetPadding(bHeader ? FMargin(0.0f, RowPadding, 0.0f, 0.0f) : FMargin(RowPadding));
		// S-58 step 2c: an item with no icon of its own shows its effect's (v2's inventory grid), else the stone socket as the kind's
		UTexture2D *Texture = WoRIcons::Find(Each->Icon);
		Texture = Texture ? Texture : WoRIcons::Find(Each->FallbackIcon);
		Texture = Texture || Each->Kind != ELoadoutV6RowKind::Item ? Texture : WoRIcons::GetStoneSocket();
		// S-58 step 3 (2c PIE 27): an item with no effect icon and no stone icon in the table (Healing Stone) shows the socket icon, never an empty box
		Texture = Texture || Each->Kind != ELoadoutV6RowKind::Item ? Texture : WoRIcons::GetEmptySocket();
		const bool bIcon = !bHeader && !bAdd && SetIcon(RowIcons[Index], Texture);
		SetShown(RowIconBoxes[Index], !bHeader && !bAdd && (bIcon || Each->Kind == ELoadoutV6RowKind::Entry || Each->Kind == ELoadoutV6RowKind::Item));
		RowNames[Index]->SetText(Each->Name);
		RowNames[Index]->SetColorAndOpacity(FSlateColor(bHeader ? DimColor : Each->bDim ? OffColor : TextColor));
		RowLines[Index]->SetText(bHeader ? FText::GetEmpty() : Each->Line);
		SetShown(RowLines[Index], !bHeader && !Each->Line.IsEmpty());
		RowChips[Index]->SetText(Each->Chip);
		RowChips[Index]->SetColorAndOpacity(FSlateColor(bHeader ? DimColor : TextColor));
		// S-58 step 2c: the cells diamonds as large as 1_overview.png's
		FSlateFontInfo ChipFont = RowChips[Index]->GetFont();
		ChipFont.Size = Each->Kind == ELoadoutV6RowKind::GearHeader ? CellsFontSize : SmallFontSize;
		RowChips[Index]->SetFont(ChipFont);
		SetShown(RowChipLabels[Index], Each->Kind == ELoadoutV6RowKind::GearHeader);
		// the Skills chip is boxed; a header's right text (the cells, "3 of 10") is not
		RowChipBoxes[Index]->SetBrush(bHeader ? MakeBox(FLinearColor::Transparent, FLinearColor::Transparent) : MakeBox(ScreenColor, TextColor));
		SetShown(RowChipBoxes[Index], !Each->Chip.IsEmpty());
		RowArrows[Index]->SetVisibility(bLit ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	// S-58 step 2b (PIE 8): the lit row stays in view, also when Up wraps to the bottom; 2c: the first entry brings the Gear header back too
	const int32 FirstRow = Rows.IndexOfByPredicate([](const FLoadoutV6Row &Each) { return !Each.IsHeader(); });
	if (Row != INDEX_NONE && Row == FirstRow)
	{
		ListBox->ScrollToStart();
	}
	else if (RowBoxes.IsValidIndex(Row))
	{
		ListBox->ScrollWidgetIntoView(RowBoxes[Row], /*AnimateScroll=*/false);
	}
}

void ULoadoutV6ScreenWidget::RefreshSet(const FLoadoutV6SetView *View)
{
	using namespace LoadoutV6ScreenStyle;
	const TArray<FLoadoutV6SetPiece> NoPieces;
	const TArray<FLoadoutV6SetPiece> &Pieces = View ? View->Pieces : NoPieces;
	UE_CLOG(Pieces.Num() > PieceFrames.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d pieces, the set shows %d"), Pieces.Num(), PieceFrames.Num());
	// shortcut: the pieces have no icon of their own yet, so a filled place shows the entry's type icon; a piece icon when the set view carries one
	const FLoadoutV6Row *Lit = GetLitRow();
	UTexture2D *EntryIcon = View && Lit && Pages.Weapons.Entries.IsValidIndex(Lit->Index) ? WoRIcons::Find(Pages.Weapons.Entries[Lit->Index].TypeIcon) : nullptr;
	for (int32 Index = 0; Index < PieceFrames.Num(); ++Index)
	{
		const FLoadoutV6SetPiece *Piece = Pieces.IsValidIndex(Index) ? &Pieces[Index] : nullptr;
		SetShown(PieceFrames[Index], Piece != nullptr);
		if (!Piece)
		{
			continue;
		}
		const bool bIcon = !Piece->bEmpty && SetIcon(PieceIcons[Index], EntryIcon);
		SetShown(PiecePluses[Index], Piece->bEmpty);
		SetShown(PieceIcons[Index], bIcon);
		PieceFrames[Index]->SetBrush(MakeBox(Piece->bEmpty ? FLinearColor::Transparent : PlateColor, OffColor));
		PiecePlaces[Index]->SetText(Piece->bEmpty ? FText::GetEmpty() : Piece->Place);
		PieceNames[Index]->SetText(Piece->bEmpty ? FText::Format(LOCTEXT("PieceEmptyLine", "{0} empty"), Piece->Place) : Piece->Name);
		PieceNames[Index]->SetColorAndOpacity(FSlateColor(Piece->bEmpty ? OffColor : TextColor));
	}

	const bool bSkills = View && View->SkillsTotal > 0;
	SetShown(SkillsHeader, bSkills);
	SkillsCount->SetText(bSkills ? FText::Format(LOCTEXT("SkillsCount", "{0} / {1}"), View->SkillsFilled, View->SkillsTotal) : FText::GetEmpty());
	const int32 SkillCount = bSkills ? View->Skills.Num() : 0;
	const bool bEmptyLine = bSkills && !View->EmptySlotsLine.IsEmpty();
	UE_CLOG(SkillCount + (bEmptyLine ? 1 : 0) > SkillFrames.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d skill rows, the set shows %d"), SkillCount, SkillFrames.Num());
	for (int32 Index = 0; Index < SkillFrames.Num(); ++Index)
	{
		const bool bSkill = Index < SkillCount;
		const bool bEmpty = !bSkill && bEmptyLine && Index == SkillCount;
		SetShown(SkillFrames[Index], bSkill || bEmpty);
		if (!bSkill && !bEmpty)
		{
			continue;
		}
		const FLoadoutV6SkillLine *Skill = bSkill ? &View->Skills[Index] : nullptr;
		SkillFrames[Index]->SetBrush(MakeBox(bEmpty ? FLinearColor::Transparent : PlateColor, OffColor));
		SkillNumberBoxes[Index]->SetBrush(bEmpty ? MakeBox(FLinearColor::Transparent, OffColor) : MakeBox(FocusColor, CyanColor));
		// S-58 step 2c: the empty line's box shows the first empty slot's number
		SkillNumbers[Index]->SetText(FText::AsNumber(Skill ? Skill->Number : View->FirstEmptyNumber));
		SkillNumbers[Index]->SetColorAndOpacity(FSlateColor(bEmpty ? OffColor : TextColor));
		SkillNames[Index]->SetText(Skill ? Skill->Name : View->EmptySlotsLine);
		SkillNames[Index]->SetColorAndOpacity(FSlateColor(bEmpty ? OffColor : TextColor));
		SkillSources[Index]->SetText(Skill ? Skill->Source : FText::GetEmpty());
		SkillCosts[Index]->SetText(Skill ? FText::Format(LOCTEXT("SkillCost", "{0} EP"), Skill->EnergyCost) : FText::GetEmpty());
	}
}

void ULoadoutV6ScreenWidget::RefreshDetails(const FLoadoutV6SetView *View)
{
	using namespace LoadoutV6ScreenStyle;
	const FLoadoutV6Row *Lit = GetLitRow();
	const FLoadoutScreenMember *Member = Members.IsValidIndex(MemberIndex) ? &Members[MemberIndex] : nullptr;
	FText Title = Lit ? Lit->Name : FText::GetEmpty();
	FText Hint;
	// label left, value right; the pieces are in the middle panel, so only the numbers here
	const TArray<FLoadoutV6Stat> NoStats;
	const TArray<FLoadoutV6Stat> &Stats = View && Lit ? View->Stats : NoStats;
	if (View && Lit)
	{
		Hint = Lit->Kind == ELoadoutV6RowKind::Innate ? LOCTEXT("HintInnate", "{Confirm}: choose its spells.")
													  : LOCTEXT("HintEntry", "{Confirm}: select it to change its pieces and skills.");
	}
	else if (Lit && Lit->Kind == ELoadoutV6RowKind::Item)
	{
		Hint = LOCTEXT("HintItem", "{Confirm}: change the items carried into a fight.");
	}
	else if (Lit && (Lit->Kind == ELoadoutV6RowKind::AddGear || Lit->Kind == ELoadoutV6RowKind::AddItem))
	{
		Hint = Lit->bDim ? LOCTEXT("HintAddFull", "No room to add more.") : LOCTEXT("HintAdd", "{Confirm}: pick one to add.");
	}
	else if (!Pages.bFound && Member)
	{
		Title = FText::Format(LOCTEXT("NotHere", "{0} isn't here."), Member->Name);
	}
	UE_CLOG(Stats.Num() > StatRows.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d stats, the panel shows %d"), Stats.Num(), StatRows.Num());
	DetailTitle->SetText(Title);
	DetailSub->SetText(Lit ? Lit->Line : FText::GetEmpty());
	SetShown(DetailSub, Lit && !Lit->Line.IsEmpty());
	for (int32 Index = 0; Index < StatRows.Num(); ++Index)
	{
		SetShown(StatRows[Index], Stats.IsValidIndex(Index));
		StatLabels[Index]->SetText(Stats.IsValidIndex(Index) ? Stats[Index].Label : FText::GetEmpty());
		StatValues[Index]->SetText(Stats.IsValidIndex(Index) ? Stats[Index].Value : FText::GetEmpty());
		StatValues[Index]->SetColorAndOpacity(FSlateColor(TextColor));  // the gear view colours its changes
	}
	SetShown(DetailPictureBox, false);
	SetShown(DetailDivider, !Hint.IsEmpty());
	DetailHint->SetColorAndOpacity(FSlateColor(DimColor));
	WoRKeyHints::SetHint(DetailHint, Hint);
	SetShown(DetailHint, !Hint.IsEmpty());
}

void ULoadoutV6ScreenWidget::RefreshGear()
{
	using namespace LoadoutV6ScreenStyle;
	const FLoadoutV2Entry *Entry = GetGearEntry();
	GearTitle->SetText(Entry ? Entry->Name : FText::GetEmpty());
	GearCells->SetText(Entry ? FText::Format(LOCTEXT("GearCells", "{0} {0}|plural(one=cell,other=cells)"), WoRLoadoutV6::GetEntryCells(Pages.Loadout, Pages.Class, *Entry)) : FText::GetEmpty());
	// the grid is shared with the skills view: its tab row, tick, empty line and hint are set back here
	SetShown(GearTabStrip, true);
	SetShown(SkillPips, false);
	GearEmpty->SetText(LOCTEXT("GearEmpty", "Nothing you own goes here."));
	WoRKeyHints::SetHint(GearHintText, LOCTEXT("GearHint", "{Confirm} equips. Locked: can't go in this slot (why: on the right)."));
	for (int32 Index = 0; Index < GearTabBoxes.Num(); ++Index)
	{
		const FLoadoutV6GearTab *Tab = GearTabs.IsValidIndex(Index) ? &GearTabs[Index] : nullptr;
		SetShown(GearTabBoxes[Index], Tab != nullptr);
		if (!Tab)
		{
			continue;
		}
		// the lit slot boxed in focus; an empty slot dim (BUILD.md §2)
		const bool bLit = Index == GearTab;
		GearTabBoxes[Index]->SetBrushColor(bLit ? FocusColor : PlateColor);
		GearTabLabels[Index]->SetText(Tab->Label);
		GearTabLabels[Index]->SetColorAndOpacity(FSlateColor(bLit ? TextColor : Tab->bEmpty ? OffColor : DimColor));
	}
	for (int32 Index = 0; Index < TileBoxes.Num(); ++Index)
	{
		const FLoadoutV6GearTile *Tile = ShowGridSlot(Index, GearTiles.Num()) ? &GearTiles[Index] : nullptr;
		if (!Tile)
		{
			continue;
		}
		const bool bLit = Index == GearTile;
		TileFrames[Index]->SetBrush(bLit ? MakeBox(FocusColor, CyanColor) : Tile->IsLocked() ? MakeBox(ScreenColor, OffColor) : MakeBox(PlateColor, OffColor));
		// S-58 3c: as the item rows, a stone with no picture shows its effect's; a piece with none (a shield's type) the socket, never a bare box
		UTexture2D *Texture = WoRIcons::Find(Tile->Icon);
		Texture = Texture ? Texture : WoRIcons::Find(Tile->FallbackIcon);
		SetIcon(TileIcons[Index], Texture ? Texture : WoRIcons::GetEmptySocket());
		TileIcons[Index]->SetColorAndOpacity(Tile->IsLocked() ? LockedIconTint : FLinearColor::White);
		TileTiers[Index]->SetText(Tile->bHasTier ? WoRGameNames::GetTierLetter(Tile->Tier) : FText::GetEmpty());
		SetShown(TileTiers[Index]->GetParent(), Tile->bHasTier);
		TileTicks[Index]->SetText(FText::AsCultureInvariant(TickGlyph));
		SetShown(TileTicks[Index], Tile->bEquipped);
		SetShown(TileLocks[Index], Tile->IsLocked());
		TileCounts[Index]->SetText(Tile->Count > 1 ? FText::Format(LOCTEXT("TileCount", "x{0}"), Tile->Count) : FText::GetEmpty());
	}
	SetShown(GearEmpty, GearTiles.IsEmpty());
	if (GearGridRows.IsValidIndex(GearTile / GearColumns))
	{
		GearGrid->ScrollWidgetIntoView(GearGridRows[GearTile / GearColumns], /*AnimateScroll=*/false);
	}
}

void ULoadoutV6ScreenWidget::RefreshGearDetails()
{
	using namespace LoadoutV6ScreenStyle;
	const FLoadoutV2Entry *Entry = GetGearEntry();
	const FLoadoutScreenMember *Member = GetMember();
	const FLoadoutV6GearTile *Tile = GearTiles.IsValidIndex(GearTile) ? &GearTiles[GearTile] : nullptr;
	const ELoadoutV6GearSlot GearSlot = GearTabs.IsValidIndex(GearTab) ? GearTabs[GearTab].Slot : ELoadoutV6GearSlot::MainHand;
	const FText SlotName = WoRLoadoutV6Gear::GetSlotName(GearSlot);
	// 2_gear.png: the piece's own numbers, then what it would change ("Attack power 52 → 47", ups green, downs red)
	TArray<FLoadoutV6Stat> Lines;
	TArray<FLinearColor> Colors;
	TArray<FText> Notes;
	FText TypeName;
	if (Tile)
	{
		for (const FLoadoutV2DetailLine &Line : WoRLoadoutV6Gear::BuildTileDetails(*Tile, GearSlot))
		{
			if (Line.Kind == ELoadoutV2DetailKind::Piece)
			{
				TypeName = Line.TypeName;
			}
			else if (Line.Kind == ELoadoutV2DetailKind::Effect)
			{
				Notes.Add(WoRKeyHints::Literal(Line.Value));
			}
			else if (!Line.Value.IsEmpty())
			{
				Lines.Add({Line.Label, Line.Value});
				Colors.Add(TextColor);
			}
		}
		const TArray<FCharacterSheetChange> Changes = Entry && Member ? WoRLoadoutV6Gear::BuildStatChanges(GetWorld(), *Member, *Entry, GearSlot, *Tile) : TArray<FCharacterSheetChange>();
		for (const FCharacterSheetChange &Change : Changes)
		{
			Lines.Add({Change.Label, Change.Text});
			Colors.Add(Change.bBetter ? GoodColor : BadColor);
		}
	}
	DetailTitle->SetText(Tile ? Tile->Name : SlotName);
	TArray<FText> Sub;
	if (Tile && Tile->bHasTier)
	{
		Sub.Add(WoRGameNames::GetTierLetter(Tile->Tier));
	}
	Sub.Add(SlotName);
	if (!TypeName.IsEmpty() && !TypeName.EqualTo(SlotName))  // S-58 5b PIE: an evolution's type is its slot's name
	{
		Sub.Add(TypeName);
	}
	DetailSub->SetText(FText::Join(LOCTEXT("GearSubJoin", "  ·  "), Sub));
	SetShown(DetailSub, true);
	UTexture2D *Picture = Tile ? WoRIcons::Find(Tile->Icon) : nullptr;
	Picture = Picture || !Tile ? Picture : WoRIcons::Find(Tile->FallbackIcon);
	SetShown(DetailPictureBox, Tile && SetIcon(DetailPicture, Picture));
	UE_CLOG(Lines.Num() > StatRows.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d compare lines, the panel shows %d"), Lines.Num(), StatRows.Num());
	for (int32 Index = 0; Index < StatRows.Num(); ++Index)
	{
		const bool bShown = Lines.IsValidIndex(Index);
		SetShown(StatRows[Index], bShown);
		StatLabels[Index]->SetText(bShown ? Lines[Index].Label : FText::GetEmpty());
		StatValues[Index]->SetText(bShown ? Lines[Index].Value : FText::GetEmpty());
		StatValues[Index]->SetColorAndOpacity(FSlateColor(bShown ? Colors[Index] : TextColor));
	}
	// the blurb: why a locked piece can't go here, else its notes and the cells after
	FText Hint;
	if (!Tile)
	{
		Hint = LOCTEXT("GearNoTile", "Nothing you own goes in this slot.");
	}
	else if (Tile->IsLocked())
	{
		Hint = Tile->Refusal;
	}
	else
	{
		Notes.Add(Tile->Line);
		Hint = FText::Join(FText::AsCultureInvariant(TEXT("\n")), Notes);
	}
	DetailHint->SetColorAndOpacity(FSlateColor(Tile && Tile->IsLocked() ? WarnColor : DimColor));
	WoRKeyHints::SetHint(DetailHint, Hint);
	SetShown(DetailDivider, !Hint.IsEmpty());
	SetShown(DetailHint, !Hint.IsEmpty());
}

void ULoadoutV6ScreenWidget::RefreshSkills()
{
	using namespace LoadoutV6ScreenStyle;
	GearTitle->SetText(SkillsView.Title);
	GearCells->SetText(SkillsView.Count);
	// bd/: the lit school or pool boxed with its count, then one pip per tab (lit ◉, holding spells ●, empty ○); no row for an entry's list (3b)
	const FLoadoutV6SkillTab *LitTab = SkillsView.Tabs.IsValidIndex(SkillsView.Tab) ? &SkillsView.Tabs[SkillsView.Tab] : nullptr;
	SetShown(GearTabStrip, LitTab != nullptr);
	for (int32 Index = 0; Index < GearTabBoxes.Num(); ++Index)
	{
		SetShown(GearTabBoxes[Index], Index == 0 && LitTab);
	}
	FString Pips;
	if (LitTab)
	{
		GearTabBoxes[0]->SetBrushColor(FocusColor);
		GearTabLabels[0]->SetText(LitTab->Label);
		GearTabLabels[0]->SetColorAndOpacity(FSlateColor(TextColor));
		for (int32 Index = 0; Index < SkillsView.Tabs.Num(); ++Index)
		{
			Pips += Index == SkillsView.Tab ? TEXT("◉") : SkillsView.Tabs[Index].Used > 0 ? TEXT("●") : TEXT("○");
		}
	}
	SkillPips->SetText(FText::AsCultureInvariant(Pips));
	SetShown(SkillPips, !Pips.IsEmpty());

	const TArray<FLoadoutV6SkillTile> &Tiles = SkillsView.Tiles;
	for (int32 Index = 0; Index < TileBoxes.Num(); ++Index)
	{
		const FLoadoutV6SkillTile *Tile = ShowGridSlot(Index, Tiles.Num()) ? &Tiles[Index] : nullptr;
		if (!Tile)
		{
			continue;
		}
		const bool bLit = Index == SkillTile;
		const bool bLocked = !Tile->IsPlaced() && !Tile->bCopy && !Tile->Refusal.IsEmpty();
		const bool bPicked = Tile->IsPlaced() && Tile->Number == SkillsView.Armed;
		TileFrames[Index]->SetBrush(bLit	  ? MakeBox(FocusColor, CyanColor)
									: bPicked ? MakeBox(PlateColor, CyanColor)
									: bLocked ? MakeBox(ScreenColor, OffColor)
											  : MakeBox(PlateColor, OffColor));
		SetIcon(TileIcons[Index], GetSkillIcon(Tile->Skill));
		TileIcons[Index]->SetColorAndOpacity(bLocked ? LockedIconTint : FLinearColor::White);
		TileTiers[Index]->SetText(Tile->Skill ? WoRGameNames::GetTierLetter(Tile->Skill->Tier) : FText::GetEmpty());
		SetShown(TileTiers[Index]->GetParent(), Tile->Skill != nullptr);
		// the place number in its badge top-right (3_skills.png; a placed skill is never locked); a copy is marked as one (D-301)
		SetShown(TileTicks[Index], false);
		TileNumbers[Index]->SetText(FText::AsNumber(Tile->Number));
		SetShown(TileNumbers[Index]->GetParent(), Tile->IsPlaced());
		SetShown(TileLocks[Index], bLocked);
		TileCounts[Index]->SetText(Tile->bCopy ? LOCTEXT("TileCopy", "copy") : FText::GetEmpty());
	}
	GearEmpty->SetText(LOCTEXT("SkillsEmpty", "Nothing you know goes here."));
	SetShown(GearEmpty, Tiles.IsEmpty());
	WoRKeyHints::SetHint(GearHintText, SkillsView.Hint);
	if (GearGridRows.IsValidIndex(SkillTile / GearColumns))
	{
		GearGrid->ScrollWidgetIntoView(GearGridRows[SkillTile / GearColumns], /*AnimateScroll=*/false);
	}
}

void ULoadoutV6ScreenWidget::RefreshSkillDetails()
{
	using namespace LoadoutV6ScreenStyle;
	const FLoadoutV6SkillTile *Tile = SkillsView.Tiles.IsValidIndex(SkillTile) ? &SkillsView.Tiles[SkillTile] : nullptr;
	// 3_skills.png: name, "Fire skill · from Garnet", the picture, EP / Power / Targets (and the points), the blurb, what A does
	TArray<FLoadoutV6Stat> Lines;
	TArray<FText> Notes;
	if (Tile)
	{
		for (const FLoadoutV2DetailLine &Line : WoRLoadoutV6Skills::BuildTileDetails(*Tile))
		{
			// S-58 3c: notes are the asset's own text, never key-hint patterns (DetailHint formats its text)
			if (Line.Kind == ELoadoutV2DetailKind::Effect)
			{
				Notes.Add(WoRKeyHints::Literal(Line.Value));
			}
			else if (Line.Kind == ELoadoutV2DetailKind::Stat && !Line.Value.IsEmpty())
			{
				Lines.Add({Line.Label, Line.Value});
			}
		}
		if (!Tile->Skill->Description.IsEmpty())
		{
			Notes.Add(WoRKeyHints::Literal(FText::FromString(Tile->Skill->Description)));
		}
	}
	DetailTitle->SetText(Tile ? Tile->Name : SkillsView.Title);
	DetailSub->SetText(Tile ? Tile->KindLine : FText::GetEmpty());
	SetShown(DetailSub, Tile != nullptr);
	SetShown(DetailPictureBox, Tile && SetIcon(DetailPicture, GetSkillIcon(Tile->Skill)));
	UE_CLOG(Lines.Num() > StatRows.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d skill lines, the panel shows %d"), Lines.Num(), StatRows.Num());
	for (int32 Index = 0; Index < StatRows.Num(); ++Index)
	{
		const bool bShown = Lines.IsValidIndex(Index);
		SetShown(StatRows[Index], bShown);
		StatLabels[Index]->SetText(bShown ? Lines[Index].Label : FText::GetEmpty());
		StatValues[Index]->SetText(bShown ? Lines[Index].Value : FText::GetEmpty());
		StatValues[Index]->SetColorAndOpacity(FSlateColor(TextColor));
	}
	// why it can't go in (orange), else its blurb and what A does: "A: put in as Destruction 4" (bd/)
	const bool bRefused = Tile && (Tile->bCopy || (!Tile->IsPlaced() && !Tile->Refusal.IsEmpty()));
	FText Hint;
	FText Action;
	if (bRefused)
	{
		Hint = Tile->Refusal;
	}
	else if (Tile)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("Place"), WoRLoadoutV6Skills::GetPlaceName(SkillsView, SkillsView.Target));
		Args.Add(TEXT("Picked"), WoRLoadoutV6Skills::GetPlaceName(SkillsView, SkillsView.Armed));
		Action = !Tile->IsPlaced()						? FText::Format(LOCTEXT("ActionPut", "{Confirm}: put in as {Place}"), Args)
				 : Tile->Number == SkillsView.Armed ? LOCTEXT("ActionTakeOff", "{Confirm}: take it off")
				 : SkillsView.Armed > 0				? FText::Format(LOCTEXT("ActionSwap", "{Confirm}: swap with {Picked}"), Args)
													: LOCTEXT("ActionPick", "{Confirm}: pick it to swap");
		Hint = FText::Join(FText::AsCultureInvariant(TEXT("\n")), Notes);
	}
	WoRKeyHints::SetHint(DetailAction, Action);
	SetShown(DetailAction, !Action.IsEmpty());
	DetailHint->SetColorAndOpacity(FSlateColor(bRefused ? WarnColor : DimColor));
	WoRKeyHints::SetHint(DetailHint, Hint);
	SetShown(DetailDivider, !Hint.IsEmpty() || !Action.IsEmpty());
	SetShown(DetailHint, !Hint.IsEmpty());
}

void ULoadoutV6ScreenWidget::RefreshItems()
{
	using namespace LoadoutV6ScreenStyle;
	// the overview's Items header: "Items", "3 of 10"
	const FLoadoutV6Row *Header = Rows.FindByPredicate([](const FLoadoutV6Row &Each) { return Each.Kind == ELoadoutV6RowKind::ItemsHeader; });
	GearTitle->SetText(Header ? Header->Name : FText::GetEmpty());
	GearCells->SetText(Header ? Header->Chip : FText::GetEmpty());
	SetShown(GearTabStrip, false);
	SetShown(SkillPips, false);
	for (int32 Index = 0; Index < TileBoxes.Num(); ++Index)
	{
		const FInventoryScreenTile *Tile = ShowGridSlot(Index, ItemTiles.Num()) ? &ItemTiles[Index] : nullptr;
		if (!Tile)
		{
			continue;
		}
		const bool bLit = Index == ItemTile;
		const bool bLocked = !GetItemRefusal(*Tile).IsEmpty();
		TileFrames[Index]->SetBrush(bLit ? MakeBox(FocusColor, CyanColor) : bLocked ? MakeBox(ScreenColor, OffColor) : MakeBox(PlateColor, OffColor));
		SetIcon(TileIcons[Index], GetItemIcon(*Tile));
		TileIcons[Index]->SetColorAndOpacity(bLocked ? LockedIconTint : FLinearColor::White);
		TileTiers[Index]->SetText(Tile->bTierBadge ? WoRGameNames::GetTierLetter(Tile->TierValue) : FText::GetEmpty());
		SetShown(TileTiers[Index]->GetParent(), Tile->bTierBadge);
		// picked for a fight: ticked, as the gear view's piece in its slot
		TileTicks[Index]->SetText(FText::AsCultureInvariant(TickGlyph));
		SetShown(TileTicks[Index], Tile->bFightItem);
		SetShown(TileLocks[Index], bLocked);
		TileCounts[Index]->SetText(Tile->Row.Count > 1 ? FText::Format(LOCTEXT("TileCount", "x{0}"), Tile->Row.Count) : FText::GetEmpty());
	}
	GearEmpty->SetText(LOCTEXT("ItemsEmpty", "You carry nothing for a fight."));
	SetShown(GearEmpty, ItemTiles.IsEmpty());
	WoRKeyHints::SetHint(GearHintText, LOCTEXT("ItemsHint", "{Confirm} picks it for a fight, or leaves it in the bag. Locked: can't be picked (why: on the right)."));
	if (GearGridRows.IsValidIndex(ItemTile / GearColumns))
	{
		GearGrid->ScrollWidgetIntoView(GearGridRows[ItemTile / GearColumns], /*AnimateScroll=*/false);
	}
}

void ULoadoutV6ScreenWidget::RefreshItemDetails()
{
	using namespace LoadoutV6ScreenStyle;
	const FInventoryScreenTile *Tile = ItemTiles.IsValidIndex(ItemTile) ? &ItemTiles[ItemTile] : nullptr;
	const FLoadoutScreenMember *Member = GetMember();
	// the inventory page's facts: Fight item, Brings into a fight, Owned, Slots, Sells for
	const TArray<FLoadoutScreenDetail> Facts = Tile && Member ? WoRInventoryScreen::BuildFacts(GetWorld(), Member->Key, *Tile) : TArray<FLoadoutScreenDetail>();
	DetailTitle->SetText(Tile ? Tile->Name : LOCTEXT("ItemsTitle", "Items"));
	DetailSub->SetText(!Tile ? FText::GetEmpty() : Tile->Tier.IsEmpty() ? Tile->KindLine : FText::Format(LOCTEXT("ItemSub", "{0}  ·  {1}"), Tile->Tier, Tile->KindLine));
	SetShown(DetailSub, Tile != nullptr);
	SetShown(DetailPictureBox, Tile && SetIcon(DetailPicture, GetItemIcon(*Tile)));
	UE_CLOG(Facts.Num() > StatRows.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d item facts, the panel shows %d"), Facts.Num(), StatRows.Num());
	for (int32 Index = 0; Index < StatRows.Num(); ++Index)
	{
		const bool bShown = Facts.IsValidIndex(Index);
		SetShown(StatRows[Index], bShown);
		StatLabels[Index]->SetText(bShown ? Facts[Index].Label : FText::GetEmpty());
		StatValues[Index]->SetText(bShown ? Facts[Index].Value : FText::GetEmpty());
		StatValues[Index]->SetColorAndOpacity(FSlateColor(TextColor));
	}
	// why it can't be picked (orange), else its note and what A does
	const FText Refusal = Tile ? GetItemRefusal(*Tile) : FText::GetEmpty();
	const FText Hint = !Tile ? LOCTEXT("ItemsNoTile", "You carry nothing for a fight.") : !Refusal.IsEmpty() ? Refusal : WoRKeyHints::Literal(Tile->Note);
	const FText Action = !Tile || !Refusal.IsEmpty() ? FText::GetEmpty()
						 : Tile->bFightItem			 ? LOCTEXT("ActionUnpick", "{Confirm}: leave it in the bag")
													 : LOCTEXT("ActionPickItem", "{Confirm}: pick it for a fight");
	WoRKeyHints::SetHint(DetailAction, Action);
	SetShown(DetailAction, !Action.IsEmpty());
	DetailHint->SetColorAndOpacity(FSlateColor(Refusal.IsEmpty() ? DimColor : WarnColor));
	WoRKeyHints::SetHint(DetailHint, Hint);
	SetShown(DetailDivider, !Hint.IsEmpty() || !Action.IsEmpty());
	SetShown(DetailHint, !Hint.IsEmpty());
}

bool ULoadoutV6ScreenWidget::ShowGridSlot(int32 Index, int32 Count)
{
	using namespace LoadoutV6ScreenStyle;
	const int32 Shown = GetShownTiles(Count);
	if (Index % GearColumns == 0 && GearGridRows.IsValidIndex(Index / GearColumns))
	{
		SetShown(GearGridRows[Index / GearColumns], Index < Shown);
	}
	SetShown(TileBoxes[Index], Index < Shown);
	// only the skills view shows a place number; it sets it after this
	SetShown(TileNumbers[Index]->GetParent(), false);
	const bool bFilled = Index < Count;
	if (!bFilled)
	{
		// 2_gear.png: an empty box, outline only
		TileFrames[Index]->SetBrush(MakeBox(FLinearColor::Transparent, OffColor));
		SetIcon(TileIcons[Index], nullptr);
		SetShown(TileTiers[Index]->GetParent(), false);
		SetShown(TileTicks[Index], false);
		SetShown(TileLocks[Index], false);
		TileCounts[Index]->SetText(FText::GetEmpty());
	}
	return bFilled;
}

int32 ULoadoutV6ScreenWidget::FindTileUnder(const FPointerEvent &MouseEvent) const
{
	for (int32 Index = 0; Index < TileFrames.Num() && Index < GetGridCount(); ++Index)
	{
		const UBorder *Frame = TileFrames[Index];
		if (Frame && Frame->IsVisible() && Frame->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FReply ULoadoutV6ScreenWidget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	using namespace WoRMenuStyle;
	const FKey Key = InKeyEvent.GetKey();
	const bool bRepeat = InKeyEvent.IsRepeat();
	if (IsInItems())
	{
		// S-58 step 5: arrows item, A pick or unpick; LB / RB, Y and Set active have nothing to do here
		if (IsUpKey(Key) || IsDownKey(Key) || IsLeftKey(Key) || IsRightKey(Key))
		{
			MoveItemTile(IsLeftKey(Key) ? -1 : IsRightKey(Key) ? 1 : 0, IsUpKey(Key) ? -1 : IsDownKey(Key) ? 1 : 0);
			return FReply::Handled();
		}
		if (IsTabPrevKey(Key) || IsTabNextKey(Key) || IsSecondActionKey(Key) || Key == EKeys::Gamepad_LeftThumbstick || Key == EKeys::Six)
		{
			return FReply::Handled();
		}
		if (IsConfirmKey(Key))
		{
			if (!bRepeat)
			{
				PressPick();
			}
			return FReply::Handled();
		}
	}
	if (IsInSkills())
	{
		// S-58 step 4 (BUILD.md §3b): LB / RB school or pool, arrows skill, A put in, Y back to the entry's gear view
		if (IsUpKey(Key) || IsDownKey(Key) || IsLeftKey(Key) || IsRightKey(Key))
		{
			MoveSkillTile(IsLeftKey(Key) ? -1 : IsRightKey(Key) ? 1 : 0, IsUpKey(Key) ? -1 : IsDownKey(Key) ? 1 : 0);
			return FReply::Handled();
		}
		if (IsTabPrevKey(Key) || IsTabNextKey(Key))
		{
			if (!bRepeat)
			{
				MoveSkillTab(IsTabNextKey(Key) ? 1 : -1);
			}
			return FReply::Handled();
		}
		if (IsConfirmKey(Key) || IsSecondActionKey(Key))
		{
			if (!bRepeat && IsConfirmKey(Key))
			{
				PressPut();
			}
			else if (!bRepeat && GearEntry != INDEX_NONE)
			{
				bInSkills = false;
				SkillsArmed = 0;
				Message = FText::GetEmpty();
				RefreshGearTiles();
				Refresh();
			}
			return FReply::Handled();
		}
	}
	if (IsInGear())
	{
		// S-58 step 3 (BUILD.md §2): inside an entry LB / RB cycle its slots, not pages
		if (IsUpKey(Key) || IsDownKey(Key) || IsLeftKey(Key) || IsRightKey(Key))
		{
			MoveGearTile(IsLeftKey(Key) ? -1 : IsRightKey(Key) ? 1 : 0, IsUpKey(Key) ? -1 : IsDownKey(Key) ? 1 : 0);
			return FReply::Handled();
		}
		if (IsTabPrevKey(Key) || IsTabNextKey(Key))
		{
			if (!bRepeat)
			{
				MoveGearTab(IsTabNextKey(Key) ? 1 : -1);
			}
			return FReply::Handled();
		}
		if (IsConfirmKey(Key) || IsSecondActionKey(Key))
		{
			if (!bRepeat && IsConfirmKey(Key))
			{
				PressEquip();
			}
			else if (!bRepeat)
			{
				OpenSkills(GearEntry);
			}
			return FReply::Handled();
		}
	}
	if (IsUpKey(Key) || IsDownKey(Key))
	{
		MoveRow(IsDownKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsSubTabPrevKey(Key) || IsSubTabNextKey(Key))
	{
		if (!bRepeat)
		{
			MoveMember(IsSubTabNextKey(Key) ? 1 : -1);
		}
		return FReply::Handled();
	}
	if (IsTabPrevKey(Key) || IsTabNextKey(Key))
	{
		if (!bRepeat)
		{
			OpenV2Page(IsTabNextKey(Key) ? APPAREL_V2_PAGE : COSMETICS_V2_PAGE);  // the page row wraps: RB Apparel, LB Cosmetics
		}
		return FReply::Handled();
	}
	if (Key == EKeys::Gamepad_LeftThumbstick || Key == EKeys::Six)  // D-207, as v2
	{
		if (!bRepeat)
		{
			PressSetActive();
		}
		return FReply::Handled();
	}
	if (IsConfirmKey(Key) || IsSecondActionKey(Key))
	{
		if (!bRepeat)
		{
			IsConfirmKey(Key) ? PressSelect() : PressOptions();
		}
		return FReply::Handled();
	}
	if (IsBackKey(Key))
	{
		if (!bRepeat)
		{
			HandleBackAction();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

int32 ULoadoutV6ScreenWidget::FindRowUnder(const FPointerEvent &MouseEvent) const
{
	for (int32 Index = 0; Index < RowFrames.Num() && Index < Rows.Num(); ++Index)
	{
		const UBorder *Frame = RowFrames[Index];
		if (!Rows[Index].IsHeader() && Frame && Frame->IsVisible() && Frame->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FReply ULoadoutV6ScreenWidget::NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (IsInGrid())
	{
		// the list keeps the entry lit; the cursor lights a piece, a skill or an item
		const int32 Tile = InMouseEvent.GetCursorDelta().IsZero() ? INDEX_NONE : FindTileUnder(InMouseEvent);
		int32 &Lit = GetLitTile();
		if (Tile != INDEX_NONE && Tile != Lit)
		{
			Lit = Tile;
			SwapArmedTile = INDEX_NONE;
			Message = FText::GetEmpty();
			Refresh();
		}
		return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	}
	const int32 Under = InMouseEvent.GetCursorDelta().IsZero() ? INDEX_NONE : FindRowUnder(InMouseEvent);
	if (Under != INDEX_NONE && Under != Row)
	{
		Row = Under;
		Message = FText::GetEmpty();
		Refresh();
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply ULoadoutV6ScreenWidget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	const bool bLeft = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton;
	if (IsInGrid())
	{
		const int32 Tile = bLeft ? FindTileUnder(InMouseEvent) : INDEX_NONE;
		if (Tile == INDEX_NONE)
		{
			return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
		}
		if (IsInItems())
		{
			ItemTile = Tile;
			PressPick();
			return FReply::Handled();
		}
		if (IsInSkills())
		{
			SkillTile = Tile;
			PressPut();
			return FReply::Handled();
		}
		if (Tile != GearTile)
		{
			GearTile = Tile;
			SwapArmedTile = INDEX_NONE;
		}
		PressEquip();
		return FReply::Handled();
	}
	const int32 Under = bLeft ? FindRowUnder(InMouseEvent) : INDEX_NONE;
	if (Under == INDEX_NONE)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	Row = Under;
	PressSelect();
	return FReply::Handled();
}

static FAutoConsoleCommandWithWorldAndArgs GLoadoutV6OpenCommand(
	TEXT("wor.UI.LoadoutV6.Open"),
	TEXT("S-58: wor.UI.LoadoutV6.Open [party slot] - open Loadout v6's overview whatever wor.UI.LoadoutV6 says (LT / RT member, Up / Down entry, L3 / 6 set active, A the gear view, the Innate row's skills view or an item row's items view, Y there the skills view; Y on the overview and LB / RB open v2)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World)
	{
		const TArray<FLoadoutScreenMember> Members = WoRLoadoutScreen::BuildMembers(World);
		const int32 Slot = Args.Num() > 0 && Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : 0;
		if (!ULoadoutV6ScreenWidget::Open(World ? World->GetFirstPlayerController() : nullptr, Members.IsValidIndex(Slot) ? Members[Slot].Key : NAME_None))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV6] wor.UI.LoadoutV6.Open: not opened (use a level with a hub controller)"));
		}
	}));

#undef LOCTEXT_NAMESPACE

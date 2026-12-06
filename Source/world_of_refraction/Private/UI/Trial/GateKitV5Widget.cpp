// S-33 step 2

#include "UI/Trial/GateKitV5Widget.h"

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
#include "Engine/GameInstance.h"
#include "Equipment/Crystals/CrystalDescription.h"
#include "Equipment/EquipmentDataBase.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Party/Party.h"
#include "Player/WoRHubController.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/Trial/GateKitV5Model.h"
#include "UI/Trial/GateKitWidget.h"
#include "UI/WoRIconTable.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRGateKitV5Screen"

namespace GateKitV5ScreenStyle
{
	// TODO: Crown's look pass. Loadout v6's sizes (LoadoutV6ScreenWidget.cpp, S-58 2b-3c), the same look as BUILD.md asks.
	using namespace WoRMenuStyle;
	constexpr float ListWidth = 560.0f;
	constexpr float DetailsWidth = 480.0f;
	constexpr float PanelPadding = 24.0f;
	constexpr float RowPadding = 9.0f;
	constexpr float RowGap = 6.0f;
	constexpr float SlimRowPaddingY = RowPadding * 0.5f;
	constexpr float PieceIconInset = 2.0f;
	constexpr float ArrowGap = 4.0f;
	constexpr float ChipGap = 12.0f;
	constexpr float ChipPaddingX = 9.0f;
	constexpr float ChipPaddingY = 3.0f;
	constexpr float IconBoxSize = 48.0f;
	constexpr float PieceIconSize = 30.0f;
	constexpr float PlaceWidth = 120.0f;
	constexpr float ArrowWidth = 44.0f;
	constexpr int32 ArrowFontSize = TitleFontSize;
	constexpr int32 CellsFontSize = TitleFontSize;
	constexpr float CornerRadius = 3.0f;
	constexpr float OutlineWidth = 1.0f;
	constexpr float DividerHeight = 1.0f;
	// shortcut: fixed pools, built once (the TransBuffer gotcha); a start kit has a few rows, raise these when D-293.1 adds more
	constexpr int32 MaxListRows = 16;
	constexpr int32 MaxSetPieces = 4;
	constexpr int32 MaxSkillRows = 8;
	constexpr int32 MaxStatRows = 10;
	constexpr float StatLabelRoom = 120.0f;  // S-71: the stat label's share of a details row; the value wraps in the rest
	const TCHAR *const ArrowGlyph = TEXT("▶");
	// S-33 step 3: 1_gear.png's slot tabs and the 5-wide piece grid, at Loadout v6's gear view sizes (S-58 3c)
	constexpr int32 MaxGearTabs = 4;
	constexpr int32 GearColumns = 5;
	constexpr int32 MaxGearRows = 4;
	constexpr int32 MinGridRows = 2;
	constexpr float GearTabPaddingX = TabPaddingX * 0.5f;
	constexpr float GearTabPaddingY = TabPaddingY * 0.5f;
	constexpr float TileSize = 100.0f;
	constexpr float TileIconSize = 60.0f;
	constexpr float TileInset = 6.0f;
	constexpr float TileGap = 14.0f;
	constexpr float PictureSize = 160.0f;
	constexpr float PictureInset = PanelPadding;
	constexpr float PictureIconSize = PictureSize - 2.0f * PictureInset;
	const TCHAR *const TickGlyph = TEXT("✓");

	// the boxes the grid shows for Count pieces: whole rows, at least MinGridRows of them; none when there's nothing
	int32 GetShownTiles(int32 Count)
	{
		return Count == 0 ? 0 : FMath::Min(MaxGearRows, FMath::Max(MinGridRows, FMath::DivideAndRoundUp(Count, GearColumns))) * GearColumns;
	}

	// its own picture, else its icon; an item with neither, as the list's item rows: the stone socket, else the empty socket
	UTexture2D *GetTilePicture(const FGateKitV5Tile &Tile)
	{
		UTexture2D *Texture = Tile.Picture ? Tile.Picture : WoRIcons::Find(Tile.Icon);
		const bool bItem = Tile.Item.Type != ECrystalType::None;
		Texture = Texture || !bItem ? Texture : WoRIcons::GetStoneSocket();
		return Texture || !bItem ? Texture : WoRIcons::GetEmptySocket();
	}

	TAutoConsoleVariable<int32> CVarGateKitV5(TEXT("wor.UI.GateKitV5"), 0,
											  TEXT("S-33: 1 opens the Gate's starting equipment page as v5 (BUILD.md); 0 keeps the old row page. Default 0 until Crown's PIE pass."));

	FSlateRoundedBoxBrush MakeBox(const FLinearColor &Fill, const FLinearColor &Outline)
	{
		return FSlateRoundedBoxBrush(Fill, CornerRadius, Outline, OutlineWidth);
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

	UHorizontalBox *MakeSplitRow(UWidgetTree *Tree, UTextBlock *Left, UTextBlock *Right)
	{
		UHorizontalBox *Line = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(Line, Left)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Right->SetJustification(ETextJustify::Right);
		AddToRow(Line, Right);
		return Line;
	}
}

UGateKitV5Widget::UGateKitV5Widget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

bool UGateKitV5Widget::IsOn()
{
	return GateKitV5ScreenStyle::CVarGateKitV5.GetValueOnGameThread() > 0;
}

UGateKitV5Widget *UGateKitV5Widget::Open(APlayerController *PC)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[GateKitV5] Not opened: no AWoRHubController with a root layout"));
		return nullptr;
	}
	UGateKitV5Widget *Screen = Cast<UGateKitV5Widget>(Root->PushToMenu(UGateKitV5Widget::StaticClass()));
	if (Screen)
	{
		Screen->Load();
		UE_LOG(LogWoRUI, Log, TEXT("[GateKitV5] Opened: %d member(s)"), Screen->Members.Num());
	}
	return Screen;
}

UObject *UGateKitV5Widget::OpenStartingEquipment(APlayerController *PC)
{
	if (IsOn())
	{
		if (UGateKitV5Widget *Screen = Open(PC))
		{
			return Screen;
		}
	}
	return UGateKitWidget::Open(PC);
}

void UGateKitV5Widget::Load()
{
	Members = WoRGateKit::GatherMembers(GetWorld());
	MemberIndex = 0;
	Row = INDEX_NONE;
	RefreshData();
}

void UGateKitV5Widget::RefreshData()
{
	const FGateKitMember *Member = GetMember();
	const UGameInstance *GI = GetGameInstance();
	const UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const FClassDefaultLoadout *Kit = Member && TrialRun ? TrialRun->GetStartKit(Member->Key) : nullptr;
	// no member, no picks: the starter table needn't load
	const TOptional<FClassStarterList> List = Member ? WoRGateKit::FindStarterList(GI) : TOptional<FClassStarterList>();
	bHasList = List.IsSet();
	bSet = Kit != nullptr;
	// as UGateKitWidget::LoadMemberPick: the saved kit, else the class's first picks
	Pick = Kit ? WoRGateKit::PickFromKit(*Kit) : Member && List ? WoRGateKit::MakeDefaultPick(Member->Class, *List) : FStartKitPick();
	Pick.ExtraCells = WoRGateKit::GetExtraCells(GI);  // S-33f: the Void Market's cells
	if (Member && WoRGateKitV5::GetCellsUsed(Member->Class, Pick) > WoRGateKitV5::GetCellBudget(Member->Class, Pick))
	{
		// D-306: over its cells, show what they buy, as the run takes it (a kit saved under the old budget of 5 keeps only what fits)
		Pick = WoRGateKit::PickFromKit(UClassDefaultLoadoutData::MakeStartKit(Member->Class, Pick));
		Pick.ExtraCells = WoRGateKit::GetExtraCells(GI);
	}
	Pick.ExtraItems = WoRGateKit::GetExtraItems(GI);  // S-76: the counts show what the run brings (HoldHomeItems)
	// Q-S33 point 10, S-71 (D-297.1): a member owns its pouch and home storage; run start brings items and gems from both.
	// S-76: less what the other members' picks take from storage, so the party never picks more than it owns.
	Owned = Member ? WoRGateKit::GetOwnedItems(GetWorld(), Member->Key, Pick) : TMap<FCrystalId, int32>();
	Rows = Member ? WoRGateKitV5::BuildOverviewRows(Member->Class, Member->InnateElement, Pick, Owned) : TArray<FLoadoutV6Row>();
	if (!Rows.IsValidIndex(Row) || Rows[Row].IsHeader())
	{
		Row = Rows.IndexOfByPredicate([](const FLoadoutV6Row &Each) { return !Each.IsHeader(); });
	}
	Refresh();
}

void UGateKitV5Widget::MoveMember(int32 Delta)
{
	if (Members.Num() > 1)
	{
		MemberIndex = (MemberIndex + Delta + Members.Num()) % Members.Num();
		Row = INDEX_NONE;
		GearRow = INDEX_NONE;
		bSkills = false;
		bItems = false;
		RefreshData();
	}
}

void UGateKitV5Widget::MoveRow(int32 Delta)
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
	Refresh();
}

void UGateKitV5Widget::PressSelect()
{
	const FGateKitMember *Member = GetMember();
	const FLoadoutV6Row *Lit = GetLitRow();
	// a dim item (none left) still opens, to change it
	if (!Member || !Lit)
	{
		return;
	}
	// S-33 step 3: A on a gear entry opens its gear view (BUILD.md §1); step 4: the Innate entry, with no gear, its skills view (§2);
	// step 5: an item row or + Add item the item picker on that slot; S-33f: + Add gear the gear view of what the cells still buy
	const bool bItemRow = Lit->Kind == ELoadoutV6RowKind::Item || Lit->Kind == ELoadoutV6RowKind::AddItem;
	const bool bGear = !bItemRow && !WoRGateKitV5::BuildGearTabs(Member->Class, Pick, *Lit).IsEmpty();
	if (bItemRow || bGear || !WoRGateKitV5::BuildSkillTabs(Member->Class, Pick, *Lit).IsEmpty())
	{
		GearRow = Row;
		bItems = bItemRow;
		bSkills = !bItemRow && !bGear;
		GearTab = bItemRow ? (Lit->Kind == ELoadoutV6RowKind::Item ? Lit->Index : Pick.Items.Num()) : 0;
		GearTile = 0;
		RefreshGearTiles();
		// 2_skills.png: the first empty place is lit, so A fills it
		const int32 Empty = bSkills ? GearTabs.IndexOfByPredicate([](const FLoadoutV6GearTab &Tab) { return Tab.bEmpty; }) : INDEX_NONE;
		GearTab = Empty != INDEX_NONE ? Empty : GearTab;
		// the picker's cursor starts on the slot's own item; the gear view's on the ticked piece (S-71)
		const int32 Own = bItemRow ? GearTiles.IndexOfByPredicate([this](const FGateKitV5Tile &Tile) { return Tile.Number == GearTab + 1; })
						  : bGear  ? GearTiles.IndexOfByPredicate([](const FGateKitV5Tile &Tile) { return Tile.bInSet; })
								   : INDEX_NONE;
		GearTile = Own != INDEX_NONE ? Own : GearTile;
		UE_LOG(LogWoRUI, Log, TEXT("[GateKitV5] %s view on %s: %d tabs, %d choices"), bItems ? TEXT("Items") : bSkills ? TEXT("Skills") : TEXT("Gear"), *Lit->Name.ToString(),
			   GearTabs.Num(), GearTiles.Num());
		Refresh();
		return;
	}
	// a dim + Add gear (no cells, or a Caster's) has nothing to open
	if (Lit->Kind == ELoadoutV6RowKind::AddGear)
	{
		return;
	}
	// OBSOLETE (S-33 step 5): every row but + Add gear has its v5 view now; the old row page stays reachable here, and v5's
	// R / Y switch stays, until Crown's PIE pass of steps 3-5
	UGateKitWidget *Old = UGateKitWidget::Open(GetOwningPlayer());
	if (!Old)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[GateKitV5] Select on row %d: the old row page didn't open"), Row);
		return;
	}
	OldPage = Old;
	Old->MoveMember(MemberIndex - Old->GetMemberIndex());
	const int32 OldRow = WoRGateKitV5::GetOldRow(Member->Class, Pick, *Lit);
	Old->MoveRow(OldRow - Old->GetRow());
	UE_LOG(LogWoRUI, Log, TEXT("[GateKitV5] Select on row %d: the old row page, row %d"), Row, OldRow);
}

void UGateKitV5Widget::RefreshGearTiles()
{
	const FGateKitMember *Member = GetMember();
	if (bItems)
	{
		// the item picker needs no row: a put can add or drop the item rows under it
		GearTabs = Member ? WoRGateKitV5::BuildItemTabs(Pick) : TArray<FLoadoutV6GearTab>();
		GearTab = GearTabs.IsEmpty() ? 0 : FMath::Clamp(GearTab, 0, GearTabs.Num() - 1);
		GearTiles = Member ? WoRGateKitV5::BuildItemTiles(WoRGateKit::GetItemChoices(GetGameInstance(), Member->Key), Pick, Owned) : TArray<FGateKitV5Tile>();
		ClampGearTiles();
		return;
	}
	const TOptional<FClassStarterList> List = Member ? WoRGateKit::FindStarterList(GetGameInstance()) : TOptional<FClassStarterList>();
	const FLoadoutV6Row *Entry = Rows.IsValidIndex(GearRow) ? &Rows[GearRow] : nullptr;
	if (!Member || !Entry)
	{
		GearTabs.Reset();
	}
	else
	{
		GearTabs = bSkills ? WoRGateKitV5::BuildSkillTabs(Member->Class, Pick, *Entry) : WoRGateKitV5::BuildGearTabs(Member->Class, Pick, *Entry);
	}
	GearTab = GearTabs.IsEmpty() ? 0 : FMath::Clamp(GearTab, 0, GearTabs.Num() - 1);
	if (!List || !GearTabs.IsValidIndex(GearTab))
	{
		GearTiles.Reset();
	}
	else
	{
		// the skills view lists the set's whole choice on every place tab; the gear view the lit slot's
		GearTiles = bSkills ? WoRGateKitV5::BuildSkillTiles(Member->Class, *List, Pick, *Entry)
							: WoRGateKitV5::BuildGearTiles(Member->Class, *List, Pick, *Entry, GearTabs[GearTab].Slot, Owned);
	}
	ClampGearTiles();
}

void UGateKitV5Widget::ClampGearTiles()
{
	// the cursor and A only reach pieces the grid draws
	const int32 MaxTiles = GateKitV5ScreenStyle::MaxGearRows * GateKitV5ScreenStyle::GearColumns;
	UE_CLOG(GearTiles.Num() > MaxTiles, LogWoRUI, Warning, TEXT("[GateKitV5] %d choices, the grid shows %d"), GearTiles.Num(), MaxTiles);
	GearTiles.SetNum(FMath::Min(GearTiles.Num(), MaxTiles));
	GearTile = GearTiles.IsEmpty() ? 0 : FMath::Clamp(GearTile, 0, GearTiles.Num() - 1);
}

void UGateKitV5Widget::MoveGearTab(int32 Delta)
{
	if (!IsInSet() || GearTabs.Num() < 2)
	{
		return;
	}
	GearTab = (GearTab + Delta + GearTabs.Num()) % GearTabs.Num();
	// the skills view and the item picker keep the cursor: their grid is the same on every place tab
	GearTile = IsNumbered() ? GearTile : 0;
	RefreshGearTiles();
	// S-73 (S-71 point 8): the gear view's cursor lands on the new tab's ticked piece, as when the view opens
	const int32 Ticked = IsNumbered() ? INDEX_NONE : GearTiles.IndexOfByPredicate([](const FGateKitV5Tile &Tile) { return Tile.bInSet; });
	GearTile = Ticked != INDEX_NONE ? Ticked : GearTile;
	Refresh();
}

bool UGateKitV5Widget::HasGearView() const
{
	const FGateKitMember *Member = GetMember();
	return Member && Rows.IsValidIndex(GearRow) && !WoRGateKitV5::BuildGearTabs(Member->Class, Pick, Rows[GearRow]).IsEmpty();
}

bool UGateKitV5Widget::HasSkillsView() const
{
	const FGateKitMember *Member = GetMember();
	return Member && Rows.IsValidIndex(GearRow) && !WoRGateKitV5::BuildSkillTabs(Member->Class, Pick, Rows[GearRow]).IsEmpty();
}

int32 UGateKitV5Widget::GetTargetPlace() const
{
	// a lit empty place past the filled ones takes the skill next in line (the saved kit keeps no gaps)
	const int32 FirstEmpty = GearTabs.IndexOfByPredicate([](const FLoadoutV6GearTab &Tab) { return Tab.bEmpty; });
	return GearTabs.IsValidIndex(GearTab) && GearTabs[GearTab].bEmpty && FirstEmpty != INDEX_NONE ? FMath::Min(GearTab, FirstEmpty) : GearTab;
}

void UGateKitV5Widget::FlipSkills()
{
	if (!IsInSet() || bItems || !(bSkills ? HasGearView() : HasSkillsView()))
	{
		return;
	}
	bSkills = !bSkills;
	GearTab = 0;
	GearTile = 0;
	RefreshGearTiles();
	// 2_skills.png: the first empty place is lit, so A fills it
	const int32 Empty = bSkills ? GearTabs.IndexOfByPredicate([](const FLoadoutV6GearTab &Tab) { return Tab.bEmpty; }) : INDEX_NONE;
	GearTab = Empty != INDEX_NONE ? Empty : GearTab;
	Refresh();
}

void UGateKitV5Widget::MoveGearTile(int32 DeltaX, int32 DeltaY)
{
	using namespace GateKitV5ScreenStyle;
	if (!IsInSet() || GearTiles.IsEmpty())
	{
		return;
	}
	// arrows stay on the grid: Left / Right step, Up / Down a whole row (as Loadout v6's grid)
	GearTile = FMath::Clamp(GearTile + DeltaX + DeltaY * GearColumns, 0, GearTiles.Num() - 1);
	Refresh();
}

void UGateKitV5Widget::PressPut()
{
	const FGateKitMember *Member = IsInSet() ? GetMember() : nullptr;
	if (!Member || !GearTiles.IsValidIndex(GearTile) || !GearTabs.IsValidIndex(GearTab))
	{
		return;
	}
	bool bPut = false;
	// S-33f: a set bought on + Add gear, or one taken out with A on its ticked piece, changes the entries: back to the overview
	const FGateKitV5Tile Put = GearTiles[GearTile];
	const bool bNewSet = !bItems && !bSkills && Rows.IsValidIndex(GearRow) && Rows[GearRow].Kind == ELoadoutV6RowKind::AddGear;
	// S-33f step 2: a ticked off hand or crystal comes out alone, the set and the view stay
	const bool bSetsChange = bNewSet || (!bItems && !bSkills && Put.bInSet && WoRGateKitV5::TakesSetOut(GearTabs[GearTab].Slot));
	if (bItems)
	{
		bPut = WoRGateKitV5::PutItem(Pick, GetTargetPlace(), GearTiles[GearTile]);
	}
	else
	{
		const TOptional<FClassStarterList> List = WoRGateKit::FindStarterList(GetGameInstance());
		if (!List || !Rows.IsValidIndex(GearRow))
		{
			return;
		}
		bPut = bSkills ? WoRGateKitV5::PutSkill(Pick, Member->Class, Rows[GearRow], GetTargetPlace(), GearTiles[GearTile])
					   : WoRGateKitV5::PutPiece(Pick, Member->Class, *List, Rows[GearRow], GearTabs[GearTab].Slot, GearTiles[GearTile]);
	}
	if (!bPut)
	{
		return;
	}
	// saved at once, as the old row page (BUILD.md: saving stays immediate)
	WoRGateKit::Save(GetGameInstance(), *Member, Pick);
	UE_LOG(LogWoRUI, Log, TEXT("[GateKitV5] %s: %s %s in %s"), *Member->Key.ToString(), bSetsChange && !bNewSet ? TEXT("took out the set of") : TEXT("put"),
		   *Put.Name.ToString(), *GearTabs[GearTab].Label.ToString());
	RefreshData();
	if (bSetsChange)
	{
		// the new set lit (a weapon set is listed after any other, before the rings; a ring last among the entries); after a take out, the set above it
		const bool bAbove = !bNewSet && Rows.IsValidIndex(Row - 1) && Rows[Row - 1].Kind == ELoadoutV6RowKind::Entry;
		const int32 NewRow = !bNewSet ? (bAbove ? Row - 1 : INDEX_NONE)
							 : Cast<UWeaponData>(Put.Piece) ? Rows.FindLastByPredicate([](const FLoadoutV6Row &Each) { return WoRGateKitV5::IsWeaponEntry(Each); })
															: Rows.FindLastByPredicate([](const FLoadoutV6Row &Each) { return Each.Kind == ELoadoutV6RowKind::Entry; });
		Row = NewRow != INDEX_NONE ? NewRow : Row;
		LeaveGear();
		return;
	}
	RefreshGearTiles();
	Refresh();
}

void UGateKitV5Widget::LeaveGear()
{
	GearRow = INDEX_NONE;
	bSkills = false;
	bItems = false;
	GearTabs.Reset();
	GearTiles.Reset();
	Refresh();
}

bool UGateKitV5Widget::NativeOnHandleBackAction()
{
	if (IsInSet())
	{
		LeaveGear();
		return true;
	}
	return Super::NativeOnHandleBackAction();
}

TSharedRef<SWidget> UGateKitV5Widget::RebuildWidget()
{
	using namespace GateKitV5ScreenStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
		Screen->SetBrushColor(ScreenColor);
		Screen->SetPadding(FMargin(ScreenPadding));
		WidgetTree->RootWidget = Screen;
		UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Screen->SetContent(Main);

		// BUILD.md §0 top: member tabs (Q / E), "Starting equipment", the class; the saved line top right
		UHorizontalBox *MemberRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(MemberRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabPrev", "{TabPrev}")), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
		for (int32 Index = 0; Index < PartyConstants::MAX_PARTY_MEMBERS; ++Index)
		{
			UTextBlock *Label = nullptr;
			MemberTabs.Add(MakeTab(WidgetTree, Label));
			MemberTabLabels.Add(Label);
			AddToRow(MemberRow, MemberTabs.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
		}
		AddToRow(MemberRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabNext", "{TabNext}")), FMargin(TabGap, 0.0f, 0.0f, 0.0f));
		SavedText = MakeText(WidgetTree, SmallFontSize, GoodColor, true);
		SavedText->SetJustification(ETextJustify::Right);
		AddToRow(MemberRow, SavedText, FMargin(SectionGap, 0.0f, 0.0f, 0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToColumn(Main, MemberRow);
		UHorizontalBox *TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock *Title = MakeText(WidgetTree, TitleFontSize, TextColor, true);
		Title->SetText(LOCTEXT("Title", "Starting equipment"));
		AddToRow(TitleRow, Title, FMargin(0.0f, 0.0f, SectionGap, 0.0f), VAlign_Bottom);
		ClassText = MakeText(WidgetTree, NameFontSize, DimColor);
		AddToRow(TitleRow, ClassText, FMargin(0.0f), VAlign_Bottom);
		AddToColumn(Main, TitleRow, FMargin(0.0f, SectionGap, 0.0f, SectionGap));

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
			UTextBlock *Sub = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
			AddToColumn(Words, Name);
			AddToColumn(Words, Sub);
			AddToRow(Line, Words)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *ChipLabel = MakeText(WidgetTree, SmallFontSize, DimColor, true);
			ChipLabel->SetText(LOCTEXT("CellsLabel", "Cells"));
			AddToRow(Line, ChipLabel, FMargin(ChipGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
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
			if (UScrollBoxSlot *BoxSlot = Cast<UScrollBoxSlot>(Box->Slot))
			{
				BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, RowGap));
			}
			RowBoxes.Add(Box);
			RowFrames.Add(Frame);
			RowIconBoxes.Add(SizedIconBox);
			RowIcons.Add(Icon);
			RowNames.Add(Name);
			RowLines.Add(Sub);
			RowChipLabels.Add(ChipLabel);
			RowChipBoxes.Add(ChipBox);
			RowChips.Add(Chip);
			RowArrows.Add(Pointer);
		}
		AddToRow(Body, MakeSized(WidgetTree, ListWidth, 0.0f, ListBox), FMargin(0.0f), VAlign_Fill);

		// BUILD.md §0 middle, "In this set": the pieces, then "Skills n / m" and the numbered rows
		UVerticalBox *SetColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		SetTitle = MakeText(WidgetTree, RowFontSize, TextColor, true);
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
		// S-33 step 3 (1_gear.png): the set's name, the slot tabs (LB / RB), the starter choices 5 wide, the hint; shown instead of the set
		UVerticalBox *GearColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		GearTitle = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(GearColumn, GearTitle, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		UHorizontalBox *GearTabRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(GearTabRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyGearPrev", "{TabPrev}")), FMargin(0.0f, 0.0f, TabGap, 0.0f), VAlign_Center);
		for (int32 Index = 0; Index < MaxGearTabs; ++Index)
		{
			UTextBlock *Label = nullptr;
			GearTabBoxes.Add(MakeTab(WidgetTree, Label));
			GearTabBoxes.Last()->SetPadding(FMargin(GearTabPaddingX, GearTabPaddingY));
			FSlateFontInfo TabFont = Label->GetFont();
			TabFont.Size = SmallFontSize;
			Label->SetFont(TabFont);
			GearTabLabels.Add(Label);
			AddToRow(GearTabRow, GearTabBoxes.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
		}
		AddToRow(GearTabRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyGearNext", "{TabNext}")), FMargin(0.0f), VAlign_Center);
		AddToColumn(GearColumn, GearTabRow, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		for (int32 GridRow = 0; GridRow < MaxGearRows; ++GridRow)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			for (int32 Column = 0; Column < GearColumns; ++Column)
			{
				UOverlay *Layers = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
				UImage *Icon = MakeIcon(WidgetTree, TileIconSize);
				UOverlaySlot *IconSlot = Layers->AddChildToOverlay(MakeSized(WidgetTree, TileIconSize, TileIconSize, Icon));
				IconSlot->SetHorizontalAlignment(HAlign_Center);
				IconSlot->SetVerticalAlignment(VAlign_Center);
				UTextBlock *Tier = MakeText(WidgetTree, SmallFontSize, DimColor, true);
				UOverlaySlot *TierSlot = Layers->AddChildToOverlay(Tier);
				TierSlot->SetHorizontalAlignment(HAlign_Left);
				TierSlot->SetVerticalAlignment(VAlign_Bottom);
				UTextBlock *Tick = MakeText(WidgetTree, LineFontSize, CyanColor, true);
				Tick->SetText(FText::AsCultureInvariant(TickGlyph));
				UOverlaySlot *TickSlot = Layers->AddChildToOverlay(Tick);
				TickSlot->SetHorizontalAlignment(HAlign_Left);
				TickSlot->SetVerticalAlignment(VAlign_Top);
				// not MakeBorder: its top alignment would go into the content slot, and the tile's layers must fill it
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
			}
			AddToColumn(GearColumn, Line, FMargin(0.0f, 0.0f, 0.0f, TileGap));
			GearGridRows.Add(Line);
		}
		GearEmpty = MakeWrappedText(WidgetTree, LineFontSize, OffColor);
		AddToColumn(GearColumn, GearEmpty);
		GearHintText = MakeHintText(WidgetTree, SmallFontSize, DimColor);
		GearHintText->SetAutoWrapText(true);
		AddToColumn(GearColumn, GearHintText, FMargin(0.0f, LineGap, 0.0f, 0.0f));

		UVerticalBox *Middle = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddToColumn(Middle, SetColumn);
		AddToColumn(Middle, GearColumn);
		SetPanel = SetColumn;
		GearPanel = GearColumn;
		UBorder *MiddleBox = MakeBorder(WidgetTree, PanelColor, OffColor, FMargin(PanelPadding), Middle);
		MiddleBox->SetVerticalAlignment(VAlign_Fill);
		AddToRow(Body, MiddleBox, FMargin(SectionGap, 0.0f), VAlign_Fill)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		// BUILD.md §0 right: the set's name, "kind · element", its numbers
		UVerticalBox *DetailColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		DetailTitle = MakeWrappedText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(DetailColumn, DetailTitle);
		DetailSub = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(DetailColumn, DetailSub, FMargin(0.0f, RowGap, 0.0f, SectionGap));
		// S-33 step 3: the gear view's picture of the piece under the cursor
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
			// S-71: a long value (Rally's Effect) wraps inside the panel instead of running past it
			Value->SetWrapTextAt(DetailsWidth - 2.0f * PanelPadding - StatLabelRoom);
			Value->SetJustification(ETextJustify::Right);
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
		AddToRow(Body, MakeSized(WidgetTree, DetailsWidth, 0.0f, MakeBorder(WidgetTree, PanelColor, CyanColor, FMargin(PanelPadding), DetailColumn)),
				 FMargin(0.0f), VAlign_Fill);
		AddToColumn(Main, Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		HintsBar = MakeHintBar(WidgetTree);
		AddToColumn(Main, HintsBar)->SetHorizontalAlignment(HAlign_Right);
	}
	TSharedRef<SWidget> Built = Super::RebuildWidget();
	Refresh();
	return Built;
}

void UGateKitV5Widget::NativeOnActivated()
{
	Super::NativeOnActivated();
	// back from the old page: stay on the member it was left on (Q / E there)
	if (const UGateKitWidget *Old = OldPage.Get(); Old && Members.IsValidIndex(Old->GetMemberIndex()))
	{
		MemberIndex = Old->GetMemberIndex();
	}
	OldPage.Reset();
	if (!Members.IsEmpty())
	{
		RefreshData();
	}
}

UWidget *UGateKitV5Widget::NativeGetDesiredFocusTarget() const
{
	return const_cast<UGateKitV5Widget *>(this);
}

void UGateKitV5Widget::Refresh()
{
	if (!SavedText)
	{
		return;
	}
	using namespace GateKitV5ScreenStyle;
	RefreshHeader();
	RefreshList();
	SetShown(SetPanel, !IsInSet());
	SetShown(GearPanel, IsInSet());
	// BUILD.md §1-2: Y flips between the set's gear and skills views where it has both (a ring has no skills yet, the Innate entry no gear)
	const FText Hints = IsInItems()	   ? LOCTEXT("ItemsHints", "{Tabs}  Item slot        ←→↑↓  Item        {Confirm}  Put in        {Back}  Back")
					  : IsInSkills() ? (HasGearView() ? LOCTEXT("SkillsGearHints", "{Tabs}  Skill slot        ←→↑↓  Skill        {Confirm}  Put in        {Second}  Gear        {Back}  Back")
													  : LOCTEXT("SkillsHints", "{Tabs}  Skill slot        ←→↑↓  Skill        {Confirm}  Put in        {Back}  Back"))
					  : IsInGear() ? (HasSkillsView() ? LOCTEXT("GearSkillsHints", "{Tabs}  Slot        ←→↑↓  Piece        {Confirm}  Put in        {Second}  Skills        {Back}  Back")
													  : LOCTEXT("GearHints", "{Tabs}  Slot        ←→↑↓  Piece        {Confirm}  Put in        {Back}  Back"))
								   : LOCTEXT("Hints", "{Tabs}  Member        Up / Down  Entry        {Confirm}  Select        {Back}  Back");
	WoRKeyHints::SetHint(HintsBar, Hints);
	if (IsInSet())
	{
		RefreshGear();
		RefreshGearDetails();
		return;
	}
	const FGateKitMember *Member = GetMember();
	const FLoadoutV6Row *Lit = GetLitRow();
	const bool bSetRow = Member && Lit && (Lit->Kind == ELoadoutV6RowKind::Entry || Lit->Kind == ELoadoutV6RowKind::Innate);
	const FLoadoutV6SetView View = bSetRow ? WoRGateKitV5::BuildSetView(Member->Class, Member->InnateElement, Pick, *Lit) : FLoadoutV6SetView();
	RefreshSet(bSetRow ? &View : nullptr);
	RefreshDetails(bSetRow ? &View : nullptr);
}

void UGateKitV5Widget::RefreshHeader()
{
	using namespace GateKitV5ScreenStyle;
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
	const FGateKitMember *Member = GetMember();
	ClassText->SetText(Member ? WoRGameNames::GetCharacterClassName(Member->Class) : LOCTEXT("NoMembers", "No party members"));
	// BUILD.md §0: green when set, amber when the class's own equipment is used
	SavedText->SetText(!bHasList ? LOCTEXT("NoList", "No starter list yet: trials start on the class equipment.")
					   : bSet	 ? LOCTEXT("Saved", "Saved: every trial starts with this.")
								 : LOCTEXT("NotSet", "Not set: trials start on the class equipment."));
	SavedText->SetColorAndOpacity(FSlateColor(bSet ? GoodColor : WarnColor));
}

void UGateKitV5Widget::RefreshList()
{
	using namespace GateKitV5ScreenStyle;
	UE_CLOG(Rows.Num() > RowBoxes.Num(), LogWoRUI, Warning, TEXT("[GateKitV5] %d rows, the list shows %d"), Rows.Num(), RowBoxes.Num());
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
		// as Loadout v6: an item with no picture of its own shows its effect's, else the stone socket, else the empty socket
		UTexture2D *Texture = WoRIcons::Find(Each->Icon);
		Texture = Texture ? Texture : WoRIcons::Find(Each->FallbackIcon);
		Texture = Texture || Each->Kind != ELoadoutV6RowKind::Item ? Texture : WoRIcons::GetStoneSocket();
		Texture = Texture || Each->Kind != ELoadoutV6RowKind::Item ? Texture : WoRIcons::GetEmptySocket();
		const bool bIcon = !bHeader && !bAdd && SetIcon(RowIcons[Index], Texture);
		const bool bIconBox = Each->Kind == ELoadoutV6RowKind::Entry || Each->Kind == ELoadoutV6RowKind::Innate || Each->Kind == ELoadoutV6RowKind::Item;
		SetShown(RowIconBoxes[Index], !bHeader && !bAdd && (bIcon || bIconBox));
		RowNames[Index]->SetText(Each->Name);
		RowNames[Index]->SetColorAndOpacity(FSlateColor(bHeader ? DimColor : Each->bDim ? OffColor : TextColor));
		RowLines[Index]->SetText(bHeader ? FText::GetEmpty() : Each->Line);
		SetShown(RowLines[Index], !bHeader && !Each->Line.IsEmpty());
		RowChips[Index]->SetText(Each->Chip);
		RowChips[Index]->SetColorAndOpacity(FSlateColor(bHeader ? DimColor : TextColor));
		FSlateFontInfo ChipFont = RowChips[Index]->GetFont();
		ChipFont.Size = Each->Kind == ELoadoutV6RowKind::GearHeader ? CellsFontSize : SmallFontSize;
		RowChips[Index]->SetFont(ChipFont);
		SetShown(RowChipLabels[Index], Each->Kind == ELoadoutV6RowKind::GearHeader);
		RowChipBoxes[Index]->SetBrush(bHeader ? MakeBox(FLinearColor::Transparent, FLinearColor::Transparent) : MakeBox(ScreenColor, TextColor));
		SetShown(RowChipBoxes[Index], !Each->Chip.IsEmpty());
		RowArrows[Index]->SetVisibility(bLit ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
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

void UGateKitV5Widget::RefreshSet(const FLoadoutV6SetView *View)
{
	using namespace GateKitV5ScreenStyle;
	const FLoadoutV6Row *Lit = GetLitRow();
	// 5_refractor.png: the Innate entry has no "In this set" header, only its Skills
	SetShown(SetTitle, View && Lit && Lit->Kind != ELoadoutV6RowKind::Innate);
	const TArray<FLoadoutV6SetPiece> NoPieces;
	const TArray<FLoadoutV6SetPiece> &Pieces = View ? View->Pieces : NoPieces;
	UE_CLOG(Pieces.Num() > PieceFrames.Num(), LogWoRUI, Warning, TEXT("[GateKitV5] %d pieces, the set shows %d"), Pieces.Num(), PieceFrames.Num());
	// shortcut: as Loadout v6, a filled place shows the entry's icon until pieces carry their own
	UTexture2D *EntryIcon = View && Lit ? WoRIcons::Find(Lit->Icon) : nullptr;
	for (int32 Index = 0; Index < PieceFrames.Num(); ++Index)
	{
		const FLoadoutV6SetPiece *Piece = Pieces.IsValidIndex(Index) ? &Pieces[Index] : nullptr;
		SetShown(PieceFrames[Index], Piece != nullptr);
		if (!Piece)
		{
			continue;
		}
		UTexture2D *OwnIcon = WoRIcons::Find(Piece->Icon);
		const bool bIcon = !Piece->bEmpty && SetIcon(PieceIcons[Index], OwnIcon ? OwnIcon : EntryIcon);
		SetShown(PiecePluses[Index], Piece->bEmpty);
		SetShown(PieceIcons[Index], bIcon);
		PieceFrames[Index]->SetBrush(MakeBox(Piece->bEmpty ? FLinearColor::Transparent : PlateColor, OffColor));
		PiecePlaces[Index]->SetText(Piece->bEmpty ? FText::GetEmpty() : Piece->Place);
		PieceNames[Index]->SetText(Piece->bEmpty ? FText::Format(LOCTEXT("PieceEmptyLine", "{0} empty"), Piece->Place) : Piece->Name);
		PieceNames[Index]->SetColorAndOpacity(FSlateColor(Piece->bEmpty ? OffColor : TextColor));
	}

	const bool bHasSkills = View && View->SkillsTotal > 0;
	SetShown(SkillsHeader, bHasSkills);
	SkillsCount->SetText(bHasSkills ? FText::Format(LOCTEXT("SkillsCount", "{0} / {1}"), View->SkillsFilled, View->SkillsTotal) : FText::GetEmpty());
	const int32 SkillCount = bHasSkills ? View->Skills.Num() : 0;
	const bool bEmptyLine = bHasSkills && !View->EmptySlotsLine.IsEmpty();
	UE_CLOG(SkillCount + (bEmptyLine ? 1 : 0) > SkillFrames.Num(), LogWoRUI, Warning, TEXT("[GateKitV5] %d skill rows, the set shows %d"), SkillCount, SkillFrames.Num());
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
		SkillNumbers[Index]->SetText(FText::AsNumber(Skill ? Skill->Number : View->FirstEmptyNumber));
		SkillNumbers[Index]->SetColorAndOpacity(FSlateColor(bEmpty ? OffColor : TextColor));
		SkillNames[Index]->SetText(Skill ? Skill->Name : View->EmptySlotsLine);
		SkillNames[Index]->SetColorAndOpacity(FSlateColor(bEmpty ? OffColor : TextColor));
		SkillSources[Index]->SetText(Skill ? Skill->Source : FText::GetEmpty());
		SkillCosts[Index]->SetText(Skill ? FText::Format(LOCTEXT("SkillCost", "{0} EP"), Skill->EnergyCost) : FText::GetEmpty());
	}
}

void UGateKitV5Widget::RefreshDetails(const FLoadoutV6SetView *View)
{
	using namespace GateKitV5ScreenStyle;
	const FLoadoutV6Row *Lit = GetLitRow();
	FText Hint;
	if (Lit && Lit->Kind == ELoadoutV6RowKind::AddGear)
	{
		Hint = Lit->bDim ? FText::GetEmpty() : LOCTEXT("HintAddGear", "{Confirm}: buy starting gear with your cells.");
	}
	else if (Lit)
	{
		Hint = View												   ? LOCTEXT("HintEntry", "{Confirm}: change its pieces and skills.")
			   : Lit->Kind == ELoadoutV6RowKind::Item || Lit->Kind == ELoadoutV6RowKind::AddItem ? LOCTEXT("HintItem", "{Confirm}: change the items you start with.")
																								  : FText::GetEmpty();
	}
	const TArray<FLoadoutV6Stat> NoStats;
	const TArray<FLoadoutV6Stat> &Stats = View ? View->Stats : NoStats;
	UE_CLOG(Stats.Num() > StatRows.Num(), LogWoRUI, Warning, TEXT("[GateKitV5] %d stats, the panel shows %d"), Stats.Num(), StatRows.Num());
	DetailTitle->SetText(Lit ? Lit->Name : FText::GetEmpty());
	DetailSub->SetText(Lit ? Lit->Line : FText::GetEmpty());
	SetShown(DetailSub, Lit && !Lit->Line.IsEmpty());
	for (int32 Index = 0; Index < StatRows.Num(); ++Index)
	{
		SetShown(StatRows[Index], Stats.IsValidIndex(Index));
		StatLabels[Index]->SetText(Stats.IsValidIndex(Index) ? Stats[Index].Label : FText::GetEmpty());
		StatValues[Index]->SetText(Stats.IsValidIndex(Index) ? Stats[Index].Value : FText::GetEmpty());
	}
	SetShown(DetailPictureBox, false);  // the gear view shows it
	SetShown(DetailDivider, !Hint.IsEmpty());
	WoRKeyHints::SetHint(DetailHint, Hint);
	SetShown(DetailHint, !Hint.IsEmpty());
}

void UGateKitV5Widget::RefreshGear()
{
	using namespace GateKitV5ScreenStyle;
	GearTitle->SetText(bItems ? FText::Format(LOCTEXT("ItemsTitle", "Starting items  ·  {0} of {1} slots"), Pick.Items.Num(), GearTabs.Num())
				: Rows.IsValidIndex(GearRow) ? Rows[GearRow].Name
											 : FText::GetEmpty());
	for (int32 Index = 0; Index < GearTabBoxes.Num(); ++Index)
	{
		const FLoadoutV6GearTab *Tab = GearTabs.IsValidIndex(Index) ? &GearTabs[Index] : nullptr;
		SetShown(GearTabBoxes[Index], Tab != nullptr);
		if (!Tab)
		{
			continue;
		}
		const bool bLit = Index == GearTab;
		GearTabLabels[Index]->SetText(Tab->Label);
		GearTabBoxes[Index]->SetBrushColor(bLit ? FocusColor : PlateColor);
		// an empty slot's tab dim (BUILD.md §1)
		GearTabLabels[Index]->SetColorAndOpacity(FSlateColor(bLit ? TextColor : Tab->bEmpty ? OffColor : DimColor));
	}
	const int32 Shown = GetShownTiles(GearTiles.Num());
	for (int32 GridRow = 0; GridRow < GearGridRows.Num(); ++GridRow)
	{
		SetShown(GearGridRows[GridRow], GridRow * GearColumns < Shown);
	}
	for (int32 Index = 0; Index < TileBoxes.Num(); ++Index)
	{
		const FGateKitV5Tile *Tile = GearTiles.IsValidIndex(Index) ? &GearTiles[Index] : nullptr;
		// boxes past the last choice stay as dim empty places, as 1_gear.png
		TileBoxes[Index]->SetVisibility(Index < Shown ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
		const bool bLit = Tile && Index == GearTile;
		TileFrames[Index]->SetBrush(bLit ? MakeBox(FocusColor, CyanColor) : MakeBox(Tile ? PlateColor : FLinearColor::Transparent, OffColor));
		SetShown(TileIcons[Index], Tile && SetIcon(TileIcons[Index], GetTilePicture(*Tile)));
		TileTiers[Index]->SetText(Tile ? WoRGameNames::GetTierLetter(Tile->Tier) : FText::GetEmpty());
		// the gear view ticks the piece in the set; the skills view and item picker number each placed one (2_skills.png)
		TileTicks[Index]->SetText(IsNumbered() && Tile ? FText::AsNumber(Tile->Number) : FText::AsCultureInvariant(TickGlyph));
		SetShown(TileTicks[Index], Tile && (IsNumbered() ? Tile->Number > 0 : Tile->bInSet));
	}
	const bool bEmptyTab = GearTiles.IsEmpty();
	SetShown(GearEmpty, bEmptyTab);
	GearEmpty->SetText(bItems	 ? LOCTEXT("ItemsEmpty", "No fight items in your inventory: find some in a run and bring them home.")
					   : bSkills ? LOCTEXT("SkillsEmpty", "No starting skills for this set.")
					   : GearTabs.IsValidIndex(GearTab) && GearTabs[GearTab].Slot == ELoadoutV6GearSlot::Augment1 && Rows.IsValidIndex(GearRow) &&
							   WoRGateKitV5::IsWeaponEntry(Rows[GearRow])
						   ? LOCTEXT("GemsEmpty", "You own no gem this weapon takes: find one in a run. The set goes without one.")
						   : LOCTEXT("GearEmpty", "Nothing to pick for this place yet."));
	FText Hint;
	if (!bEmptyTab && IsNumbered() && GearTabs.IsValidIndex(GearTab))
	{
		// 2_skills.png: "Skill 4 is empty. A puts the skill here; on a numbered one, A swaps it in."
		const FLoadoutV6GearTab &Place = GearTabs[GetTargetPlace()];
		FFormatNamedArguments Args;
		Args.Add(TEXT("Place"), Place.Label);
		Hint = bItems ? (Place.bEmpty ? FText::Format(LOCTEXT("ItemsHintEmpty", "{Place} is empty. {Confirm} puts the item there. Saved at once."), Args)
									  : FText::Format(LOCTEXT("ItemsHintFull", "{Confirm} puts the item in as {Place}; on {Place}'s own, {Confirm} takes it out; on another numbered one, {Confirm} swaps the slots. Saved at once."), Args))
			   : Place.bEmpty ? FText::Format(LOCTEXT("SkillsHintEmpty", "{Place} is empty. {Confirm} puts the skill there. Saved at once."), Args)
							  : FText::Format(LOCTEXT("SkillsHintFull", "{Confirm} puts the skill in as {Place}; on a numbered one, {Confirm} swaps it in. Saved at once."), Args);
	}
	else if (!bEmptyTab)
	{
		const FGateKitMember *Member = GetMember();
		const FLoadoutV6Row *Set = Rows.IsValidIndex(GearRow) ? &Rows[GearRow] : nullptr;
		// S-33f: + Add gear buys a new set; A on the ticked piece takes the set out (never the class's own); step 2: on an off hand or
		// crystal tab, just that piece
		const bool bSetTab = GearTabs.IsValidIndex(GearTab) && WoRGateKitV5::TakesSetOut(GearTabs[GearTab].Slot);
		Hint = Set && Set->Kind == ELoadoutV6RowKind::AddGear ? LOCTEXT("GearHintAdd", "{Confirm} buys the piece as a new set with your cells. Saved at once.")
			   : !bSetTab ? LOCTEXT("GearHintPiece", "{Confirm} puts the piece in; on the ticked one, {Confirm} takes it out. Saved at once.")
			   : Member && Set && WoRGateKitV5::CanTakeOut(Member->Class, Pick, *Set)
				   ? LOCTEXT("GearHintTakeOut", "{Confirm} puts the piece in; on the ticked one, {Confirm} takes the set out and frees its cells. Saved at once.")
				   : LOCTEXT("GearHint", "{Confirm} puts the piece in; the ticked one is in the set. Saved at once.");
	}
	WoRKeyHints::SetHint(GearHintText, Hint);
	SetShown(GearHintText, !Hint.IsEmpty());
}

void UGateKitV5Widget::RefreshGearDetails()
{
	using namespace GateKitV5ScreenStyle;
	const FGateKitMember *Member = GetMember();
	const FGateKitV5Tile *Tile = GearTiles.IsValidIndex(GearTile) ? &GearTiles[GearTile] : nullptr;
	const FText SlotName = GearTabs.IsValidIndex(GearTab) ? GearTabs[GearTab].Label : FText::GetEmpty();
	// BUILD.md §1 right: the piece under the cursor: name, tier, slot · type, picture, Power, Scaling, Speed, Cells, blurb
	DetailTitle->SetText(Tile ? Tile->Name : SlotName);
	// §2 right: a skill's "F  ·  Skill · from Arming Sword"
	const FText SkillSub = Tile ? FText::Join(LOCTEXT("SkillSubJoin", "  ·  "), TArray<FText>{WoRGameNames::GetTierLetter(Tile->Tier), Tile->KindLine}) : FText::GetEmpty();
	DetailSub->SetText(!Tile ? FText::GetEmpty() : IsNumbered() ? SkillSub : WoRGateKitV5::GetTileSubLine(*Tile, SlotName));
	SetShown(DetailSub, Tile != nullptr);
	SetShown(DetailPictureBox, Tile && SetIcon(DetailPicture, GetTilePicture(*Tile)));
	const TArray<FLoadoutV6Stat> Stats = !Tile || !Member ? TArray<FLoadoutV6Stat>()
										 : bItems		  ? WoRGateKitV5::BuildItemStats(*Tile, Owned, Pick.ExtraItems)
										 : bSkills		  ? WoRGateKitV5::BuildSkillStats(*Tile)
														  : WoRGateKitV5::BuildTileStats(Member->Class, *Tile, GearTabs.IsValidIndex(GearTab) ? GearTabs[GearTab].Slot : ELoadoutV6GearSlot::MainHand);
	for (int32 Index = 0; Index < StatRows.Num(); ++Index)
	{
		SetShown(StatRows[Index], Stats.IsValidIndex(Index));
		StatLabels[Index]->SetText(Stats.IsValidIndex(Index) ? Stats[Index].Label : FText::GetEmpty());
		StatValues[Index]->SetText(Stats.IsValidIndex(Index) ? Stats[Index].Value : FText::GetEmpty());
	}
	// the blurb: the piece's or skill's description; a place with no choices says when it comes; a skill adds what A does (2_skills.png)
	// an item's blurb is its effect (CrystalDescription, as the inventory)
	const FText Description = !Tile			 ? FText::GetEmpty()
							  : Tile->Item.Type != ECrystalType::None ? CrystalDescription::GetItemEffectText(Tile->Item)
							  : Tile->Skill ? FText::FromString(Tile->Skill->Description)
							  : Tile->Piece ? FText::FromString(Tile->Piece->Description)
											 : FText::GetEmpty();
	TArray<FText> Notes;
	if (!Description.IsEmpty())
	{
		Notes.Add(WoRKeyHints::Literal(Description));
	}
	// what A does (as WoRGateKitV5::PutSkill / PutItem): an empty place takes a new one; a filled one takes any, a numbered one swapping;
	// an item in the lit slot comes out
	const int32 Target = IsNumbered() ? GetTargetPlace() : INDEX_NONE;
	if (Tile && GearTabs.IsValidIndex(Target) && !(GearTabs[Target].bEmpty && Tile->Number > 0) && (bItems || Tile->Number != Target + 1))
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("Place"), GearTabs[Target].Label);
		Notes.Add(Tile->Number == Target + 1 ? LOCTEXT("ItemTakeOut", "{Confirm}: take it out")
				  : Tile->Number > 0		 ? FText::Format(LOCTEXT("SkillSwap", "{Confirm}: swap it into {Place}"), Args)
											 : FText::Format(LOCTEXT("SkillPut", "{Confirm}: put in as {Place}"), Args));
	}
	// S-33f: what A does in the gear view of + Add gear, and on a set's ticked piece
	const FLoadoutV6Row *Set = Rows.IsValidIndex(GearRow) ? &Rows[GearRow] : nullptr;
	if (Tile && !IsNumbered() && Set && Set->Kind == ELoadoutV6RowKind::AddGear)
	{
		Notes.Add(LOCTEXT("GearBuy", "{Confirm}: buy it as a new set"));
	}
	else if (Tile && !IsNumbered() && Tile->bInSet && GearTabs.IsValidIndex(GearTab) && !WoRGateKitV5::TakesSetOut(GearTabs[GearTab].Slot))
	{
		Notes.Add(LOCTEXT("ItemTakeOut", "{Confirm}: take it out"));  // S-33f step 2: an off hand or crystal alone
	}
	else if (Tile && !IsNumbered() && Tile->bInSet && Member && Set && WoRGateKitV5::CanTakeOut(Member->Class, Pick, *Set))
	{
		Notes.Add(LOCTEXT("GearTakeOut", "{Confirm}: take this set out"));
	}
	const FText Hint = !Tile ? (IsNumbered() ? FText::GetEmpty() : LOCTEXT("GearNoTile", "Starting gear for this place comes later."))
							 : FText::Join(FText::AsCultureInvariant(TEXT("\n")), Notes);
	SetShown(DetailDivider, !Hint.IsEmpty());
	WoRKeyHints::SetHint(DetailHint, Hint);
	SetShown(DetailHint, !Hint.IsEmpty());
}

FReply UGateKitV5Widget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	using namespace WoRMenuStyle;
	const FKey Key = InKeyEvent.GetKey();
	// S-33 steps 3-4: in the gear and skills views the arrows move on the grid, LB / RB change the slot or place, A puts in, Y flips the view
	if (IsInSet() && (IsUpKey(Key) || IsDownKey(Key) || IsLeftKey(Key) || IsRightKey(Key)))
	{
		MoveGearTile(IsLeftKey(Key) ? -1 : IsRightKey(Key) ? 1 : 0, IsUpKey(Key) ? -1 : IsDownKey(Key) ? 1 : 0);
		return FReply::Handled();
	}
	if (IsUpKey(Key) || IsDownKey(Key))
	{
		MoveRow(IsDownKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsTabPrevKey(Key) || IsTabNextKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			const int32 Delta = IsTabNextKey(Key) ? 1 : -1;
			IsInSet() ? MoveGearTab(Delta) : MoveMember(Delta);
		}
		return FReply::Handled();
	}
	if (IsConfirmKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			IsInSet() ? PressPut() : PressSelect();
		}
		return FReply::Handled();
	}
	if (IsInSet() && IsSecondActionKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			FlipSkills();
		}
		return FReply::Handled();
	}
	if (IsBackKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			HandleBackAction();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

int32 UGateKitV5Widget::FindRowUnder(const FPointerEvent &MouseEvent) const
{
	for (int32 Index = 0; Index < RowBoxes.Num(); ++Index)
	{
		const UWidget *Box = RowBoxes[Index];
		if (Rows.IsValidIndex(Index) && !Rows[Index].IsHeader() && Box && Box->IsVisible() && Box->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 UGateKitV5Widget::FindTileUnder(const FPointerEvent &MouseEvent) const
{
	for (int32 Index = 0; Index < GearTiles.Num() && Index < TileBoxes.Num(); ++Index)
	{
		const UWidget *Box = TileBoxes[Index];
		if (Box && Box->IsVisible() && Box->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FReply UGateKitV5Widget::NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (IsInSet())
	{
		// the list stays on the set while its gear or skills view is open; hover lights a piece or skill
		const int32 Tile = InMouseEvent.GetCursorDelta().IsZero() ? INDEX_NONE : FindTileUnder(InMouseEvent);
		if (Tile != INDEX_NONE && Tile != GearTile)
		{
			GearTile = Tile;
			Refresh();
		}
		return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	}
	const int32 Under = InMouseEvent.GetCursorDelta().IsZero() ? INDEX_NONE : FindRowUnder(InMouseEvent);
	if (Under != INDEX_NONE && Under != Row)
	{
		Row = Under;
		Refresh();
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UGateKitV5Widget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (IsInSet())
	{
		// a click lights a piece or skill; a click on the lit one puts it in (as A)
		const int32 Tile = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? FindTileUnder(InMouseEvent) : INDEX_NONE;
		if (Tile == INDEX_NONE)
		{
			return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
		}
		if (Tile == GearTile)
		{
			PressPut();
		}
		else
		{
			GearTile = Tile;
			Refresh();
		}
		return FReply::Handled();
	}
	const int32 Under = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? FindRowUnder(InMouseEvent) : INDEX_NONE;
	if (Under == INDEX_NONE)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	Row = Under;
	Refresh();
	PressSelect();
	return FReply::Handled();
}

static FAutoConsoleCommandWithWorld GGateKitV5OpenCommand(
	TEXT("wor.UI.GateKitV5.Open"),
	TEXT("S-33: open the Gate's Starting equipment v5 page (whatever wor.UI.GateKitV5 says; Q / E member, Up / Down entry, A on a gear entry its gear view (Y its skills view), on the Innate entry its skills view, on an item row or + Add item the item picker)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		if (!UGateKitV5Widget::Open(World ? World->GetFirstPlayerController() : nullptr))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[GateKitV5] wor.UI.GateKitV5.Open: not opened (use a level with a hub controller)"));
		}
	}));

#undef LOCTEXT_NAMESPACE

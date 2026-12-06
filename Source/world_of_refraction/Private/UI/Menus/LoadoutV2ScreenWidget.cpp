
#include "UI/Menus/LoadoutV2ScreenWidget.h"

#include "Algo/IndexOf.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Containers/Ticker.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/StatStone.h"
#include "Equipment/GearSockets.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/InventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/LoadoutConstants.h"
#include "Inventory/GearGive.h"
#include "Party/Party.h"
#include "Pool/PoolSubsystem.h"
#include "Misc/ScopeExit.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Player/WoRHubController.h"
#include "Sound/SoundBase.h"
#include "UI/Menus/LoadoutApparelModel.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/Menus/YesNoBox.h"
#include "UI/WoRIconTable.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "Currency/CurrencyTypes.h"
#include "Inventory/InventoryVerbs.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRLoadoutV2Screen"

bool ULoadoutV2ScreenWidget::bSimpleView = false;

namespace LoadoutV2PieceOptions
{
	template <class TEntry>
	bool HasStrippable(const TEntry &Gear)
	{
		return !Gear.StoneSocket.IsEmpty() || (!Gear.AttachedItem.IsEmpty() && !GearSockets::IsCrystalFixed(Gear));
	}

	FText GetName(ELoadoutV2PieceOption Option)
	{
		switch (Option)
		{
		case ELoadoutV2PieceOption::BreakDown:
			return LOCTEXT("PieceOptionBreakDown", "Break down");
		case ELoadoutV2PieceOption::StripSockets:
			return LOCTEXT("PieceOptionStripSockets", "Strip sockets");
		case ELoadoutV2PieceOption::Swap:
		default:
			return LOCTEXT("PieceOptionSwap", "Swap");
		}
	}

	bool CanStrip(const UInventoryComponent *Inventory, const FGuid &GearID)
	{
		if (!Inventory)
		{
			return false;
		}
		if (const FWeaponInventoryEntry *Weapon = Inventory->FindOwnedWeapon(GearID))
		{
			return HasStrippable(*Weapon);
		}
		const FRingInventoryEntry *Adapter = Inventory->FindOwnedRing(GearID);
		return Adapter && HasStrippable(*Adapter);
	}
}

namespace LoadoutV2ScreenStyle
{
	using namespace WoRMenuStyle;
	constexpr float ListWidth = 840.0f;
	constexpr float BoxWidth = 860.0f;
	constexpr float ColumnGap = 48.0f;
	constexpr float RowPadding = 18.0f;
	constexpr float RowGap = 10.0f;
	constexpr float NameColumnWidth = 460.0f;
	constexpr float ListMaxHeight = 700.0f;
	// D-248
	constexpr float GridGap = 24.0f;
	constexpr float GridSlotsWidth = 520.0f;
	constexpr float GridWidth = ListWidth + ColumnGap + BoxWidth - GridSlotsWidth - GridGap;
	constexpr float GridNameColumnWidth = 290.0f;
	constexpr float LeftWidth = 600.0f;
	constexpr float MiddleWidth = 618.0f;
	constexpr float RightWidth = 504.0f;
	constexpr float PanelGap = 27.0f;
	constexpr float ScreenWidth = LeftWidth + PanelGap + MiddleWidth + PanelGap + RightWidth;
	constexpr float PictureSize = 216.0f;
	constexpr float PicturePadding = 24.0f;
	constexpr float RightLabelWidth = 220.0f;
	constexpr float KindUnderlineHeight = 3.0f;
	constexpr float TileSize = 93.0f;
	constexpr float TilePadding = 4.0f;
	constexpr float TileIconSize = 60.0f;
	constexpr float TilePitch = TileSize + TilePadding * 2.0f;
	constexpr float CardWidth = 520.0f;
	constexpr float CardGap = 6.0f;
	constexpr float CardFrameWidth = 2.0f;
	// D-249, D-250
	const EInventoryScreenTab InventoryTabOrder[] = {EInventoryScreenTab::Gear, EInventoryScreenTab::Pouch};
	constexpr int32 INVENTORY_TAB_COUNT = UE_ARRAY_COUNT(InventoryTabOrder);
	constexpr int32 PIECE_KINDS_PER_SLOT = 3;
	constexpr int32 SKILL_BUTTON_CHANGE = 0;
	constexpr int32 SKILL_BUTTON_TAKE_OUT = 1;
	constexpr int32 SKILL_BUTTON_VIEW = 2;
	constexpr int32 SKILL_PICKER_KINDS = 2;
	constexpr int32 SKILL_PICKER_ALL = 1;
	constexpr float TileMarkInset = 6.0f;
	constexpr float TileTickSize = 24.0f;
	constexpr float GridTabIconSize = 36.0f;
	constexpr float GridTabPadding = 9.0f;
	constexpr float LockedTileOpacity = 0.35f;
	constexpr float LockBodyWidth = 16.0f;
	constexpr float LockBodyHeight = 11.0f;
	constexpr float LockShackleWidth = 8.0f;
	constexpr float LockShackleHeight = 6.0f;
	inline const FLinearColor LockedTileColor = FLinearColor::FromSRGBColor(FColor(30, 31, 36));

	UWidget *MakeTick(UWidgetTree *Tree)
	{
		UBorder *Corner = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Corner->SetBrushColor(FocusColor);
		Corner->SetHorizontalAlignment(HAlign_Center);
		Corner->SetVerticalAlignment(VAlign_Center);
		UTextBlock *Mark = MakeText(Tree, SmallFontSize, TextColor, true);
		Mark->SetText(NSLOCTEXT("WoRLoadoutV2Screen", "WornTick", "✓"));
		Corner->SetContent(Mark);
		return MakeSized(Tree, TileTickSize, TileTickSize, Corner);
	}

	UWidget *MakeFightBadge(UWidgetTree *Tree)
	{
		UBorder *Badge = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Badge->SetBrushColor(CyanColor);
		Badge->SetHorizontalAlignment(HAlign_Center);
		Badge->SetVerticalAlignment(VAlign_Center);
		UTextBlock *Mark = MakeText(Tree, SmallFontSize, ScreenColor, true);
		Mark->SetText(NSLOCTEXT("WoRLoadoutV2Screen", "FightBadge", "F"));
		Badge->SetContent(Mark);
		return MakeSized(Tree, TileTickSize, TileTickSize, Badge);
	}

	UWidget *MakeLock(UWidgetTree *Tree)
	{
		UVerticalBox *Lock = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		const auto AddBlock = [Tree, Lock](float Width, float Height)
		{
			UBorder *Block = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Block->SetBrushColor(DimColor);
			AddToColumn(Lock, MakeSized(Tree, Width, Height, Block))->SetHorizontalAlignment(HAlign_Center);
		};
		AddBlock(LockShackleWidth, LockShackleHeight);
		AddBlock(LockBodyWidth, LockBodyHeight);
		return Lock;
	}

	UBorder *MakeKindSelector(UWidgetTree *Tree, int32 Count, FChipRow &OutRow, TArray<TObjectPtr<UWidget>> &OutUnderlines)
	{
		UBorder *Plate = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Plate->SetBrushColor(PlateColor);
		Plate->SetPadding(FMargin(TabPaddingX, TabPaddingY));
		UHorizontalBox *Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Plate->SetContent(Row);
		const auto AddArrow = [Tree, Row](const FText &Arrow, const FMargin &Padding)
		{
			UTextBlock *Text = MakeText(Tree, RowFontSize, CyanColor, true);
			Text->SetText(Arrow);
			return AddToRow(Row, Text, Padding, VAlign_Center);
		};
		AddArrow(LOCTEXT("KindPrev", "‹"), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			UBorder *Word = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Word->SetBrushColor(FLinearColor::Transparent);
			Word->SetPadding(FMargin(0.0f));
			UVerticalBox *Stack = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UTextBlock *Label = MakeText(Tree, RowFontSize, DimColor, true);
			AddToColumn(Stack, Label);
			UBorder *Line = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Line->SetBrushColor(CyanColor);
			USizeBox *Under = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Under->SetHeightOverride(KindUnderlineHeight);
			Under->AddChild(Line);
			AddToColumn(Stack, Under)->SetHorizontalAlignment(HAlign_Fill);
			Word->SetContent(Stack);
			AddToRow(Row, Word, FMargin(0.0f, 0.0f, SectionGap, 0.0f), VAlign_Center);
			OutRow.Chips.Add(Word);
			OutRow.Labels.Add(Label);
			OutUnderlines.Add(Under);
		}
		UHorizontalBoxSlot *NextSlot = AddArrow(LOCTEXT("KindNext", "›"), FMargin(0.0f));
		NextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NextSlot->SetHorizontalAlignment(HAlign_Right);
		return Plate;
	}
	constexpr float BoxPadding = 24.0f;
	constexpr float CardTextWidth = MiddleWidth - BoxPadding * 2.0f;
	constexpr float RowIconSize = 36.0f;
	constexpr float BadgeSize = 28.0f;
	constexpr float ListScrollBarRoom = 16.0f; // TODO: tune in PIE (UScrollBox's bar and its padding)
	constexpr float ListRowWidth = LeftWidth - BoxPadding * 2.0f - ListScrollBarRoom - RowPadding * 2.0f - WordGap - SectionGap;
	constexpr float ListDetailRoom = 160.0f; // TODO: tune in PIE
	constexpr float ListTagRoom = 110.0f;	 // TODO: tune in PIE
	constexpr float ListMinNameWidth = 120.0f;
	constexpr float BoxIconSize = 28.0f;
	constexpr float BoxLineGap = 3.0f;
	constexpr int32 IndentSpaces = 3;

	FText NameWithSocket(const FText &Name, const FText &SocketName)
	{
		return SocketName.IsEmpty() ? Name : FText::Format(LOCTEXT("NameWithSocket", "{0} ({1})"), Name, SocketName);
	}

	FText JoinNames(const TArray<FText> &Names)
	{
		return Names.IsEmpty() ? LOCTEXT("NoneShort", "none") : FText::Join(LOCTEXT("NameSeparator", ", "), Names);
	}

	FText WeaponName(const FWeaponInventoryEntry &Weapon)
	{
		return Weapon.Weapon ? FText::FromString(Weapon.Weapon->GetDisplayName()) : FText::GetEmpty();
	}

	bool IsSlotFilled(const FLoadoutV2Draft &Draft, ELoadoutV2Slot GearSlot)
	{
		switch (GearSlot)
		{
		case ELoadoutV2Slot::MainHand:
			return Draft.MainHand.IsValid() && Draft.MainHand.Weapon;
		case ELoadoutV2Slot::OffHand:
			return Draft.OffHand.IsValid() && Draft.OffHand.Weapon;
		case ELoadoutV2Slot::Adapter:
			return Draft.Adapter.Ring != nullptr;
		case ELoadoutV2Slot::Evolution:
			return Draft.Socket1.IsEvolution() && Draft.Socket1.Evolution.Item;
		case ELoadoutV2Slot::Socket1:
			return !Draft.Socket1.IsEmpty();
		case ELoadoutV2Slot::Socket2:
		default:
			return !Draft.Socket2.IsEmpty();
		}
	}

	FText GetSlotBlocker(const FLoadoutV2Draft &Draft, ELoadoutV2Slot GearSlot)
	{
		return GearSlot == ELoadoutV2Slot::OffHand && !Draft.MainHand.PersistentID.IsValid() ? LOCTEXT("OffHandPickMainFirst", "Pick the main hand first")
																							   : FText::GetEmpty();
	}

	TArray<ELoadoutV2Slot> GetDraftSlots(const FLoadoutV2Draft &Draft)
	{
		switch (Draft.Kind)
		{
		case ELoadoutV2DraftKind::Weapon:
			return Draft.MainHand.PersistentID.IsValid()
					   ? TArray<ELoadoutV2Slot>{ELoadoutV2Slot::MainHand, ELoadoutV2Slot::OffHand, ELoadoutV2Slot::Socket1, ELoadoutV2Slot::Socket2}
					   : TArray<ELoadoutV2Slot>{ELoadoutV2Slot::MainHand, ELoadoutV2Slot::OffHand};
		case ELoadoutV2DraftKind::Adapter:
			return Draft.Adapter.PersistentID.IsValid() ? TArray<ELoadoutV2Slot>{ELoadoutV2Slot::Adapter, ELoadoutV2Slot::Socket1, ELoadoutV2Slot::Socket2}
														: TArray<ELoadoutV2Slot>{ELoadoutV2Slot::Adapter};
		case ELoadoutV2DraftKind::Evolution:
		default:
			return {ELoadoutV2Slot::Evolution};
		}
	}

	// D-230
	void StackPieceLines(TArray<FLoadoutV2WindowItem> &Items, int32 First)
	{
		TArray<FString> Keys;
		for (int32 Index = First; Index < Items.Num(); ++Index)
		{
			const FLoadoutV2WindowItem &Item = Items[Index];
			const FString Key = Item.IsSet()		  ? FString()
								: Item.Weapon.IsValid() ? WoRLoadoutV2::GetStackKey(Item.Weapon)
								: Item.Adapter.Ring		? WoRLoadoutV2::GetStackKey(Item.Adapter)
														: FString();
			Keys.Add(Key.IsEmpty() ? Key : Key + TEXT("|") + Item.Refusal.ToString() + TEXT("|") + Item.Line.ToString());
		}
		TArray<FLoadoutV2WindowItem> Stacked(Items.GetData(), First);
		for (const FLoadoutV2Stack &Stack : WoRLoadoutV2::GroupStacks(Keys))
		{
			FLoadoutV2WindowItem &Line = Stacked.Add_GetRef(Items[First + Stack.First]);
			Line.Count = Stack.Count;
			Line.Name = WoRLoadoutV2::GetStackedName(Line.Name, Stack.Count);
		}
		Items = MoveTemp(Stacked);
	}

	FText AttachmentText(const FRuntimeAttachedItem &Item)
	{
		if (Item.IsEmpty())
		{
			return LOCTEXT("SlotEmpty", "—");
		}
		if (Item.IsEvolution())
		{
			return Item.Evolution.Item ? FText::FromString(Item.Evolution.Item->ItemName) : LOCTEXT("SocketEvolution", "Evolution");
		}
		const FCrystalId Shown = StatStone::AsRowId(Item.Crystal.Id);
		return FText::Format(LOCTEXT("SocketCrystalNamed", "{0} ({1})"), WoRGameNames::GetCrystalTypeName(Shown.Type), WoRGameNames::GetTierLetter(Shown.Tier));
	}

	// CL-28b
	FText SocketRemoveWarning(const FLoadoutScreenRow &Row, int32 Socket, FText &OutRefusal)
	{
		if (WoRLoadoutScreen::GetTakeOffSocketWarning(Row, Socket, OutRefusal).IsEmpty())
		{
			return FText::GetEmpty();
		}
		const FLoadoutScreenSocket &Taken = Row.Sockets[Socket];
		return Socket == LoadoutScreenSockets::CRYSTAL && Taken.bEvolution
				   ? FText::FormatNamed(LOCTEXT("WarnEvolutionOff", "{What} goes back to your evolutions with some wear (it breaks at none)."), TEXT("What"), Taken.Name)
				   : FText::FormatNamed(LOCTEXT("WarnSocketOff", "{What} comes out and is destroyed. The other socket keeps its own."), TEXT("What"), Taken.Name);
	}

	FText ApparelLine(const FLoadoutScreenRow &Row)
	{
		const FLoadoutScreenSocket *Socket = Row.Sockets.IsValidIndex(LoadoutScreenSockets::CRYSTAL) ? &Row.Sockets[LoadoutScreenSockets::CRYSTAL] : nullptr;
		return FText::Format(LOCTEXT("ApparelLine", "{0} · {1}"), Row.Tier, Socket && !Socket->bEmpty ? Socket->Name : LOCTEXT("SocketEmpty", "empty"));
	}

	constexpr double ARMED_CLICK_DELAY_SECONDS = 0.5;

	TArray<FChipState> BuildTabChips()
	{
		return {FChipState{LOCTEXT("ChipInventory", "Inventory")},  // D-230
				FChipState{LOCTEXT("ChipWeapons", "Equipment")}, FChipState{LOCTEXT("ChipSkills", "Skills")},
				FChipState{LOCTEXT("ChipApparel", "Apparel")}, FChipState{LOCTEXT("ChipCosmetics", "Cosmetics")}};
	}

	const ELoadoutV2Option OptionOrder[] = {ELoadoutV2Option::SetActive, ELoadoutV2Option::Skills, ELoadoutV2Option::SavedLoadouts, ELoadoutV2Option::RemoveAllGear,
											ELoadoutV2Option::Help, ELoadoutV2Option::CosmeticsShortcuts};
	constexpr int32 OptionCount = UE_ARRAY_COUNT(OptionOrder);

	inline bool IsSkillsJumpKey(const FKey &Key) { return Key == EKeys::K || Key == EKeys::Gamepad_RightThumbstick; }
}

ULoadoutV2ScreenWidget::ULoadoutV2ScreenWidget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

ULoadoutV2ScreenWidget *ULoadoutV2ScreenWidget::Open(APlayerController *PC)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV2] No AWoRHubController with a root layout - is RootLayoutClass set?"));
		return nullptr;
	}
	return Cast<ULoadoutV2ScreenWidget>(Root->PushToMenu(ULoadoutV2ScreenWidget::StaticClass()));
}

ULoadoutV2ScreenWidget *ULoadoutV2ScreenWidget::OpenWithLoadout(APlayerController *PC)
{
	ULoadoutV2ScreenWidget *Screen = Open(PC);
	if (Screen && !Screen->bLoadoutOpen)
	{
		Screen->ShowPage(EQUIPMENT_PAGE);
	}
	return Screen;
}

ULoadoutV2ScreenWidget *ULoadoutV2ScreenWidget::OpenWithLoadoutOn(APlayerController *PC, FName CharacterKey)
{
	ULoadoutV2ScreenWidget *Screen = OpenWithLoadout(PC);
	if (!Screen)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV2] Open on %s: the loadout screen didn't open"), *CharacterKey.ToString());
		return nullptr;
	}
	const int32 Target = Algo::IndexOfByPredicate(WoRLoadoutScreen::BuildMembers(Screen->GetWorld()),
												  [CharacterKey](const FLoadoutScreenMember &Member) { return Member.Key == CharacterKey; });
	if (Target != INDEX_NONE && Target != Screen->GetMemberIndex())
	{
		Screen->MoveMember(Target - Screen->GetMemberIndex());
	}
	UE_CLOG(Target != Screen->GetMemberIndex(), LogWoRUI, Warning, TEXT("[LoadoutV2] Open on %s: shows character %d, not %d"), *CharacterKey.ToString(),
			Screen->GetMemberIndex(), Target);
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] Opened on %s (character %d)"), *CharacterKey.ToString(), Screen->GetMemberIndex());
	return Screen;
}

void ULoadoutV2ScreenWidget::SetStandingNote(const FText &Note)
{
	StandingNote = Note;
	RefreshView();
}

TSharedRef<SWidget> ULoadoutV2ScreenWidget::RebuildWidget()
{
	using namespace LoadoutV2ScreenStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
		Screen->SetBrushColor(ScreenColor);
		Screen->SetPadding(FMargin(ScreenPadding));
		WidgetTree->RootWidget = Screen;
		UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Screen->SetContent(Main);

		UHorizontalBox *Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBox *ChipRows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddToColumn(ChipRows, MakeChipRowPanel(WidgetTree, PartyConstants::MAX_PARTY_MEMBERS, LOCTEXT("KeySubTabPrev", "{SubTabPrev}"),
											   LOCTEXT("KeySubTabNext", "{SubTabNext}"), MemberChips))
			->SetHorizontalAlignment(HAlign_Left);
		LoadoutTabsPanel = MakeChipRowPanel(WidgetTree, LoadoutV2Chip_Count, LOCTEXT("KeyTabPrev", "{TabPrev}"), LOCTEXT("KeyTabNext", "{TabNext}"), TabChips);
		AddToColumn(ChipRows, LoadoutTabsPanel, FMargin(0.0f, LineGap, 0.0f, 0.0f))->SetHorizontalAlignment(HAlign_Left);
		AddToRow(Header, ChipRows, FMargin(0.0f), VAlign_Top)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UVerticalBox *HeaderRight = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		LoadoutNameText = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(HeaderRight, LoadoutNameText)->SetHorizontalAlignment(HAlign_Right);
		// OBSOLETE (B-598c: the Inventory and Equipment pages replace D-249's Loadout button; delete after Crown's PIE pass): made, never shown.
		LoadoutButton = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		LoadoutButtonText = MakeHintText(WidgetTree, RowFontSize, TextColor, true);
		LoadoutButton->SetContent(LoadoutButtonText);
		AddToColumn(HeaderRight, LoadoutButton);
		SetShown(LoadoutButton, false);
		AddToRow(Header, HeaderRight, FMargin(0.0f), VAlign_Top);
		AddToColumn(Main, MakeSized(WidgetTree, ScreenWidth, 0.0f, Header))->SetHorizontalAlignment(HAlign_Left);
		UHorizontalBox *Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UBorder *ListPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		ListPanel->SetBrushColor(PanelColor);
		ListPanel->SetPadding(FMargin(BoxPadding));
		UVerticalBox *ListColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ListPanel->SetContent(ListColumn);
		TitleText = MakeText(WidgetTree, LineFontSize, DimColor, true);
		AddToColumn(ListColumn, TitleText, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		NameBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("LoadoutNameBox"));
		NameBox->SetHintText(LOCTEXT("NameHint", "Loadout name"));
		NameBox->OnTextCommitted.AddDynamic(this, &ULoadoutV2ScreenWidget::HandleNameCommitted);
		AddToColumn(ListColumn, NameBox, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		SetShown(NameBox, false);
		ListBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ListScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		ListScroll->SetConsumeMouseWheel(EConsumeMouseWheel::Never);
		ListScroll->AddChild(ListBox);
		AddToColumn(ListColumn, ListScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ListSizer = MakeSized(WidgetTree, LeftWidth, 0.0f, ListPanel);
		ListSizer->SetMaxDesiredHeight(ListMaxHeight);
		ListArea = Columns;
		AddToRow(Columns, ListSizer, FMargin(0.0f, 0.0f, PanelGap, 0.0f), VAlign_Fill);
		UBorder *Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Box->SetBrushColor(PanelColor);
		Box->SetPadding(FMargin(BoxPadding));
		UVerticalBox *BoxColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Box->SetContent(BoxColumn);
		// D-248
		UHorizontalBox *BoxTitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		BoxTitleIcon = MakeIcon(WidgetTree, BoxIconSize);
		BoxTitleText = MakeText(WidgetTree, RowFontSize, TextColor, true);
		BoxTitleTier = MakeIcon(WidgetTree, BadgeSize);
		AddToRow(BoxTitleRow, BoxTitleIcon, FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Center);
		AddToRow(BoxTitleRow, BoxTitleText, FMargin(0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToRow(BoxTitleRow, BoxTitleTier, FMargin(WordGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
		AddToColumn(BoxColumn, BoxTitleRow, FMargin(0.0f, 0.0f, 0.0f, BoxLineGap));
		BoxTypeRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		BoxTypeText = MakeText(WidgetTree, SmallFontSize, DimColor);
		AddToRow(BoxTypeRow, BoxTypeText, FMargin(0.0f), VAlign_Center);
		AddToColumn(BoxColumn, BoxTypeRow, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		UBorder *PictureBack = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		PictureBack->SetBrushColor(ScreenColor);
		PictureBack->SetPadding(FMargin(PicturePadding));
		PictureBack->SetHorizontalAlignment(HAlign_Center);
		BoxPicture = MakeIcon(WidgetTree, PictureSize);
		PictureBack->SetContent(BoxPicture);
		BoxPictureFrame = PictureBack;
		AddToColumn(BoxColumn, PictureBack, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		BoxLines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddToColumn(BoxColumn, BoxLines);

		// D-248
		UBorder *GridPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		GridPanel->SetBrushColor(PanelColor);
		GridPanel->SetPadding(FMargin(BoxPadding));
		UVerticalBox *GridColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		GridPanel->SetContent(GridColumn);
		UHorizontalBox *GridHeader = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		GridHeaderRow = GridHeader;
		GridTitleText = MakeText(WidgetTree, RowFontSize, TextColor, true);
		GridCountText = MakeText(WidgetTree, LineFontSize, DimColor);
		AddToRow(GridHeader, GridTitleText, FMargin(0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToRow(GridHeader, GridCountText, FMargin(0.0f), VAlign_Center);
		AddToColumn(GridColumn, GridHeader, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		InvKindsPlate = MakeKindSelector(WidgetTree, INVENTORY_TAB_COUNT, InvTabChips, InvKindUnderlines);
		AddToColumn(GridColumn, InvKindsPlate, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		GridKindsPlate = MakeKindSelector(WidgetTree, PIECE_KINDS_PER_SLOT, GridKindChips, GridKindUnderlines);
		AddToColumn(GridColumn, GridKindsPlate, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		SkillFitsPlate = MakeKindSelector(WidgetTree, SKILL_PICKER_KINDS, SkillFitsChips, SkillFitsUnderlines);
		AddToColumn(GridColumn, SkillFitsPlate, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		GridTabsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToColumn(GridColumn, GridTabsRow, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		GridScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		GridScroll->OnUserScrolled.AddUniqueDynamic(this, &ULoadoutV2ScreenWidget::HandleGridScrolled);
		GridTilePanel = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
		GridTilePanel->SetSlotPadding(FMargin(TilePadding));
		if (UScrollBoxSlot *TilesSlot = Cast<UScrollBoxSlot>(GridScroll->AddChild(GridTilePanel)))
		{
			TilesSlot->SetHorizontalAlignment(HAlign_Left);
		}
		AddToColumn(GridColumn, GridScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UHorizontalBox *GridLegend = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock *WornWord = MakeText(WidgetTree, SmallFontSize, DimColor);
		UTextBlock *LockWord = MakeText(WidgetTree, SmallFontSize, DimColor);
		GridLegendRow = GridLegend;
		GridLegendWorn = WornWord;
		GridLegendLock = LockWord;
		AddToRow(GridLegend, MakeTick(WidgetTree), FMargin(0.0f, 0.0f, WordGap, 0.0f));
		AddToRow(GridLegend, WornWord, FMargin(0.0f, 0.0f, SectionGap, 0.0f));
		AddToRow(GridLegend, MakeLock(WidgetTree), FMargin(0.0f, 0.0f, WordGap, 0.0f));
		AddToRow(GridLegend, LockWord);
		AddToColumn(GridColumn, GridLegend, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		GridSizer = MakeSized(WidgetTree, LeftWidth, 0.0f, GridPanel);
		GridSizer->SetMaxDesiredHeight(ListMaxHeight);
		AddToRow(Columns, GridSizer, FMargin(0.0f, 0.0f, PanelGap, 0.0f), VAlign_Fill);
		SetShown(GridSizer, false);

		BoxFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		BoxFrame->SetBrushColor(PanelColor);
		BoxFrame->SetPadding(FMargin(0.0f));
		BoxFrame->SetContent(Box);
		DetailsBox = BoxFrame;
		BoxSizer = MakeSized(WidgetTree, MiddleWidth, 0.0f, BoxFrame);
		AddToRow(Columns, BoxSizer, FMargin(0.0f, 0.0f, PanelGap, 0.0f), VAlign_Fill);

		UBorder *RightPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		RightPanel->SetBrushColor(PanelColor);
		RightPanel->SetPadding(FMargin(BoxPadding));
		UVerticalBox *RightColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		RightPanel->SetContent(RightColumn);
		UTextBlock *RightTitle = MakeText(WidgetTree, RowFontSize, TextColor, true);
		RightTitle->SetText(LOCTEXT("RightTitle", "Details"));
		AddToColumn(RightColumn, RightTitle);
		RightSubText = MakeText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(RightColumn, RightSubText, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		RightLines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddToColumn(RightColumn, RightLines);
		RightButtons = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddToColumn(RightColumn, RightButtons, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
		RightNoteText = MakeText(WidgetTree, SmallFontSize, CyanColor);
		RightNoteText->SetAutoWrapText(true);
		AddToColumn(RightColumn, RightNoteText, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
		AddToRow(Columns, MakeSized(WidgetTree, RightWidth, 0.0f, RightPanel), FMargin(0.0f), VAlign_Fill);
		AddToColumn(Main, Columns, FMargin(0.0f, SectionGap, 0.0f, 0.0f))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		CompareText = MakeWrappedText(WidgetTree, LineFontSize, TextColor);
		AddToColumn(Main, CompareText, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		MessageText = MakeHintText(WidgetTree, LineFontSize, WarnColor);
		MessageText->SetAutoWrapText(true);
		AddToColumn(Main, MessageText, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		AddToColumn(Main, GetOrMakeYesNoBox(), FMargin(0.0f, LineGap, 0.0f, 0.0f))->SetHorizontalAlignment(HAlign_Left);
		HintsText = MakeHintBar(WidgetTree);
		AddToColumn(Main, MakeSized(WidgetTree, ScreenWidth, 0.0f, HintsText), FMargin(0.0f, LineGap, 0.0f, 0.0f))->SetHorizontalAlignment(HAlign_Left);
	}
	return Super::RebuildWidget();
}

void ULoadoutV2ScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	Message = FText::GetEmpty();
	StandingNote = FText::GetEmpty();
	Mode = ELoadoutV2Mode::List;
	bEditing = false;
	Draft = FLoadoutV2Draft();
	Kinds.Reset();
	Slots.Reset();
	Items.Reset();
	PickedSocket = INDEX_NONE;
	bComparing = false;
	bRemoveArmed = false;
	SwapArmedLine = INDEX_NONE;
	bRemoveAllArmed = false;
	bRenaming = false;
	WoRMenuStyle::SetShown(NameBox, false);
	ClosedSkillEntries.Reset();
	SkillRowSelected = 0;
	bOnInvFilters = false;
	bOnInvKinds = false;
	if (Tab == ELoadoutV2Tab::Inventory)
	{
		Tab = ELoadoutV2Tab::Weapons;  // D-249
	}
	if (Tab == ELoadoutV2Tab::Skills)
	{
		Mode = ELoadoutV2Mode::SkillRows;
		Selected = 0;
		bLandOnPiece = true;
	}
	RefreshData();
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] Opened: %s; characters: %s; tabs: %s"), *WoRLoadoutV2::GetWeaponsPageString(Page),
		   *WoRMenuStyle::GetChipRowString(MemberChips), *WoRMenuStyle::GetChipRowString(TabChips));
	if (bOptionsOnActivate)
	{
		bOptionsOnActivate = false;
		RequestOptions();
	}
}

void ULoadoutV2ScreenWidget::RequestOptions()
{
	if (!IsActivated())
	{
		bOptionsOnActivate = true;
		return;
	}
	if (Mode == ELoadoutV2Mode::List)
	{
		PressConfirm();
		bBackClosesOptions = Mode == ELoadoutV2Mode::Options;
	}
}

UWidget *ULoadoutV2ScreenWidget::NativeGetDesiredFocusTarget() const
{
	return const_cast<ULoadoutV2ScreenWidget *>(this);
}

bool ULoadoutV2ScreenWidget::FindActive(ULoadoutComponent *&OutLoadout, UInventoryComponent *&OutInventory, const FCombatLoadout *&OutActive) const
{
	OutLoadout = nullptr;
	OutInventory = nullptr;
	OutActive = nullptr;
	if (!Members.IsValidIndex(MemberIndex))
	{
		return false;
	}
	OutLoadout = WoRLoadoutScreen::FindMemberLoadout(GetWorld(), Members[MemberIndex], OutInventory);
	if (!OutLoadout || !OutInventory)
	{
		return false;
	}
	OutActive = &OutInventory->SavedLoadouts[OutInventory->ActiveLoadoutIndex];
	return true;
}

void ULoadoutV2ScreenWidget::RefreshData()
{
	SetHovered(INDEX_NONE, INDEX_NONE, INDEX_NONE);
	HoveredGridTab = INDEX_NONE;
	SwapArmedLine = INDEX_NONE;
	PieceOptionsLine = INDEX_NONE;
	InvAskedGear.Invalidate();
	Members = WoRLoadoutScreen::BuildMembers(GetWorld());
	MemberIndex = Members.Num() > 0 ? FMath::Clamp(MemberIndex, 0, Members.Num() - 1) : 0;
	RefreshInventorySide();  // D-249
	Page = FLoadoutV2WeaponsPage();
	ListRows.Reset();
	InventoryPage = FLoadoutV2InventoryPage();
	LoadoutName = FText::GetEmpty();
	ApparelRows.Reset();
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (FindActive(Loadout, Inventory, Active))
	{
		LoadoutName = WoRLoadoutScreen::FormatLoadoutTitle(Active->LoadoutName, Inventory->ActiveLoadoutIndex + 1, Inventory->SavedLoadouts.Num());
		Page = WoRLoadoutV2::BuildWeaponsPage(*Active, Members[MemberIndex].Class);
		// D-250
		const UCharacterDataComponent *Character = Loadout->GetOwner() ? Loadout->GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (const UCharacterData *Data = Character ? Character->CharacterData : nullptr; Data && Data->HasInnateElement())
		{
			Page.bHasInnate = true;
			Page.InnateElement = Data->GetElement();
		}
		const UGameInstance *GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
		if (const UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr)
		{
			const FName PouchKey = WoRGive::GetPouchKey(GetWorld(), Members[MemberIndex].Key);
			WoRLoadoutV2::AddFightItems(Page, Pool->GetFightItems(PouchKey), Pool->GetCarriedItems(PouchKey), Pool->GetItemSlotCount(PouchKey));
		}
		ApparelRows = WoRLoadoutScreen::BuildGearPage(*Active, Members[MemberIndex].Class).Rows.FilterByPredicate(&WoRLoadoutApparel::IsApparelRow);
		Page.ApparelWorn = GetWornApparelCount();
		Page.ApparelPlaces = ApparelRows.Num();
		ListRows = WoRLoadoutV2::BuildListRows(Page, bGearOpen, bItemsOpen, bApparelOpen);
		if (IsOnSkillsTab())
		{
			RefreshSkills();
		}
		else if (IsAdding())
		{
			Kinds = bEditing ? WoRLoadoutV2::BuildEditKinds(*Active, Members[MemberIndex].Class, EditEntry)  // D-230
							 : WoRLoadoutV2::BuildAddKinds(*Active, Members[MemberIndex].Class);
			if (Mode == ELoadoutV2Mode::WindowItems || Mode == ELoadoutV2Mode::WindowAsk)
			{
				BuildItems();
			}
		}
		else if (Mode == ELoadoutV2Mode::Saved)
		{
			Saved = WoRLoadoutSaved::BuildList(*Inventory);
		}
		else if (Mode == ELoadoutV2Mode::ApparelItems)
		{
			BuildApparelItems();
		}
		else if (IsOnInventoryList())
		{
			RefreshInventory(*Inventory, *Active);
		}
	}
	else
	{
		Kinds.Reset();
		Items.Reset();
		Saved = FLoadoutSavedList();
		SkillsPage = FLoadoutV2SkillsPage();
		SkillRows.Reset();
		SkillChoices.Reset();
		if (Mode == ELoadoutV2Mode::SkillPicker)
		{
			Mode = ELoadoutV2Mode::SkillRows;
			Selected = 0;
		}
		bRenaming = false;
		WoRMenuStyle::SetShown(NameBox, false);
		if (IsAdding() || Mode == ELoadoutV2Mode::Saved || Mode == ELoadoutV2Mode::ApparelItems)
		{
			Mode = ELoadoutV2Mode::List;
		}
		if (Message.IsEmpty())
		{
			Message = Members.Num() == 0 ? LOCTEXT("NoParty", "There is no party to show.") : LOCTEXT("MemberNotHere", "This character isn't here.");
		}
	}
	CosmeticRows.Reset();
	CosmeticChoices.Reset();
	if (Tab == ELoadoutV2Tab::Cosmetics)
	{
		ListRows.Reset();
	}
	const UPoolSubsystem *CosmeticsPool = WoRLoadoutCosmetics::FindPool(GetWorld());
	if (CosmeticsPool && Members.IsValidIndex(MemberIndex) && Tab == ELoadoutV2Tab::Cosmetics)
	{
		// D-279
		const TArray<EInfusionLookKind> &Places = WoRLoadoutCosmetics::GetPlaces();
		for (int32 PlaceIndex = 0; PlaceIndex < Places.Num(); ++PlaceIndex)
		{
			ListRows.Add({ELoadoutV2ListRowKind::CosmeticHeader, PlaceIndex});
			if (!IsSectionOpen(ELoadoutV2ListRowKind::CosmeticHeader, PlaceIndex))
			{
				continue;
			}
			const TArray<FName> Keys = WoRLoadoutCosmetics::GetKeysForElements(WoRLoadoutCosmetics::GetSourceElements(GetWorld(), Members[MemberIndex], Places[PlaceIndex]));
			for (const FLoadoutCosmeticRow &Row : WoRLoadoutCosmetics::BuildRows(*CosmeticsPool, Members[MemberIndex].Key, Places[PlaceIndex], Keys))
			{
				ListRows.Add({ELoadoutV2ListRowKind::Cosmetic, CosmeticRows.Add(Row)});
			}
		}
		if (const FLoadoutCosmeticRow *Row = Mode == ELoadoutV2Mode::CosmeticChoices ? GetCosmeticRow(ListSelected) : nullptr)
		{
			CosmeticChoices = WoRLoadoutCosmetics::BuildChoices(*CosmeticsPool, Members[MemberIndex].Key, GetCosmeticPlace(), Row->LookKey);
		}
	}
	if (Mode == ELoadoutV2Mode::CosmeticChoices && CosmeticChoices.IsEmpty())
	{
		Mode = ELoadoutV2Mode::List;
		Selected = ListSelected;
	}
	Selected = GetLineCount() > 0 ? FMath::Clamp(Selected, 0, GetLineCount() - 1) : 0;
	if (const FLoadoutV2InventoryRow *Row = GetInventoryRow(Selected); Row && !Row->IsPiece() && Selected + 1 < GetLineCount())
	{
		++Selected;
	}
	if (bLandOnPiece && Mode == ELoadoutV2Mode::List && (Tab == ELoadoutV2Tab::Weapons || Tab == ELoadoutV2Tab::Cosmetics) && !ListRows.IsEmpty())
	{
		const bool bCosmetics = Tab == ELoadoutV2Tab::Cosmetics;
		const int32 Entry = FindListLine(bCosmetics ? ELoadoutV2ListRowKind::Cosmetic : ELoadoutV2ListRowKind::Entry);
		const int32 Add = bCosmetics ? INDEX_NONE : FindListLine(ELoadoutV2ListRowKind::AddFrame);
		Selected = Entry != INDEX_NONE ? Entry : Add != INDEX_NONE ? Add : Selected;
	}
	if (bLandOnPiece && Mode == ELoadoutV2Mode::SkillRows)
	{
		const int32 First = SkillRows.IndexOfByPredicate([](const FLoadoutV2SkillRowRef &Ref) { return !Ref.bHeader; });
		Selected = First != INDEX_NONE ? First : Selected;
	}
	bLandOnPiece = false;
	if (!Items.IsValidIndex(PickedSocket))
	{
		PickedSocket = INDEX_NONE;
	}
	RefreshView();
}

const FLoadoutV2Entry *ULoadoutV2ScreenWidget::GetFocusedEntry() const
{
	const int32 Line = Mode == ELoadoutV2Mode::List ? Selected : ListSelected;
	if (Tab != ELoadoutV2Tab::Weapons || !ListRows.IsValidIndex(Line) || ListRows[Line].Kind != ELoadoutV2ListRowKind::Entry)
	{
		return nullptr;
	}
	return Page.Entries.IsValidIndex(ListRows[Line].Index) ? &Page.Entries[ListRows[Line].Index] : nullptr;
}

const FLoadoutV2ListRow *ULoadoutV2ScreenWidget::GetListRow(int32 Line) const
{
	return Mode == ELoadoutV2Mode::List && (Tab == ELoadoutV2Tab::Weapons || Tab == ELoadoutV2Tab::Cosmetics) && ListRows.IsValidIndex(Line) ? &ListRows[Line] : nullptr;
}

int32 ULoadoutV2ScreenWidget::FindListLine(ELoadoutV2ListRowKind Kind, int32 Index) const
{
	return ListRows.IndexOfByPredicate([Kind, Index](const FLoadoutV2ListRow &Row) { return Row.Kind == Kind && (Index == INDEX_NONE || Row.Index == Index); });
}

bool ULoadoutV2ScreenWidget::IsOnAddFrame() const
{
	const FLoadoutV2ListRow *Row = GetListRow(Selected);
	return Row && Row->Kind == ELoadoutV2ListRowKind::AddFrame;
}

void ULoadoutV2ScreenWidget::ToggleSection(ELoadoutV2ListRowKind Header, int32 Index)
{
	const bool bCosmetic = Header == ELoadoutV2ListRowKind::CosmeticHeader;
	if (bCosmetic && !WoRLoadoutCosmetics::GetPlaces().IsValidIndex(Index))
	{
		return;
	}
	if (bCosmetic)
	{
		if (ClosedCosmeticPlaces.Remove(Index) == 0)
		{
			ClosedCosmeticPlaces.Add(Index);
		}
	}
	else
	{
		bool &bOpen = Header == ELoadoutV2ListRowKind::GearHeader ? bGearOpen : Header == ELoadoutV2ListRowKind::ApparelHeader ? bApparelOpen : bItemsOpen;
		bOpen = !bOpen;
	}
	Message = FText::GetEmpty();
	RefreshData();
	Selected = FMath::Max(0, FindListLine(Header, Index));
	RefreshView();
	const FString Name = bCosmetic										 ? WoRLoadoutCosmetics::GetPlaceName(WoRLoadoutCosmetics::GetPlaces()[Index]).ToString()
						 : Header == ELoadoutV2ListRowKind::GearHeader	 ? TEXT("Gear")
						 : Header == ELoadoutV2ListRowKind::ApparelHeader ? TEXT("Apparel")
																		 : TEXT("Items");
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] the %s section %s"), *Name, IsSectionOpen(Header, Index) ? TEXT("opens") : TEXT("closes"));
}

void ULoadoutV2ScreenWidget::ToggleSkillSection(int32 Entry)
{
	if (Mode != ELoadoutV2Mode::SkillRows || !SkillsPage.Entries.IsValidIndex(Entry))
	{
		return;
	}
	if (ClosedSkillEntries.Remove(Entry) == 0)
	{
		ClosedSkillEntries.Add(Entry);
	}
	Message = FText::GetEmpty();
	RefreshData();
	Selected = FMath::Max(0, SkillRows.IndexOfByPredicate([Entry](const FLoadoutV2SkillRowRef &Ref) { return Ref.bHeader && Ref.Entry == Entry; }));
	RefreshView();
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] the %s skills section %s"), *SkillsPage.Entries[Entry].Name.ToString(), IsSkillSectionOpen(Entry) ? TEXT("opens") : TEXT("closes"));
}

int32 ULoadoutV2ScreenWidget::GetSkillEntry() const
{
	const int32 Line = Mode == ELoadoutV2Mode::SkillPicker ? SkillRowSelected : Selected;
	return IsOnSkillsTab() && SkillRows.IsValidIndex(Line) ? SkillRows[Line].Entry : INDEX_NONE;
}

int32 ULoadoutV2ScreenWidget::GetWornApparelCount() const
{
	return ApparelRows.FilterByPredicate([](const FLoadoutScreenRow &Row) { return Row.Kind == ELoadoutScreenRowKind::Apparel; }).Num();
}

bool ULoadoutV2ScreenWidget::IsOnApparelLine() const
{
	const int32 Line = Mode == ELoadoutV2Mode::List ? Selected : ListSelected;
	return Tab == ELoadoutV2Tab::Weapons && (Mode == ELoadoutV2Mode::List || Mode == ELoadoutV2Mode::ApparelItems) && ListRows.IsValidIndex(Line) &&
		   (ListRows[Line].Kind == ELoadoutV2ListRowKind::Apparel || ListRows[Line].Kind == ELoadoutV2ListRowKind::AddApparel);
}

FText ULoadoutV2ScreenWidget::GetApparelPlaceName(int32 Place) const
{
	if (!ApparelRows.IsValidIndex(Place))
	{
		return FText::GetEmpty();
	}
	const FLoadoutScreenRow &Row = ApparelRows[Place];
	const FLoadoutScreenSocket *Socket = Row.Sockets.IsValidIndex(LoadoutScreenSockets::CRYSTAL) ? &Row.Sockets[LoadoutScreenSockets::CRYSTAL] : nullptr;
	return LoadoutV2ScreenStyle::NameWithSocket(Row.Name, Socket && !Socket->bEmpty ? Socket->Name : FText::GetEmpty());
}

const FLoadoutScreenRow *ULoadoutV2ScreenWidget::GetFocusedApparelRow() const
{
	if (IsOnApparelLine())
	{
		const FLoadoutV2ListRow &Row = ListRows[Mode == ELoadoutV2Mode::List ? Selected : ListSelected];
		return ApparelRows.IsValidIndex(Row.Index) ? &ApparelRows[Row.Index] : nullptr;
	}
	if (Tab != ELoadoutV2Tab::Apparel)
	{
		return nullptr;
	}
	const int32 Line = Mode == ELoadoutV2Mode::List ? Selected : ListSelected;
	const int32 Worn = GetWornApparelCount();
	return ApparelRows.IsValidIndex(FMath::Min(Line, Worn)) ? &ApparelRows[FMath::Min(Line, Worn)] : nullptr;
}

void ULoadoutV2ScreenWidget::RefreshSkills()
{
	const int32 EntryCountBefore = SkillsPage.Entries.Num();
	SkillsPage = FLoadoutV2SkillsPage();
	SkillRows.Reset();
	SkillChoices.Reset();
	if (!Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	SkillsPage = WoRLoadoutV2Skills::Build(WoRLoadoutSkills::BuildSkillsPage(GetWorld(), Members[MemberIndex]), Page);
	if (!SkillsPage.Source.Refusal.IsEmpty() && Message.IsEmpty())
	{
		Message = SkillsPage.Source.Refusal;
	}
	if (SkillsPage.Entries.Num() != EntryCountBefore)
	{
		ClosedSkillEntries.Reset();
	}
	SkillRows = WoRLoadoutV2Skills::GetSectionRows(SkillsPage, ClosedSkillEntries);
	if (Mode != ELoadoutV2Mode::SkillPicker)
	{
		return;
	}
	const FLoadoutScreenRow *Row = SkillRows.IsValidIndex(SkillRowSelected) ? WoRLoadoutV2Skills::FindRow(SkillsPage, SkillRows[SkillRowSelected]) : nullptr;
	if (!Row)
	{
		Mode = ELoadoutV2Mode::SkillRows;
		Selected = 0;
		return;
	}
	SkillChoices = WoRLoadoutSkills::BuildSkillChoices(GetWorld(), Members[MemberIndex], SkillsPage.Source, SkillRows[SkillRowSelected].Tab, *Row, bSkillsAllLearned);
	FilterSkillGrid();
}

namespace LoadoutV2SkillTiles
{
	bool GetNeededWeaponType(const USkillDataBase *Skill, EWeaponType &OutType)
	{
		if (!Skill)
		{
			return false;
		}
		const FSkillGearRequirement Need = Skill->GetGearRequirement();
		OutType = Need.WeaponType;
		return Need.Kind == ESkillGearKind::Weapon && Need.bNeedsWeaponType;
	}

	FWoRIcon MakeSkillIcon(const FLoadoutScreenChoice &Choice)
	{
		FWoRIcon Icon;
		Icon.Name = Choice.Row.Name;
		if (!Choice.Row.Skill)
		{
			return Icon;
		}
		const FSkillGearRequirement Need = Choice.Row.Skill->GetGearRequirement();
		Icon.Element = Need.Element;
		if (GetNeededWeaponType(Choice.Row.Skill, Icon.WeaponType))
		{
			Icon.Kind = EWoRIconKind::WeaponType;
		}
		else if (Need.Kind == ESkillGearKind::Adapter)
		{
			Icon.Kind = EWoRIconKind::Adapter;
		}
		else if (Need.Kind == ESkillGearKind::Evolution && Need.Element != ESpellElement::None)
		{
			Icon.Kind = EWoRIconKind::Element;
		}
		return Icon;
	}
}

void ULoadoutV2ScreenWidget::FilterSkillGrid()
{
	TArray<EWeaponType> Types;
	for (const FLoadoutScreenChoice &Choice : SkillChoices)
	{
		EWeaponType Type = EWeaponType::Sword;
		if (LoadoutV2SkillTiles::GetNeededWeaponType(Choice.Row.Skill, Type))
		{
			Types.Add(Type);
		}
	}
	GridPieceCount = SkillChoices.Num();
	GridTypes = WoRLoadoutV2Grid::GetTypesPresent(Types);
	bGridFiltered = bGridFiltered && GridTypes.Contains(GridFilter);
	if (bGridFiltered)
	{
		SkillChoices.RemoveAll([this](const FLoadoutScreenChoice &Choice)
							   {
								   EWeaponType Type = EWeaponType::Sword;
								   return !LoadoutV2SkillTiles::GetNeededWeaponType(Choice.Row.Skill, Type) || Type != GridFilter;
							   });
	}
}

void ULoadoutV2ScreenWidget::LogSkillsTab() const
{
	UE_LOG(LogWoRUI, Log, TEXT("%s; shown entry %d; picker %s"), *WoRLoadoutV2Skills::GetSkillsString(SkillsPage), GetSkillEntry(),
		   bSkillsAllLearned ? TEXT("all learned") : TEXT("fits this slot"));
}

void ULoadoutV2ScreenWidget::RefreshInventorySide()
{
	InvFilters = WoRInventoryScreen::GetFilters(InvTab);
	if (!InvFilters.Contains(InvFilter))
	{
		InvFilter = EInventoryScreenFilter::All;
	}
	bOnInvFilters = bOnInvFilters && InvFilters.Num() > 0;
	bGiving = false;
	InvPage = Members.IsValidIndex(MemberIndex) ? WoRInventoryScreen::BuildPage(GetWorld(), Members[MemberIndex].Key, InvTab, InvFilter, InvSort) : FInventoryScreenPage();
	InvSelected = InvPage.Tiles.Num() > 0 ? FMath::Clamp(InvSelected, 0, InvPage.Tiles.Num() - 1) : 0;
	HoveredInvTile = INDEX_NONE;
}

TArray<FLoadoutV2GridTile> ULoadoutV2ScreenWidget::GetInventoryTiles() const
{
	TArray<FLoadoutV2GridTile> Tiles;
	for (const FInventoryScreenTile &Each : InvPage.Tiles)
	{
		FLoadoutV2GridTile &Tile = Tiles.AddDefaulted_GetRef();
		Tile.Icon = Each.Icon;
		if (Tile.Icon.Name.IsEmpty())
		{
			Tile.Icon.Name = Each.Mark;
		}
		Tile.Count = Each.IsStack() ? FMath::Max(Each.Row.Count, 1) : 1;
		Tile.bWorn = Each.bWorn;
		Tile.bFightItem = Each.bFightItem;
	}
	return Tiles;
}

void ULoadoutV2ScreenWidget::RefreshInventoryActions()
{
	InvFacts.Reset();
	InvActions.Reset();
	InvConvertAction = INDEX_NONE;
	if (!IsInventoryBox() || IsAboveInventoryTiles() || !InvPage.Tiles.IsValidIndex(InvSelected) || !Members.IsValidIndex(MemberIndex))
	{
		bGiving = false;
		return;
	}
	const FInventoryScreenTile &Tile = InvPage.Tiles[InvSelected];
	const FName Member = Members[MemberIndex].Key;
	InvFacts = WoRInventoryScreen::BuildFacts(GetWorld(), Member, Tile);
	if (bGiving)
	{
		for (const FInventoryScreenReceiver &Receiver : WoRInventoryScreen::BuildReceivers(GetWorld(), Member, Tile))
		{
			InvActions.Add({Receiver.Note.IsEmpty() ? Receiver.Name : FText::Format(LOCTEXT("GiveReceiver", "{0}  ·  {1}"), Receiver.Name, Receiver.Note),
							Receiver.Refusal, Receiver.Key});
		}
		GiveSelected = InvActions.IsEmpty() ? 0 : FMath::Clamp(GiveSelected, 0, InvActions.Num() - 1);
		return;
	}
	if (IsOnPouch())
	{
		InvActions.Add({Tile.bFightItem ? LOCTEXT("ActionUnpick", "{Confirm}  Unpick (leave in the bag)") : LOCTEXT("ActionPick", "{Confirm}  Pick as a fight item"),
						WoRInventoryScreen::GetFightPickRefusal(GetWorld(), Member, Tile)});
	}
	else
	{
		InvActions.Add({LOCTEXT("ActionEquipOn", "{Confirm}  Equip on…"),
						Tile.IsStack() ? LOCTEXT("EquipStackRefusal", "Crystals and stones go in a socket: open the socket on the Equipment page.") : FText::GetEmpty()});
	}
	const TArray<FInventoryScreenVerb> Verbs = WoRInventoryScreen::BuildVerbs(GetWorld(), Member, InvTab, Tile);
	const FInventoryScreenVerb *Give = Verbs.FindByPredicate([](const FInventoryScreenVerb &Verb) { return Verb.Verb == EInventoryVerb::Give; });
	InvActions.Add({LOCTEXT("ActionGiveTo", "{Toggle}  Give to…"), Give ? Give->Refusal : LOCTEXT("GiveNone", "Nothing gives this yet.")});
	InvActions.Add({LOCTEXT("ActionSell", "Sell"), LOCTEXT("SellAtBlacksmith", "Sold at the Blacksmith.")});
	// Q-655
	if (!IsOnPouch() && !Tile.bWorn)
	{
		if (Tile.IsSet())
		{
			InvActions.Add({LOCTEXT("ActionBreakDown", "Break down"), FText::GetEmpty()});
		}
		else if (LoadoutV2PieceOptions::CanStrip(WoRGive::FindMemberInventory(GetWorld(), Member), Tile.Row.GearID))
		{
			InvActions.Add({LOCTEXT("ActionStripSockets", "Strip sockets"), FText::GetEmpty()});
		}
	}
	// S-71 (S-35 PIE check 2): Convert to Essence comes from the shared verbs (WoRInventoryScreen::BuildVerbs), its refusal with it
	if (const FInventoryScreenVerb *Convert = Verbs.FindByPredicate([](const FInventoryScreenVerb &Verb) { return Verb.Verb == EInventoryVerb::ConvertToEssence; }))
	{
		InvConvertAction = InvActions.Add({WoRGameNames::GetInventoryVerbName(EInventoryVerb::ConvertToEssence), Convert->Refusal});
	}
}

void ULoadoutV2ScreenWidget::PressConvertToEssence()
{
	const FInventoryScreenTile Tile = InvPage.Tiles[InvSelected];
	const int32 Essence = WoRInventoryVerbs::GetConvertEssence(GetWorld(), Tile.Row);  // read before the piece is gone
	const FText Refusal = WoRInventoryVerbs::Run(GetWorld(), EInventoryVerb::ConvertToEssence, Members[MemberIndex].Key, NAME_None, Tile.Row, 1);
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] Convert to Essence %s: %s"), *Tile.Name.ToString(), Refusal.IsEmpty() ? TEXT("converted") : *Refusal.ToString());
	Message = Refusal.IsEmpty() ? FText::Format(LOCTEXT("ConvertedToEssence", "Converted {0} to {1} {2}."), Tile.Name, Essence,
												WoRGameNames::GetCurrencyName(ECurrencyType::GearEssence))
								: Refusal;
	RefreshData();
}

void ULoadoutV2ScreenWidget::RefreshDetails()
{
	Details.Reset();
	RefreshInventoryActions();
	if (IsInventoryBox())
	{
		// D-249
		const int32 TileIndex = GetInventoryBoxTile();
		if (IsAboveInventoryTiles() || !InvPage.Tiles.IsValidIndex(TileIndex))
		{
			return;
		}
		const FInventoryScreenTile &Tile = InvPage.Tiles[TileIndex];
		FLoadoutV2DetailLine &Piece = Details.AddDefaulted_GetRef();
		Piece.Kind = ELoadoutV2DetailKind::Piece;
		Piece.Label = Tile.Name;
		Piece.Value = Tile.Tier;
		Piece.Icon = Tile.Icon;
		Piece.TypeName = Tile.KindLine;
		Piece.bHasTier = !Tile.Tier.IsEmpty();
		Piece.Tier = Tile.TierValue;
		for (const FLoadoutScreenDetail &Detail : Tile.Details)
		{
			if (Detail.Label.IsEmpty())
			{
				Details.Add(WoRLoadoutV2::MakeNoteLine(Detail.Value));
				continue;
			}
			FLoadoutV2DetailLine &Line = Details.AddDefaulted_GetRef();
			Line.Label = Detail.Label;
			Line.Value = Detail.Value;
		}
		if (!Tile.Note.IsEmpty())
		{
			Details.Add(WoRLoadoutV2::MakeNoteLine(Tile.Note));
		}
		return;
	}
	if (Mode == ELoadoutV2Mode::WindowItems || Mode == ELoadoutV2Mode::WindowAsk)
	{
		if (Items.IsValidIndex(GetBoxLine()))
		{
			Details = BuildItemDetails(Items[GetBoxLine()]);
		}
		return;
	}
	if (Mode == ELoadoutV2Mode::WindowSlots)
	{
		if (Slots.IsValidIndex(GetBoxLine()))
		{
			Details = BuildSlotDetails(Slots[GetBoxLine()]);
		}
		return;
	}
	if (IsOnSkillsTab())
	{
		const int32 Line = GetBoxLine();
		const FLoadoutScreenRow *Row = Mode == ELoadoutV2Mode::SkillPicker ? (SkillChoices.IsValidIndex(Line) ? &SkillChoices[Line].Row : nullptr)
									 : SkillRows.IsValidIndex(Line)		   ? WoRLoadoutV2Skills::FindRow(SkillsPage, SkillRows[Line])
																		   : nullptr;
		if (Row)
		{
			Details = WoRLoadoutV2Skills::BuildSkillDetails(Row->Skill, bSimpleView, Row->KindLine);
		}
		return;
	}
	if (const FLoadoutV2InventoryRow *Row = GetInventoryRow(GetBoxLine()))
	{
		switch (Row->Kind)
		{
		case ELoadoutV2InventoryRowKind::Weapon:
			Details = WoRLoadoutV2::BuildWeaponDetails(Row->Weapon, bSimpleView);
			break;
		case ELoadoutV2InventoryRowKind::Adapter:
			Details = WoRLoadoutV2::BuildAdapterDetails(Row->Adapter, bSimpleView);
			break;
		case ELoadoutV2InventoryRowKind::Evolution:
			Details = WoRLoadoutV2::BuildAttachmentDetails(WoRLoadoutV2::MakeEvolutionAttachment(Row->Evolution), bSimpleView);
			break;
		case ELoadoutV2InventoryRowKind::Crystal:
			Details = WoRLoadoutV2::BuildAttachmentDetails(Row->Crystal, bSimpleView);
			break;
		default:
			break;
		}
		if (!Details.IsEmpty() && (Row->Kind == ELoadoutV2InventoryRowKind::Evolution || Row->Kind == ELoadoutV2InventoryRowKind::Crystal))
		{
			Details[0].Icon = WoRIcons::AsLoose(Details[0].Icon);
		}
		return;
	}
	if (const FLoadoutV2ListRow *Row = GetListRow(GetBoxLine()); Row && Row->Kind == ELoadoutV2ListRowKind::Item)
	{
		constexpr bool bNoCells = true;
		Details = Page.Items.IsValidIndex(Row->Index) ? WoRLoadoutV2::BuildAttachmentDetails(Page.Items[Row->Index].Piece, bNoCells) : TArray<FLoadoutV2DetailLine>();
		return;
	}
	else if (Row && Row->Kind == ELoadoutV2ListRowKind::Innate)
	{
		Details = WoRLoadoutV2::BuildInnateDetails(Page.InnateElement);
		return;
	}
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	const FLoadoutV2Entry *Entry = GetFocusedEntry();
	if (Entry && FindActive(Loadout, Inventory, Active))
	{
		Details = WoRLoadoutV2::BuildEntryDetails(*Active, *Entry, bSimpleView);
	}
}

int32 ULoadoutV2ScreenWidget::GetLineCount() const
{
	switch (Mode)
	{
	case ELoadoutV2Mode::Options:
		return LoadoutV2ScreenStyle::OptionCount;
	case ELoadoutV2Mode::Saved:
		return Saved.Rows.Num();
	case ELoadoutV2Mode::WindowKind:
		return Kinds.Num();
	case ELoadoutV2Mode::WindowSlots:
		return Slots.Num();
	case ELoadoutV2Mode::SkillRows:
		return SkillRows.Num();
	case ELoadoutV2Mode::SkillPicker:
		return SkillChoices.Num();
	case ELoadoutV2Mode::WindowItems:
	case ELoadoutV2Mode::WindowAsk:
	case ELoadoutV2Mode::ApparelItems:
		return Items.Num();
	case ELoadoutV2Mode::CosmeticChoices:
		return CosmeticChoices.Num();
	case ELoadoutV2Mode::List:
	default:
		if (Tab == ELoadoutV2Tab::Inventory)
		{
			return InventoryPage.Rows.Num();
		}
		if (Tab == ELoadoutV2Tab::Apparel)
		{
			const int32 Worn = GetWornApparelCount();
			return Worn + (Worn < ApparelRows.Num() ? 1 : 0);
		}
		return ListRows.Num();
	}
}

FText ULoadoutV2ScreenWidget::GetLineName(int32 Line) const
{
	using namespace LoadoutV2ScreenStyle;
	switch (Mode)
	{
	case ELoadoutV2Mode::Options:
		switch (OptionOrder[Line])
		{
		case ELoadoutV2Option::SetActive:
			return LOCTEXT("OptionSetActive", "Set active");
		case ELoadoutV2Option::Skills:
			return LOCTEXT("OptionSkills", "Skills");
		case ELoadoutV2Option::SavedLoadouts:
			return LOCTEXT("OptionSaved", "Saved loadouts");
		case ELoadoutV2Option::RemoveAllGear:
			return LOCTEXT("OptionRemoveAll", "Remove all gear");
		case ELoadoutV2Option::Help:
			return LOCTEXT("OptionHelp", "Help");
		case ELoadoutV2Option::CosmeticsShortcuts:
		default:
			return LOCTEXT("OptionCosmetics", "Cosmetics shortcuts");
		}
	case ELoadoutV2Mode::Saved:
		return Saved.Rows.IsValidIndex(Line) ? Saved.Rows[Line].Name : FText::GetEmpty();
	case ELoadoutV2Mode::WindowKind:
		return Kinds.IsValidIndex(Line) ? Kinds[Line].Name : FText::GetEmpty();
	case ELoadoutV2Mode::WindowSlots:
	{
		if (!Slots.IsValidIndex(Line))
		{
			return FText::GetEmpty();
		}
		// D-257, D-248
		return LoadoutV2ScreenStyle::IsSlotFilled(Draft, Slots[Line]) ? GetSlotValue(Slots[Line]) : GetSlotName(Slots[Line]);
	}
	case ELoadoutV2Mode::SkillRows:
	{
		if (SkillRows.IsValidIndex(Line) && SkillRows[Line].bHeader && SkillsPage.Entries.IsValidIndex(SkillRows[Line].Entry))
		{
			const FLoadoutV2SkillEntry &Entry = SkillsPage.Entries[SkillRows[Line].Entry];
			// S-63: innate spells are bought with points (D-240), so their section counts points, not places
			return Entry.bInnate ? Entry.Header : FText::Format(LOCTEXT("SkillSectionName", "{0}  {1}/{2}"), Entry.Name, Entry.Filled, Entry.Total);
		}
		if (SkillRows.IsValidIndex(Line) && SkillRows[Line].bAdd)
		{
			return LOCTEXT("AddSkill", "+ Add skill");  // Q-643
		}
		const FLoadoutScreenRow *Row = SkillRows.IsValidIndex(Line) ? WoRLoadoutV2Skills::FindRow(SkillsPage, SkillRows[Line]) : nullptr;
		return Row && Row->Skill ? Row->Name : LOCTEXT("EmptySlotName", "Empty slot");
	}
	case ELoadoutV2Mode::SkillPicker:
		return SkillChoices.IsValidIndex(Line) ? SkillChoices[Line].Row.Name : FText::GetEmpty();
	case ELoadoutV2Mode::WindowItems:
	case ELoadoutV2Mode::WindowAsk:
	case ELoadoutV2Mode::ApparelItems:
		if (!Items.IsValidIndex(Line))
		{
			return FText::GetEmpty();
		}
	{
		if (Items[Line].TierText.IsEmpty())
		{
			return Items[Line].Name;
		}
		const FLineIcons Icons = GetLineIcons(Line);
		const bool bTierBadge = Icons.bHasTier && WoRIcons::GetTierBadge(Icons.Tier) != nullptr;
		return bTierBadge ? Items[Line].Name : FText::Format(LOCTEXT("SocketItemName", "{0}  {1}"), Items[Line].Name, Items[Line].TierText);
	}
	case ELoadoutV2Mode::CosmeticChoices:
		return CosmeticChoices.IsValidIndex(Line) ? CosmeticChoices[Line].Name : FText::GetEmpty();
	case ELoadoutV2Mode::List:
	default:
		if (const FLoadoutV2InventoryRow *Row = GetInventoryRow(Line))
		{
			return !Row->bHasTier || WoRIcons::GetTierBadge(Row->Tier) ? Row->Name
																	  : FText::Format(LOCTEXT("InventoryNameTier", "{0}  {1}"), Row->Name, WoRGameNames::GetTierLetter(Row->Tier));
		}
		if (Tab == ELoadoutV2Tab::Cosmetics)
		{
			const FLoadoutV2ListRow *Row = GetListRow(Line);
			const FLoadoutCosmeticRow *Cosmetic = GetCosmeticRow(Line);
			return Cosmetic ? Cosmetic->Name : Row && Row->Kind == ELoadoutV2ListRowKind::CosmeticHeader ? WoRLoadoutCosmetics::GetPlaceName(WoRLoadoutCosmetics::GetPlaces()[Row->Index]) : FText::GetEmpty();
		}
		if (Tab == ELoadoutV2Tab::Apparel)
		{
			if (Line < GetWornApparelCount() && ApparelRows.IsValidIndex(Line))
			{
				return GetApparelPlaceName(Line);
			}
			return LOCTEXT("AddApparel", "+ Add apparel");
		}
		if (const FLoadoutV2ListRow *Row = GetListRow(Line); Row && Row->Kind != ELoadoutV2ListRowKind::Entry && Row->Kind != ELoadoutV2ListRowKind::AddFrame)
		{
			switch (Row->Kind)
			{
			case ELoadoutV2ListRowKind::GearHeader:
			case ELoadoutV2ListRowKind::ApparelHeader:
			case ELoadoutV2ListRowKind::ItemsHeader:
			{
				const FText Section = Row->Kind == ELoadoutV2ListRowKind::GearHeader		? LOCTEXT("SectionGear", "Gear")
									  : Row->Kind == ELoadoutV2ListRowKind::ApparelHeader ? LOCTEXT("SectionApparel", "Apparel")
																						  : LOCTEXT("SectionItems", "Items");
				return FText::Format(LOCTEXT("SectionNameCount", "{0}  {1}"), Section, WoRLoadoutV2::GetSectionLine(Page, Row->Kind));
			}
			case ELoadoutV2ListRowKind::Apparel:
				return GetApparelPlaceName(Row->Index);
			case ELoadoutV2ListRowKind::AddApparel:
				return LOCTEXT("AddApparel", "+ Add apparel");
			case ELoadoutV2ListRowKind::Innate:
				return WoRGameNames::GetElementName(Page.InnateElement);
			case ELoadoutV2ListRowKind::Item:
			default:
				return Page.Items.IsValidIndex(Row->Index) ? Page.Items[Row->Index].Name : FText::GetEmpty();
			}
		}
		if (const FLoadoutV2Entry *Found = GetRowEntry(Line))
		{
			const FLoadoutV2Entry &Entry = *Found;
			const bool bBadge = Entry.SocketBadges.Num() > 0 && FindIcon(Entry.SocketBadges[0]) != nullptr;
			const FText Name = bBadge ? Entry.Name : NameWithSocket(Entry.Name, Entry.SocketName);
			// D-248
			return Entry.Kind != ELoadoutV2EntryKind::Evolution || WoRIcons::GetTierBadge(Entry.Tier)
					   ? Name
					   : FText::Format(LOCTEXT("EntryNameTier", "{0}  {1}"), Name, WoRGameNames::GetTierLetter(Entry.Tier));
		}
		return LOCTEXT("AddWeapon", "+ Add equipment");
	}
}

FText ULoadoutV2ScreenWidget::GetLineSubName(int32 Line) const
{
	if (Mode == ELoadoutV2Mode::WindowSlots && Slots.IsValidIndex(Line) && LoadoutV2ScreenStyle::IsSlotFilled(Draft, Slots[Line]))
	{
		switch (Slots[Line])
		{
		case ELoadoutV2Slot::MainHand:
			return WoRLoadoutV2Grid::GetTypeTierLine(WoRGameNames::GetHeldWeaponTypeName(Draft.MainHand.Weapon), Draft.MainHand.Tier);
		case ELoadoutV2Slot::OffHand:
			return WoRLoadoutV2Grid::GetTypeTierLine(WoRGameNames::GetHeldWeaponTypeName(Draft.OffHand.Weapon), Draft.OffHand.Tier);
		case ELoadoutV2Slot::Adapter:
			return WoRLoadoutV2Grid::GetTypeTierLine(WoRGameNames::GetAdapterWord(), Draft.Adapter.Tier);
		case ELoadoutV2Slot::Evolution:
			return WoRLoadoutV2::GetEvolutionCrystalLine(Draft.Socket1.Evolution.Item, Draft.Socket1.Evolution.Tier);
		default:
			return FText::GetEmpty();
		}
	}
	if (const FLoadoutV2ListRow *Row = GetListRow(Line); Row && Row->Kind == ELoadoutV2ListRowKind::Innate)
	{
		return LOCTEXT("InnateSubName", "Innate element");
	}
	else if (Row && Row->Kind == ELoadoutV2ListRowKind::Item && Page.Items.IsValidIndex(Row->Index) && Page.Items[Row->Index].bHasTier)
	{
		return WoRGameNames::GetTierLetter(Page.Items[Row->Index].Tier);
	}
	if (const FLoadoutV2Entry *Found = GetRowEntry(Line))
	{
		const FLoadoutV2Entry &Entry = *Found;
		return Entry.Kind == ELoadoutV2EntryKind::Weapon	? WoRLoadoutV2Grid::GetTypeTierLine(Entry.TypeIcon.Name, Entry.Tier)
			 : Entry.Kind == ELoadoutV2EntryKind::Adapter ? WoRLoadoutV2Grid::GetTypeTierLine(WoRGameNames::GetAdapterWord(), Entry.Tier)
														  : Entry.TypeLine;
	}
	return FText::GetEmpty();
}

FText ULoadoutV2ScreenWidget::GetLineDetail(int32 Line) const
{
	using namespace LoadoutV2ScreenStyle;
	switch (Mode)
	{
	case ELoadoutV2Mode::Options:
	{
		const FLoadoutV2Entry *Entry = GetFocusedEntry();
		switch (OptionOrder[Line])
		{
		case ELoadoutV2Option::SetActive:
			return Entry && Entry->Kind == ELoadoutV2EntryKind::Weapon && !Entry->bActive
					   ? FText::FormatNamed(LOCTEXT("OptionSetActiveLine", "{What} becomes the active weapon ({SetActive})"), TEXT("What"), Entry->Name)
					   : LOCTEXT("OptionSetActiveOff", "Focus a weapon entry that isn't active");
		case ELoadoutV2Option::Skills:
			return Entry && Entry->Kind != ELoadoutV2EntryKind::Evolution
					   ? FText::FormatNamed(LOCTEXT("OptionSkillsLine", "{What}'s skill slots ({Skills})"), TEXT("What"), Entry->Name)
					   : LOCTEXT("OptionSkillsOff", "Focus a weapon or an adapter");
		case ELoadoutV2Option::SavedLoadouts:
			return LOCTEXT("OptionSavedList", "Use another, make a new one, duplicate or rename");
		case ELoadoutV2Option::RemoveAllGear:
			return bRemoveAllArmed ? LOCTEXT("OptionRemoveAllArmed", "{Confirm} again: every entry but the first comes out")
								   : LOCTEXT("OptionRemoveAllLine", "Asks first");
		case ELoadoutV2Option::Help:
			return LOCTEXT("OptionHelpLine", "What each part of this screen does");
		case ELoadoutV2Option::CosmeticsShortcuts:
		default:
			return LOCTEXT("OptionCosmeticsLine", "Later");
		}
	}
	case ELoadoutV2Mode::Saved:
		return Saved.Rows.IsValidIndex(Line) ? Saved.Rows[Line].Note : FText::GetEmpty();
	case ELoadoutV2Mode::WindowKind:
		return Kinds.IsValidIndex(Line) ? Kinds[Line].Refusal : FText::GetEmpty();
	case ELoadoutV2Mode::WindowSlots:
		if (!Slots.IsValidIndex(Line))
		{
			return FText::GetEmpty();
		}
		if (const FText Blocker = LoadoutV2ScreenStyle::GetSlotBlocker(Draft, Slots[Line]); !Blocker.IsEmpty())
		{
			return Blocker;
		}
		return LoadoutV2ScreenStyle::IsSlotFilled(Draft, Slots[Line]) ? FText::GetEmpty() : GetSlotValue(Slots[Line]);  // D-257
	case ELoadoutV2Mode::SkillRows:
	{
		if (SkillRows.IsValidIndex(Line) && SkillRows[Line].bHeader)
		{
			return IsSkillSectionOpen(SkillRows[Line].Entry) ? LOCTEXT("SectionOpenMark", "▾") : LOCTEXT("SectionClosedMark", "▸");
		}
		if (SkillRows.IsValidIndex(Line) && SkillRows[Line].bAdd)
		{
			return WoRLoadoutV2Skills::GetAddRowLine(SkillsPage, SkillRows[Line].Entry, SkillRows[Line]);
		}
		const FLoadoutScreenRow *Row = SkillRows.IsValidIndex(Line) ? WoRLoadoutV2Skills::FindRow(SkillsPage, SkillRows[Line]) : nullptr;
		// S-63: the cost leads the line, so a long school name is what gets cut, never the EP (it used to be a tag drawn over this text)
		if (!Row || !Row->Skill)
		{
			return Row ? Row->KindLine : FText::GetEmpty();
		}
		const FText Cost = FText::Format(LOCTEXT("SkillRowCost", "{0} EP"), Row->Skill->BaseEnergyCost);
		return Row->KindLine.IsEmpty() ? Cost : FText::Format(LOCTEXT("SkillRowDetail", "{0} · {1}"), Cost, Row->KindLine);
	}
	case ELoadoutV2Mode::SkillPicker:
		if (!SkillChoices.IsValidIndex(Line))
		{
			return FText::GetEmpty();
		}
		return SkillChoices[Line].Refusal.IsEmpty() ? SkillChoices[Line].Row.KindLine : SkillChoices[Line].Refusal;
	case ELoadoutV2Mode::WindowItems:
	case ELoadoutV2Mode::WindowAsk:
	case ELoadoutV2Mode::ApparelItems:
		if (!Items.IsValidIndex(Line))
		{
			return FText::GetEmpty();
		}
		return Items[Line].Refusal.IsEmpty() ? Items[Line].Line : Items[Line].Refusal;
	case ELoadoutV2Mode::CosmeticChoices:
		return FText::GetEmpty();
	case ELoadoutV2Mode::List:
	default:
		if (Tab == ELoadoutV2Tab::Inventory)
		{
			return FText::GetEmpty();
		}
		if (const FLoadoutCosmeticRow *Cosmetic = GetCosmeticRow(Line))
		{
			return Cosmetic->Shown;
		}
		if (Tab == ELoadoutV2Tab::Apparel)
		{
			const int32 Worn = GetWornApparelCount();
			return Line < Worn && ApparelRows.IsValidIndex(Line)
					   ? FText::GetEmpty()
					   : FText::Format(LOCTEXT("AddApparelLine", "{0}/{1} left"), FText::AsNumber(ApparelRows.Num() - Worn), FText::AsNumber(ApparelRows.Num()));
		}
		if (const FLoadoutV2ListRow *Row = GetListRow(Line))
		{
			switch (Row->Kind)
			{
			case ELoadoutV2ListRowKind::GearHeader:
			case ELoadoutV2ListRowKind::ApparelHeader:
			case ELoadoutV2ListRowKind::ItemsHeader:
			case ELoadoutV2ListRowKind::CosmeticHeader:
				return IsSectionOpen(Row->Kind, Row->Index) ?LOCTEXT("SectionOpenMark", "▾") : LOCTEXT("SectionClosedMark", "▸");
			case ELoadoutV2ListRowKind::AddApparel:
				return FText::Format(LOCTEXT("AddApparelLine", "{0}/{1} left"), FText::AsNumber(Page.ApparelPlaces - Page.ApparelWorn), FText::AsNumber(Page.ApparelPlaces));
			case ELoadoutV2ListRowKind::Innate:
				return LOCTEXT("InnateFixed", "Fixed");
			case ELoadoutV2ListRowKind::AddFrame:
				return Page.AddFrameLine;
			default:
				return FText::GetEmpty();
			}
		}
		return FText::GetEmpty();
	}
}

UTexture2D *ULoadoutV2ScreenWidget::FindIcon(const FLoadoutV2Icon &Icon)
{
	return WoRIcons::Find(Icon);
}

ULoadoutV2ScreenWidget::FLineIcons ULoadoutV2ScreenWidget::GetLineIcons(int32 Line) const
{
	FLineIcons Icons;
	if (const FLoadoutV2InventoryRow *Row = GetInventoryRow(Line))
	{
		Icons.Type = Row->Icon;  // D-257
		Icons.bHasTier = Row->bHasTier;
		Icons.Tier = Row->Tier;
		return Icons;
	}
	if (Mode == ELoadoutV2Mode::List)
	{
		if (const FLoadoutV2Entry *Entry = GetRowEntry(Line))
		{
			Icons.Type = Entry->TypeIcon;
			Icons.Socket1 = Entry->SocketBadges.IsValidIndex(0) ? Entry->SocketBadges[0] : FLoadoutV2Icon();
			Icons.Socket2 = Entry->SocketBadges.IsValidIndex(1) ? Entry->SocketBadges[1] : FLoadoutV2Icon();
			// D-248
			Icons.bHasTier = Entry->Kind == ELoadoutV2EntryKind::Evolution;
			Icons.Tier = Entry->Tier;
		}
		else if (const FLoadoutV2ListRow *Row = GetListRow(Line); Row && Row->Kind == ELoadoutV2ListRowKind::Item && Page.Items.IsValidIndex(Row->Index))
		{
			Icons.Type = Page.Items[Row->Index].Icon;
		}
		else if (Row && Row->Kind == ELoadoutV2ListRowKind::Innate)
		{
			Icons.Type.Kind = ELoadoutV2IconKind::Element;
			Icons.Type.Element = Page.InnateElement;
			Icons.Type.Name = WoRGameNames::GetElementName(Page.InnateElement);
		}
		return Icons;
	}
	if (Mode == ELoadoutV2Mode::WindowSlots && Slots.IsValidIndex(Line) && LoadoutV2ScreenStyle::IsSlotFilled(Draft, Slots[Line]))
	{
		// D-248
		switch (Slots[Line])
		{
		case ELoadoutV2Slot::MainHand:
		case ELoadoutV2Slot::OffHand:
		{
			const FWeaponInventoryEntry &Piece = Slots[Line] == ELoadoutV2Slot::MainHand ? Draft.MainHand : Draft.OffHand;
			Icons.Type.Kind = ELoadoutV2IconKind::WeaponType;
			Icons.Type.WeaponType = Piece.Weapon->WeaponType;
			Icons.Type.Name = WoRGameNames::GetHeldWeaponTypeName(Piece.Weapon);
			break;
		}
		case ELoadoutV2Slot::Adapter:
		{
			FRingInventoryEntry Adapter = Draft.Adapter;
			Adapter.AttachedItem = Draft.Socket1;
			Icons.Type = WoRLoadoutV2::MakeAdapterIcon(Adapter);
			break;
		}
		case ELoadoutV2Slot::Evolution:
		case ELoadoutV2Slot::Socket1:
		case ELoadoutV2Slot::Socket2:
		default:
		{
			const FRuntimeAttachedItem &Item = Slots[Line] == ELoadoutV2Slot::Socket2 ? Draft.Socket2 : Draft.Socket1;
			Icons.Type = WoRLoadoutV2::MakeSocketIcon(Item);  // D-257
			break;
		}
		}
		return Icons;
	}
	if ((Mode != ELoadoutV2Mode::WindowItems && Mode != ELoadoutV2Mode::WindowAsk) || !Items.IsValidIndex(Line))
	{
		return Icons;
	}
	const FLoadoutV2WindowItem &Item = Items[Line];
	if (Item.Weapon.IsValid() && Item.Weapon.Weapon)
	{
		Icons.Type.Kind = ELoadoutV2IconKind::WeaponType;
		Icons.Type.WeaponType = Item.Weapon.Weapon->WeaponType;
		Icons.Type.Name = WoRGameNames::GetHeldWeaponTypeName(Item.Weapon.Weapon);
		return Icons;
	}
	if (Item.Adapter.Ring)
	{
		Icons.Type = WoRLoadoutV2::MakeAdapterIcon(Item.Adapter);  // D-229
		return Icons;
	}
	const FRuntimeAttachedItem Attachment = Item.Evolution.InstanceID.IsValid() ? WoRLoadoutV2::MakeEvolutionAttachment(Item.Evolution) : Item.Socket.Attachment;
	if (!Attachment.IsEmpty())
	{
		const FLoadoutV2Icon Badge = WoRLoadoutV2::MakeSocketIcon(Attachment);
		Icons.Type = Item.IsSlotted() ? Badge : WoRIcons::AsLoose(Badge);  // D-256, D-257
		Icons.bHasTier = WoRLoadoutV2::GetAttachmentTier(Attachment, Icons.Tier);
	}
	return Icons;
}

FText ULoadoutV2ScreenWidget::GetLineTag(int32 Line) const
{
	switch (Mode)
	{
	case ELoadoutV2Mode::WindowItems:
	case ELoadoutV2Mode::WindowAsk:
	case ELoadoutV2Mode::ApparelItems:
		if (!Items.IsValidIndex(Line))
		{
			return FText::GetEmpty();
		}
		return Items[Line].bEquipped ? LOCTEXT("EquippedTag", "EQUIPPED") : Line == PickedSocket ? LOCTEXT("PickedTag", "PICKED") : FText::GetEmpty();
	case ELoadoutV2Mode::CosmeticChoices:
		return CosmeticChoices.IsValidIndex(Line) && CosmeticChoices[Line].bPicked ? LOCTEXT("EquippedTag", "EQUIPPED") : FText::GetEmpty();
	case ELoadoutV2Mode::List:
	{
		const FLoadoutV2Entry *Entry = GetRowEntry(Line);
		return Entry && Entry->bActive ? LOCTEXT("ActiveTag", "ACTIVE") : FText::GetEmpty();
	}
	case ELoadoutV2Mode::SkillPicker:
		return SkillChoices.IsValidIndex(Line) && SkillChoices[Line].bSlotted ? LOCTEXT("SlottedTag", "✓ SLOTTED") : FText::GetEmpty();
	default:
		return FText::GetEmpty();
	}
}

const FLoadoutV2Entry *ULoadoutV2ScreenWidget::GetRowEntry(int32 Line) const
{
	const FLoadoutV2ListRow *Row = GetListRow(Line);
	return Row && Row->Kind == ELoadoutV2ListRowKind::Entry && Page.Entries.IsValidIndex(Row->Index) ? &Page.Entries[Row->Index] : nullptr;
}

TArray<FLoadoutV2DetailLine> ULoadoutV2ScreenWidget::BuildSlotDetails(ELoadoutV2Slot GearSlot) const
{
	switch (GearSlot)
	{
	case ELoadoutV2Slot::MainHand:
		return Draft.MainHand.IsValid() ? WoRLoadoutV2::BuildWeaponDetails(Draft.MainHand, bSimpleView)
										: TArray<FLoadoutV2DetailLine>{WoRLoadoutV2::MakeNoteLine(LOCTEXT("MainHandTakes", "Pick the weapon this entry holds."))};
	case ELoadoutV2Slot::OffHand:
		if (const FText Blocker = LoadoutV2ScreenStyle::GetSlotBlocker(Draft, GearSlot); !Blocker.IsEmpty())
		{
			return {WoRLoadoutV2::MakeNoteLine(Blocker)};
		}
		return WoRLoadoutV2::BuildOffHandDetails(Draft.OffHand, bSimpleView);
	case ELoadoutV2Slot::Adapter:
		return Draft.Adapter.Ring ? WoRLoadoutV2::BuildAdapterDetails(Draft.Adapter, bSimpleView)
								  : TArray<FLoadoutV2DetailLine>{WoRLoadoutV2::MakeNoteLine(LOCTEXT("AdapterTakes", "Pick the adapter this entry holds."))};
	case ELoadoutV2Slot::Evolution:
		return Draft.Socket1.IsEmpty() ? TArray<FLoadoutV2DetailLine>{WoRLoadoutV2::MakeNoteLine(LOCTEXT("EvolutionTakes", "Pick the evolution."))}
									   : WoRLoadoutV2::BuildAttachmentDetails(Draft.Socket1, bSimpleView);
	case ELoadoutV2Slot::Socket1:
	case ELoadoutV2Slot::Socket2:
	default:
	{
		const bool bFirst = GearSlot == ELoadoutV2Slot::Socket1;
		return WoRLoadoutV2::BuildSocketDetails(bFirst ? Draft.Socket1 : Draft.Socket2, bFirst, bSimpleView);
	}
	}
}

TArray<FLoadoutV2DetailLine> ULoadoutV2ScreenWidget::BuildItemDetails(const FLoadoutV2WindowItem &Item) const
{
	if (Item.Weapon.IsValid())
	{
		return WoRLoadoutV2::BuildWeaponPickDetails(Item.Weapon, bSimpleView);
	}
	if (Item.Adapter.IsValid())
	{
		return WoRLoadoutV2::BuildAdapterDetails(Item.Adapter, bSimpleView);
	}
	TArray<FLoadoutV2DetailLine> Lines = WoRLoadoutV2::BuildAttachmentDetails(
		Item.Evolution.InstanceID.IsValid() ? WoRLoadoutV2::MakeEvolutionAttachment(Item.Evolution) : Item.Socket.Attachment, bSimpleView);
	if (!Lines.IsEmpty() && !Item.IsSlotted())
	{
		Lines[0].Icon = WoRIcons::AsLoose(Lines[0].Icon);  // D-256
	}
	return Lines;
}

bool ULoadoutV2ScreenWidget::IsLineRefused(int32 Line) const
{
	using namespace LoadoutV2ScreenStyle;
	switch (Mode)
	{
	case ELoadoutV2Mode::Options:
	{
		const ELoadoutV2Option Option = OptionOrder[Line];
		const FLoadoutV2Entry *Entry = GetFocusedEntry();
		const bool bSetActive = Option == ELoadoutV2Option::SetActive && Entry && Entry->Kind == ELoadoutV2EntryKind::Weapon && !Entry->bActive;
		const bool bSkills = Entry && Entry->Kind != ELoadoutV2EntryKind::Evolution;
		return Option == ELoadoutV2Option::CosmeticsShortcuts || (Option == ELoadoutV2Option::SetActive && !bSetActive) ||
			   (Option == ELoadoutV2Option::Skills && !bSkills);
	}
	case ELoadoutV2Mode::WindowKind:
		return Kinds.IsValidIndex(Line) && !Kinds[Line].Refusal.IsEmpty();
	case ELoadoutV2Mode::WindowSlots:
		return Slots.IsValidIndex(Line) && !GetSlotBlocker(Draft, Slots[Line]).IsEmpty();
	case ELoadoutV2Mode::SkillPicker:
		return SkillChoices.IsValidIndex(Line) && !SkillChoices[Line].Refusal.IsEmpty();
	case ELoadoutV2Mode::SkillRows:
		return SkillRows.IsValidIndex(Line) && SkillRows[Line].IsFullAddRow();
	case ELoadoutV2Mode::WindowItems:
	case ELoadoutV2Mode::WindowAsk:
	case ELoadoutV2Mode::ApparelItems:
		return Items.IsValidIndex(Line) && !Items[Line].Refusal.IsEmpty();
	default:
	{
		const FLoadoutV2InventoryRow *Row = GetInventoryRow(Line);
		return Row && !Row->IsPiece();
	}
	}
}

FText ULoadoutV2ScreenWidget::GetTitle() const
{
	if (Mode == ELoadoutV2Mode::List)
	{
		return FText::GetEmpty();
	}
	if (Mode == ELoadoutV2Mode::Options)
	{
		return LOCTEXT("TitleOptions", "Options");
	}
	if (IsOnSkillsTab())
	{
		return Mode == ELoadoutV2Mode::SkillPicker ? FText::Format(LOCTEXT("TitlePicker", "Slot {0} \u00B7 pick a skill"), GetPickedSlotNumber()) : FText::GetEmpty();
	}
	if (Mode == ELoadoutV2Mode::Saved)
	{
		return FText::Format(LOCTEXT("TitleSaved", "Saved loadouts ({0} of {1} of your own)"), FText::AsNumber(Saved.CustomCount), FText::AsNumber(Saved.MaxCustom));
	}
	if (Mode == ELoadoutV2Mode::ApparelItems)
	{
		const FLoadoutScreenRow *Row = GetFocusedApparelRow();
		return Row && Row->Kind == ELoadoutScreenRowKind::Apparel ? FText::Format(LOCTEXT("TitleEdit", "Edit · {0}"), Row->Name) : LOCTEXT("TitleAddApparel", "Add apparel");
	}
	if (Mode == ELoadoutV2Mode::CosmeticChoices)
	{
		const FLoadoutCosmeticRow *Row = GetCosmeticRow(ListSelected);
		return Row ? FText::Format(LOCTEXT("TitleCosmetic", "{0} look"), Row->Name) : FText::GetEmpty();
	}
	const FText Window = bEditing ? FText::Format(LOCTEXT("TitleEdit", "Edit · {0}"), EditEntry.Name) : LOCTEXT("TitleAdd", "Add equipment");
	if (Mode == ELoadoutV2Mode::WindowItems || Mode == ELoadoutV2Mode::WindowAsk)
	{
		return Slots.IsValidIndex(SlotIndex) ? FText::Format(LOCTEXT("TitleSlot", "{0} · {1}"), Window, GetSlotName(Slots[SlotIndex])) : Window;
	}
	return Window;
}

FText ULoadoutV2ScreenWidget::GetHints() const
{
	if (IsOnInventoryPage())
	{
		if (bGiving)
		{
			return LOCTEXT("HintsInventoryGive", "{Arrows}  Pick        {Confirm}  Give        {Back}  Back");
		}
		if (IsInventoryPieceAsked())
		{
			return LOCTEXT("HintsInventoryPieceAsk", "{Arrows}  Yes / No        {Confirm}  Choose        {Back}  No");
		}
		return bOnInvKinds ? LOCTEXT("HintsInventoryKinds", "{Arrows}  Gear / Pouch        {Tabs}  Page        {SubTabs}  Character        {Second}  Sort        {Back}  Back")
			   : IsAboveInventoryTiles()
				   ? LOCTEXT("HintsInventoryFilters", "{Arrows}  Move        {Tabs}  Page        {SubTabs}  Character        {Second}  Sort        {Back}  Back")
			   : IsOnPouch() ? LOCTEXT("HintsInventoryPouch", "{Confirm}  Pick / unpick        {Toggle}  Give        {Tabs}  Page        {SubTabs}  Character        {Second}  Sort        {Back}  Back")
				   : LOCTEXT("HintsInventoryPage", "{Confirm}  Equip on…        {Toggle}  Give        {Tabs}  Page        {SubTabs}  Character        {Second}  Sort        {Back}  Back");
	}
	switch (Mode)
	{
	case ELoadoutV2Mode::Options:
		return LOCTEXT("HintsOptions", "{Confirm}  Select        {Back}  Close");
	case ELoadoutV2Mode::Saved:
		if (bRenaming)
		{
			return LOCTEXT("HintsRenaming", "Enter  Keep the name        Esc  Cancel");
		}
		return Saved.Rows.IsValidIndex(Selected) && Saved.Rows[Selected].IsNewLine()
				   ? LOCTEXT("HintsSavedNew", "{Confirm}  New loadout        {Back}  Back")
				   : LOCTEXT("HintsSaved", "{Confirm}  Use        {Toggle}  Duplicate        {Second}  Rename        {Back}  Back");
	case ELoadoutV2Mode::WindowKind:
		return LOCTEXT("HintsKind", "{Confirm}  Pick        {Back}  Cancel");
	case ELoadoutV2Mode::WindowSlots:
		return LOCTEXT("HintsSlotsB633", "{Confirm}  Open        {Back}  Close");
	case ELoadoutV2Mode::WindowItems:
		if (IsOnGridKinds())
		{
			return LOCTEXT("HintsGridKinds", "{Arrows}  Kind        {Confirm}  To the pieces        {Back}  Back");
		}
		if (IsPieceOptionsOpen())
		{
			return bPieceOptionAsked ? LOCTEXT("HintsPieceOptionAsk", "{Arrows}  Yes / No        {Confirm}  Choose        {Back}  No")
									 : LOCTEXT("HintsPieceOptions", "{Arrows}  Option        {Confirm}  Choose        {Back}  Close");
		}
		if (IsGridOpen() && !GetPieceOptions().IsEmpty())
		{
			// Q-655
			return GridTypes.IsEmpty() ? LOCTEXT("HintsGridOptions", "{Confirm}  Equip        {Toggle}  Compare        {Second}  Options        {Back}  Back")
									   : LOCTEXT("HintsGridOptionsFilter", "{Confirm}  Equip        {Toggle}  Compare        {Second}  Options        {Tabs}  Filter        {Back}  Back");
		}
		if (Items.IsValidIndex(Selected) && Items[Selected].bRestore)
		{
			return LOCTEXT("HintsItemsRestoreB633", "{Confirm}  Restore        {Back}  Back");
		}
		if (IsSocketGrid() && !(Items.IsValidIndex(Selected) && Items[Selected].bEquipped))
		{
			return LOCTEXT("HintsGridSocket", "{Confirm}  Put in        {Toggle}  Compare        {Back}  Back");
		}
		if (IsGridOpen() && !GridTypes.IsEmpty())
		{
			// D-248
			return Items.IsValidIndex(Selected) && Items[Selected].bEquipped
					   ? LOCTEXT("HintsGridEquippedB633", "{Confirm}  Remove        {Toggle}  Compare        {Tabs}  Filter        {Back}  Back")
					   : LOCTEXT("HintsGridB633", "{Confirm}  Equip        {Toggle}  Compare        {Tabs}  Filter        {Back}  Back");
		}
		return Items.IsValidIndex(Selected) && Items[Selected].bEquipped
				   ? LOCTEXT("HintsItemsEquippedB633", "{Confirm}  Remove        {Toggle}  Compare        {Back}  Back")
				   : LOCTEXT("HintsItemsB633", "{Confirm}  Equip        {Toggle}  Compare        {Back}  Back");
	case ELoadoutV2Mode::WindowAsk:
		return LOCTEXT("HintsAsk", "{Confirm}  Attach        {Back}  Not now");
	case ELoadoutV2Mode::SkillRows:
		if (SkillRows.IsValidIndex(Selected) && SkillRows[Selected].bHeader)
		{
			return LOCTEXT("HintsSection", "{Confirm}  Open / close        {Tabs}  Page        {SubTabs}  Character        {Back}  Back");
		}
		if (SkillRows.IsValidIndex(Selected) && SkillRows[Selected].bAdd)
		{
			return LOCTEXT("HintsSkillAdd", "{Confirm}  Add        {Toggle}  {ViewName}        {Tabs}  Page        {SubTabs}  Character        {Back}  Back");
		}
		return LOCTEXT("HintsSkillRows", "{Confirm}  Change        {Second}  Take out        {Toggle}  {ViewName}        {Tabs}  Page        {SubTabs}  Character        {Back}  Back");
	case ELoadoutV2Mode::SkillPicker:
		if (IsOnSkillFits())
		{
			return LOCTEXT("HintsSkillFits", "{Arrows}  Fits / all        {Confirm}  To the skills        {Back}  Cancel");
		}
		return GridTypes.IsEmpty() ? LOCTEXT("HintsSkillPicker", "{Confirm}  Put in slot        {Toggle}  {ViewName}        {Back}  Cancel")
								   : LOCTEXT("HintsSkillPickerFilter", "{Confirm}  Put in slot        {Tabs}  Filter        {Toggle}  {ViewName}        {Back}  Cancel");
	case ELoadoutV2Mode::ApparelItems:
		return Items.IsValidIndex(Selected) && Items[Selected].bEquipped ? LOCTEXT("HintsApparelEquipped", "{Confirm}  Remove        {Back}  Back")
																		 : LOCTEXT("HintsApparelItems", "{Confirm}  Pick        {Back}  Back");
	case ELoadoutV2Mode::CosmeticChoices:
		return LOCTEXT("HintsCosmeticChoices", "{Confirm}  Wear        {Back}  Back");
	case ELoadoutV2Mode::List:
	default:
	{
		if (const FLoadoutV2ListRow *Lit = GetListRow(Selected); Tab == ELoadoutV2Tab::Cosmetics && !(Lit && IsLoadoutV2SectionHeader(Lit->Kind)))
		{
			return LOCTEXT("HintsCosmetics", "{Confirm}  Change look        {Tabs}  Page        {SubTabs}  Character        {Back}  Back");
		}
		if (const FLoadoutV2ListRow *Row = GetListRow(Selected); Row && Row->Kind != ELoadoutV2ListRowKind::Entry && Row->Kind != ELoadoutV2ListRowKind::AddFrame && !IsOnApparelLine())
		{
			const bool bHeader = IsLoadoutV2SectionHeader(Row->Kind);
			return bHeader ? LOCTEXT("HintsSection", "{Confirm}  Open / close        {Tabs}  Page        {SubTabs}  Character        {Back}  Back")
						   : LOCTEXT("HintsFixedRow", "{Tabs}  Page        {SubTabs}  Character        {Back}  Back");
		}
		if (IsOnAddFrame() || (Tab == ELoadoutV2Tab::Apparel && Selected >= GetWornApparelCount()) ||
			(IsOnApparelLine() && ListRows[Selected].Kind == ELoadoutV2ListRowKind::AddApparel))
		{
			return LOCTEXT("HintsFrame", "{Confirm}  Equip        {Second}  Options        {SubTabs}  Character        {Back}  Back");
		}
		if (Tab == ELoadoutV2Tab::Inventory)
		{
			return LOCTEXT("HintsInventory", "{Confirm}  Wear        {Toggle}  {ViewName}        {Tabs}  Tab        {SubTabs}  Character        {Back}  Back");
		}
		const FLoadoutV2Entry *Entry = GetFocusedEntry();
		const bool bCanSetActive = Entry && Entry->Kind == ELoadoutV2EntryKind::Weapon && !Entry->bActive && Page.Entries.ContainsByPredicate(
																														[](const FLoadoutV2Entry &Each) { return Each.bActive; });
		if (Tab == ELoadoutV2Tab::Apparel || IsOnApparelLine())
		{
			return LOCTEXT("HintsApparelList", "{Confirm}  Change / Remove        {Toggle}  {ViewName}        {Second}  Options        {Back}  Back");
		}
		if (bCanSetActive)
		{
			return LOCTEXT("HintsListActive", "{Confirm}  Edit        {Toggle}  {ViewName}        {SetActive}  Set active        {Skills}  Skills        {Second}  Options        {Back}  Back");
		}
		return Entry && Entry->Kind != ELoadoutV2EntryKind::Evolution
				   ? LOCTEXT("HintsListSkills", "{Confirm}  Edit        {Toggle}  {ViewName}        {Skills}  Skills        {Second}  Options        {Back}  Back")
				   : LOCTEXT("HintsList", "{Confirm}  Edit        {Toggle}  {ViewName}        {Second}  Options        {Back}  Back");
	}
	}
}

void ULoadoutV2ScreenWidget::RefreshView()
{
	using namespace LoadoutV2ScreenStyle;
	++FullRefreshCount;
	// a request's options only: once the player leaves them (a pick, Saved loadouts and back), Back works as usual
	bBackClosesOptions = bBackClosesOptions && Mode == ELoadoutV2Mode::Options;
	if (!IsPieceOptionsOpen())
	{
		PieceOptionsLine = INDEX_NONE;
		bPieceOptionAsked = false;
	}
	SyncYesNoBox();
	ItemFades.Reset();
	HoverChipKey = GetHoverChipKey();
	if (!IsLoadoutAtTopLevel())
	{
		// D-249
		bLoadoutOpen = true;
		bOnLoadoutSide = true;
	}
	RefreshDetails();
	if (!ListBox)
	{
		return;
	}
	TArray<FChipState> MemberStates;
	for (const FLoadoutScreenMember &Member : Members)
	{
		MemberStates.Add(FChipState{Member.Name});
	}
	SetChips(MemberChips, MemberStates, MemberIndex, HoveredMemberChip);
	// OBSOLETE (D-249; delete after Crown's PIE pass): ELoadoutV2Tab::Inventory (B-531's list), RefreshInventory, WearFromInventory, IsOnInventoryList: the Inventory chip is the Inventory page now.
	SetChips(TabChips, BuildTabChips(),
			 !bLoadoutOpen ? LoadoutV2Chip_Inventory : Tab == ELoadoutV2Tab::Cosmetics ? LoadoutV2Chip_Cosmetics : Tab == ELoadoutV2Tab::Apparel ? LoadoutV2Chip_Apparel : Tab == ELoadoutV2Tab::Skills ? LoadoutV2Chip_Skills : LoadoutV2Chip_Weapons,
			 HoveredTabChip);
	SetShown(LoadoutNameText, bLoadoutOpen);
	const int32 InvKind = static_cast<int32>(Algo::IndexOf(InventoryTabOrder, InvTab));
	for (int32 Index = 0; Index < InvTabChips.Labels.Num(); ++Index)
	{
		if (UTextBlock *Label = InvTabChips.Labels[Index].Get())
		{
			Label->SetText(WoRInventoryScreen::GetTabName(InventoryTabOrder[Index]));
			Label->SetColorAndOpacity(FSlateColor(Index == InvKind ? TextColor : Index == HoveredInvTab ? CyanColor : DimColor));
		}
		InvKindUnderlines[Index]->SetVisibility(Index == InvKind ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	InvKindsPlate->SetBrushColor(bOnInvKinds ? FocusColor : PlateColor);
	const TArray<ELoadoutV2PieceKind> GridKinds = GetGridKinds();
	const int32 LitGridKind = GridKinds.IndexOfByKey(GetGridKind());
	for (int32 Index = 0; Index < GridKindChips.Labels.Num(); ++Index)
	{
		const bool bKindShown = GridKinds.IsValidIndex(Index);
		if (UTextBlock *Label = GridKindChips.Labels[Index].Get())
		{
			Label->SetText(bKindShown ? GetPieceKindName(GridKinds[Index]) : FText::GetEmpty());
			Label->SetColorAndOpacity(FSlateColor(Index == LitGridKind ? TextColor : bKindShown && GetGridKindRefusal(GridKinds[Index]).IsEmpty() ? DimColor : OffColor));
		}
		GridKindUnderlines[Index]->SetVisibility(Index == LitGridKind ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	GridKindsPlate->SetBrushColor(IsOnGridKinds() ? FocusColor : PlateColor);
	LoadoutNameText->SetText(LoadoutName);
	SetShown(SkillFitsPlate, Mode == ELoadoutV2Mode::SkillPicker);
	for (int32 Index = 0; Index < SkillFitsChips.Labels.Num(); ++Index)
	{
		const bool bLit = (Index == SKILL_PICKER_ALL) == bSkillsAllLearned;
		if (UTextBlock *Label = SkillFitsChips.Labels[Index].Get())
		{
			Label->SetText(Index == SKILL_PICKER_ALL ? LOCTEXT("SkillPickerAll", "All learned") : LOCTEXT("SkillPickerFits", "Fits this slot"));
			Label->SetColorAndOpacity(FSlateColor(bLit ? TextColor : DimColor));
		}
		SkillFitsUnderlines[Index]->SetVisibility(bLit ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	SkillFitsPlate->SetBrushColor(IsOnSkillFits() ? FocusColor : PlateColor);
	const FText Title = GetTitle();
	TitleText->SetText(Title);
	SetShown(TitleText, !Title.IsEmpty());
	// D-248
	const bool bGrid = IsGridOpen();
	RefreshGrid(bGrid);
	TOptional<TGuardValue<ELoadoutV2Mode>> RowsMode;
	TOptional<TGuardValue<int32>> RowsSelected;
	TOptional<TGuardValue<int32>> RowsHovered;
	if (bGrid)
	{
		RowsMode.Emplace(Mode, ELoadoutV2Mode::WindowSlots);
		RowsSelected.Emplace(Selected, SlotIndex);
		RowsHovered.Emplace(HoveredLine, INDEX_NONE);
	}
	const int32 Count = GetLineCount();
	while (LineRows.Num() < Count)
	{
		UBorder *Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Row->SetPadding(FMargin(RowPadding));
		UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Row->SetContent(Line);
		UTextBlock *Name = MakeText(WidgetTree, RowFontSize, TextColor, true);
		UTextBlock *Detail = MakeHintText(WidgetTree, LineFontSize, DimColor);
		UTextBlock *Tag = MakeText(WidgetTree, SmallFontSize, CyanColor, true);
		Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		Detail->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		UImage *TypeIcon = MakeIcon(WidgetTree, RowIconSize);
		UImage *TypeCentre = nullptr;
		UOverlay *TypeStack = MakeIconStack(WidgetTree, TypeIcon, RowIconSize, TypeCentre);
		UImage *Socket1Icon = MakeIcon(WidgetTree, BadgeSize);
		UImage *Socket2Icon = MakeIcon(WidgetTree, BadgeSize);
		UImage *TierIcon = MakeIcon(WidgetTree, BadgeSize);
		// D-248
		UTextBlock *SubName = MakeText(WidgetTree, SmallFontSize, DimColor);
		SubName->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		UVerticalBox *NameStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddToColumn(NameStack, Name);
		AddToColumn(NameStack, SubName);
		UHorizontalBox *NameRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(NameRow, TypeStack, FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Center);
		USizeBox *NameSizer = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		NameSizer->AddChild(NameStack);
		AddToRow(NameRow, NameSizer, FMargin(0.0f), VAlign_Center);
		AddToRow(NameRow, TierIcon, FMargin(WordGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
		USizeBox *NameColumn = MakeSized(WidgetTree, NameColumnWidth, 0.0f, NameRow);
		NameColumn->SetClipping(EWidgetClipping::ClipToBounds);
		AddToRow(Line, NameColumn, FMargin(0.0f), VAlign_Center);
		AddToRow(Line, Detail, FMargin(SectionGap, 0.0f, 0.0f, 0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToRow(Line, Tag, FMargin(SectionGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
		AddToRow(Line, Socket1Icon, FMargin(WordGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
		AddToRow(Line, Socket2Icon, FMargin(WordGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
		AddToColumn(ListBox, Row, FMargin(0.0f, 0.0f, 0.0f, RowGap));
		LineRows.Add(Row);
		LineNames.Add(Name);
		LineSubNames.Add(SubName);
		LineNameColumns.Add(NameColumn);
		LineNameSizers.Add(NameSizer);
		LineDetails.Add(Detail);
		LineTags.Add(Tag);
		LineTypeIcons.Add(TypeIcon);
		LineTypeCentres.Add(TypeCentre);
		LineSocket1Icons.Add(Socket1Icon);
		LineSocket2Icons.Add(Socket2Icon);
		LineTierIcons.Add(TierIcon);
	}
	for (int32 Index = 0; Index < LineRows.Num(); ++Index)
	{
		const bool bShown = Index < Count;
		SetShown(LineRows[Index], bShown);
		if (!bShown)
		{
			continue;
		}
		const bool bRefused = IsLineRefused(Index);
		LineRows[Index]->SetBrushColor(GetLineColor(Index, bGrid));
		const bool bWeaponLine = (Mode == ELoadoutV2Mode::WindowItems || Mode == ELoadoutV2Mode::WindowAsk) && Items.IsValidIndex(Index) && Items[Index].Weapon.IsValid();
		LineNames[Index]->SetText(bWeaponLine ? WoRLoadoutV2::GetWeaponRowName(GetLineName(Index), Items[Index].Weapon.Weapon) : GetLineName(Index));
		LineNames[Index]->SetColorAndOpacity(FSlateColor(bRefused ? OffColor : TextColor));
		const FText SubName = GetLineSubName(Index);
		LineSubNames[Index]->SetText(SubName);
		SetShown(LineSubNames[Index], !SubName.IsEmpty());
		const FText Detail = GetLineDetail(Index);
		WoRKeyHints::SetHint(LineDetails[Index], Detail);
		const bool bListMode = Mode == ELoadoutV2Mode::List;
		LineDetails[Index]->SetJustification(bListMode ? ETextJustify::Right : ETextJustify::Left);
		LineDetails[Index]->SetColorAndOpacity(FSlateColor(bRefused && (IsAdding() || Mode == ELoadoutV2Mode::ApparelItems) ? WarnColor : bListMode ? CyanColor : DimColor));
		const FText Tag = GetLineTag(Index);
		LineTags[Index]->SetText(Tag);
		SetShown(LineTags[Index], !Tag.IsEmpty());
		const FLineIcons Icons = GetLineIcons(Index);
		const bool bTypeIcon = SetIcon(LineTypeIcons[Index], FindIcon(Icons.Type));
		SetIcon(LineTypeCentres[Index], bTypeIcon ? WoRIcons::FindCentre(Icons.Type) : nullptr);
		const bool bSocketBadge = SetIcon(LineSocket1Icons[Index], FindIcon(Icons.Socket1));
		const bool bSocket2Badge = SetIcon(LineSocket2Icons[Index], bSocketBadge ? FindIcon(Icons.Socket2) : nullptr);
		const bool bTierBadge = SetIcon(LineTierIcons[Index], Icons.bHasTier ? WoRIcons::GetTierBadge(Icons.Tier) : nullptr);
		UHorizontalBoxSlot *NameSlot = Cast<UHorizontalBoxSlot>(LineNameSizers[Index]->Slot);
		if (bListMode && Tab == ELoadoutV2Tab::Weapons)
		{
			WoRLoadoutV2Grid::FRowParts Parts;
			Parts.bTypeIcon = bTypeIcon;
			Parts.bTierBadge = bTierBadge;
			Parts.SocketBadges = (bSocketBadge ? 1 : 0) + (bSocket2Badge ? 1 : 0);
			Parts.bDetail = !Detail.IsEmpty();
			Parts.bTag = !Tag.IsEmpty();
			WoRLoadoutV2Grid::FRowSizes Sizes;
			Sizes.RowWidth = ListRowWidth;
			Sizes.TypeIcon = RowIconSize;
			Sizes.Badge = BadgeSize + WordGap;
			Sizes.Detail = ListDetailRoom;
			Sizes.Tag = ListTagRoom;
			Sizes.MinName = ListMinNameWidth;
			LineNameColumns[Index]->ClearWidthOverride();
			LineNameSizers[Index]->SetMaxDesiredWidth(WoRLoadoutV2Grid::GetRowNameRoom(Parts, Sizes));
			if (NameSlot)
			{
				NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			}
			continue;
		}
		LineNameColumns[Index]->SetWidthOverride(GridNameColumnWidth);  // D-249
		LineNameSizers[Index]->ClearMaxDesiredWidth();
		if (NameSlot)
		{
			NameSlot->SetSize(FSlateChildSize(bTierBadge ? ESlateSizeRule::Automatic : ESlateSizeRule::Fill));
		}
	}

	// shortcut: the area's height is read on a refresh, so a window resized while a long list is open keeps the old height until the next key or mouse move; follow the geometry itself if that shows.
	const float AreaHeight = ListArea->GetCachedGeometry().GetLocalSize().Y;
	ListSizer->SetMaxDesiredHeight(AreaHeight > 0.0f ? AreaHeight : ListMaxHeight);
	if (AreaHeight <= 0.0f)
	{
		SettleViewNextFrame();
	}
	RowsHovered.Reset();
	RowsSelected.Reset();
	RowsMode.Reset();

	ScrollToSelection();
	RefreshBox();
}

void ULoadoutV2ScreenWidget::RefreshSelection()
{
	using namespace LoadoutV2ScreenStyle;
	++LightRefreshCount;
	RefreshDetails();
	if (!ListBox)
	{
		return;
	}
	const bool bSlotGrid = IsGridOpen();
	const int32 LineCount = FMath::Min(bSlotGrid ? Slots.Num() : GetLineCount(), LineRows.Num());
	for (int32 Index = 0; Index < LineCount; ++Index)
	{
		SetItemColor(LineRows[Index], GetLineColor(Index, bSlotGrid));
	}
	const bool bPickGrid = IsPickGrid();
	const int32 TileCount = FMath::Min(bPickGrid ? GetPickTileCount() : InvPage.Tiles.Num(), GridTiles.Num());
	for (int32 Index = 0; Index < TileCount; ++Index)
	{
		const bool bLocked = bSlotGrid ? !Items[Index].Refusal.IsEmpty() : bPickGrid && !SkillChoices[Index].Refusal.IsEmpty();
		SetItemColor(GridTiles[Index], GetTileColor(Index, bLocked, bPickGrid));
	}
	ScrollToSelection();
	RefreshBox();
}

void ULoadoutV2ScreenWidget::RefreshHover()
{
	if (GetHoverChipKey() != HoverChipKey)
	{
		RefreshView();
		return;
	}
	RefreshSelection();
}

uint32 ULoadoutV2ScreenWidget::GetHoverChipKey() const
{
	return HashCombine(HashCombine(GetTypeHash(HoveredMemberChip), GetTypeHash(HoveredTabChip)), HashCombine(GetTypeHash(HoveredGridTab), GetTypeHash(HoveredInvTab)));
}

FLinearColor ULoadoutV2ScreenWidget::GetLineColor(int32 Index, bool bSlotGrid) const
{
	using namespace LoadoutV2ScreenStyle;
	const int32 Lit = bSlotGrid ? SlotIndex : Selected;
	const int32 Hovered = bSlotGrid ? static_cast<int32>(INDEX_NONE) : HoveredLine;
	// D-249
	const bool bKeysHere = bOnLoadoutSide || bSlotGrid;
	return Index == Lit ? (bKeysHere ? FocusColor : HoverColor) : Index == Hovered ? HoverColor : PlateColor;
}

FLinearColor ULoadoutV2ScreenWidget::GetTileColor(int32 Index, bool bLocked, bool bSlotGrid) const
{
	using namespace LoadoutV2ScreenStyle;
	const int32 Lit = bSlotGrid ? Selected : bOnLoadoutSide || IsAboveInventoryTiles() ? static_cast<int32>(INDEX_NONE) : InvSelected;
	const int32 Hovered = bSlotGrid ? HoveredLine : HoveredInvTile;
	return Index == Lit ? FocusColor : Index == Hovered ? HoverColor : bLocked ? LockedTileColor : PlateColor;
}

void ULoadoutV2ScreenWidget::SetItemColor(UBorder *Item, const FLinearColor &Color)
{
	if (!Item)
	{
		return;
	}
	FItemFade *Fade = ItemFades.FindByPredicate([Item](const FItemFade &Each) { return Each.Item == Item; });
	if (Fade)
	{
		if (Fade->To == Color)
		{
			return;
		}
		Fade->From = Item->GetBrushColor();
		Fade->To = Color;
		Fade->Elapsed = 0.0f;
	}
	else if (Item->GetBrushColor() != Color)
	{
		ItemFades.Add(FItemFade{Item, Item->GetBrushColor(), Color, 0.0f});
	}
	else
	{
		return;
	}
	StartFeelTicker();
}

UBorder *ULoadoutV2ScreenWidget::GetLitItem() const
{
	const bool bPickGrid = IsPickGrid();
	if (bPickGrid || !bOnLoadoutSide)
	{
		const int32 Tile = bPickGrid ? Selected : InvSelected;
		return (bPickGrid || !IsAboveInventoryTiles()) && GridTiles.IsValidIndex(Tile) ? GridTiles[Tile].Get() : nullptr;
	}
	return bLoadoutOpen && LineRows.IsValidIndex(Selected) ? LineRows[Selected].Get() : nullptr;
}

void ULoadoutV2ScreenWidget::PressItem(UBorder *Item)
{
	if (!Item)
	{
		return;
	}
	ItemFades.RemoveAll([Item](const FItemFade &Each)
						{
							if (Each.Item == Item)
							{
								Item->SetBrushColor(Each.To);
								return true;
							}
							return false;
						});
	if (ItemPresses.ContainsByPredicate([Item](const FItemPress &Each) { return Each.Item == Item; }))
	{
		return;
	}
	const FLinearColor Normal = Item->GetBrushColor();
	const FLinearColor Darkened(Normal.R * WoRMenuFeel::PRESS_DARKEN, Normal.G * WoRMenuFeel::PRESS_DARKEN, Normal.B * WoRMenuFeel::PRESS_DARKEN, Normal.A);
	Item->SetBrushColor(Darkened);
	Item->SetRenderTranslation(FVector2D(0.0f, WoRMenuFeel::PRESS_OFFSET));
	ItemPresses.Add(FItemPress{Item, Normal, Darkened, 0.0f});
	StartFeelTicker();
}

float ULoadoutV2ScreenWidget::GetGridScrollTarget() const
{
	return GridGlideElapsed >= 0.0f ? GridGlideTo : GridScroll ? GridScroll->GetScrollOffset() : 0.0f;
}

void ULoadoutV2ScreenWidget::StartFeelTicker()
{
	if (!FeelTicker.IsValid())
	{
		FeelTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaSeconds) { return TickFeel(DeltaSeconds); }));
	}
}

bool ULoadoutV2ScreenWidget::TickFeel(float DeltaSeconds)
{
	for (int32 Index = ItemFades.Num() - 1; Index >= 0; --Index)
	{
		FItemFade &Fade = ItemFades[Index];
		Fade.Elapsed += DeltaSeconds;
		const float Alpha = WoRMenuFeel::EaseOut(Fade.Elapsed / WoRMenuFeel::HIGHLIGHT_FADE_SECONDS);
		const bool bDone = Fade.Elapsed >= WoRMenuFeel::HIGHLIGHT_FADE_SECONDS;
		if (UBorder *Item = Fade.Item.Get())
		{
			Item->SetBrushColor(bDone ? Fade.To : FMath::Lerp(Fade.From, Fade.To, Alpha));
		}
		if (bDone || !Fade.Item.IsValid())
		{
			ItemFades.RemoveAtSwap(Index);
		}
	}
	for (int32 Index = ItemPresses.Num() - 1; Index >= 0; --Index)
	{
		FItemPress &Press = ItemPresses[Index];
		Press.Elapsed += DeltaSeconds;
		if (Press.Elapsed < WoRMenuFeel::PRESS_SECONDS && Press.Item.IsValid())
		{
			continue;
		}
		UBorder *Item = Press.Item.Get();
		const FLinearColor Normal = Press.Normal;
		const bool bStillDark = Item && Item->GetBrushColor() == Press.Darkened;
		ItemPresses.RemoveAtSwap(Index);
		if (Item)
		{
			Item->SetRenderTranslation(FVector2D::ZeroVector);
			if (bStillDark)
			{
				SetItemColor(Item, Normal);
			}
		}
	}
	if (GridGlideElapsed >= 0.0f)
	{
		GridGlideElapsed += DeltaSeconds;
		const float Alpha = WoRMenuFeel::EaseOut(GridGlideElapsed / WoRMenuFeel::SCROLL_GLIDE_SECONDS);
		GridScroll->SetScrollOffset(FMath::Lerp(GridGlideFrom, GridGlideTo, Alpha));
		if (GridGlideElapsed >= WoRMenuFeel::SCROLL_GLIDE_SECONDS)
		{
			GridGlideElapsed = GRID_GLIDE_IDLE;
		}
	}
	if (ItemFades.IsEmpty() && ItemPresses.IsEmpty() && GridGlideElapsed < 0.0f)
	{
		FeelTicker.Reset();
		return false;
	}
	return true;
}

void ULoadoutV2ScreenWidget::ScrollToSelection()
{
	using namespace LoadoutV2ScreenStyle;
	const bool bSlotGrid = IsGridOpen();
	const int32 Line = bSlotGrid ? SlotIndex : Selected;
	const int32 LineCount = bSlotGrid ? Slots.Num() : GetLineCount();
	const uint32 ListKey = HashCombine(HashCombine(GetTypeHash(Line), GetTypeHash(LineCount)), HashCombine(GetTypeHash(static_cast<uint8>(Mode)), GetTypeHash(static_cast<uint8>(Tab))));
	if (ListKey != ScrolledViewKey && bLoadoutOpen && LineRows.IsValidIndex(Line) && Line < LineCount)
	{
		ScrolledViewKey = ListKey;
		ListScroll->ScrollWidgetIntoView(LineRows[Line], /*AnimateScroll=*/true);
	}
	const bool bPickGrid = IsPickGrid();
	const int32 Tile = bPickGrid ? Selected : bOnLoadoutSide || IsAboveInventoryTiles() ? static_cast<int32>(INDEX_NONE) : InvSelected;
	const int32 TileCount = bPickGrid ? GetPickTileCount() : InvPage.Tiles.Num();
	const int32 Columns = GetGridColumns();
	const uint32 PickKey = IsSkillGrid() ? HashCombine(GetTypeHash(SkillRowSelected), GetTypeHash(bSkillsAllLearned)) : GetTypeHash(SlotIndex);
	const uint32 GridKey = HashCombine(HashCombine(HashCombine(GetTypeHash(Tile), GetTypeHash(TileCount)), HashCombine(PickKey, GetTypeHash(static_cast<uint8>(Mode)))),
									   HashCombine(HashCombine(GetTypeHash(Columns), GetTypeHash(static_cast<uint8>(InvTab))),
												   HashCombine(GetTypeHash(static_cast<uint8>(InvFilter)), HashCombine(GetTypeHash(bGridFiltered), GetTypeHash(static_cast<uint8>(GridFilter))))));
	const float ViewHeight = GridScroll->GetCachedGeometry().GetLocalSize().Y;
	if (GridKey != GridScrolledKey && Tile >= 0 && Tile < TileCount && ViewHeight > 0.0f)
	{
		GridScrolledKey = GridKey;
		const float Target = WoRLoadoutV2Grid::ScrollToRow(GetGridScrollTarget(), Tile / Columns, TilePitch, ViewHeight);
		if (Target != GridScroll->GetScrollOffset())
		{
			GridGlideFrom = GridScroll->GetScrollOffset();
			GridGlideTo = Target;
			GridGlideElapsed = 0.0f;
			StartFeelTicker();
		}
		else
		{
			GridGlideElapsed = GRID_GLIDE_IDLE;
		}
	}
}

void ULoadoutV2ScreenWidget::RefreshBox()
{
	using namespace LoadoutV2ScreenStyle;
	struct FBoxLine
	{
		FText Text;
		bool bLit = false;
		FLoadoutV2Icon Icon;
		bool bHasTier = false;
		EItemTier Tier = EItemTier::F_Tier;
		// D-248
		bool bQuiet = false;
		// D-248
		bool bWarn = false;
	};
	TArray<FBoxLine> BoxText;
	FBoxLine BoxType;
	FBoxLine BoxHeader;
	FText &BoxTitle = BoxHeader.Text;
	const bool bPieceBox = (Mode == ELoadoutV2Mode::WindowItems || Mode == ELoadoutV2Mode::WindowAsk || Mode == ELoadoutV2Mode::WindowSlots || IsOnInventoryList() || IsInventoryBox()) &&
						   !Details.IsEmpty();  // D-249
	if (IsInventoryBox() && Details.IsEmpty())
	{
		// D-249
	}
	else if (IsAdding() && !bPieceBox)
	{
		BoxTitle = bEditing ? EditEntry.Name : LOCTEXT("BoxNewEntry", "New entry");
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			const bool bLit = Mode != ELoadoutV2Mode::WindowSlots && Index == SlotIndex;
			BoxText.Add({FText::Format(LOCTEXT("BoxSlotLine", "{0}:  {1}"), GetSlotName(Slots[Index]), GetSlotValue(Slots[Index])), bLit});
		}
	}
	else if (Tab == ELoadoutV2Tab::Cosmetics && !bPieceBox)
	{
		// D-279
		const int32 RowLine = Mode == ELoadoutV2Mode::CosmeticChoices ? ListSelected : Selected;
		const EInfusionLookKind Place = GetCosmeticPlace();
		const FText PlaceLine = Place == EInfusionLookKind::Weapon ? LOCTEXT("BoxCosmeticWeapon", "Shown on the weapon in hand (its crystal)")
							  : Place == EInfusionLookKind::Ring  ? LOCTEXT("BoxCosmeticHand", "Shown on the hand (a ring adapter's crystal)")
																	: LOCTEXT("BoxCosmeticBody", "Shown around the body (Innate, Evolution)");
		if (const FLoadoutCosmeticRow *LitRow = GetCosmeticRow(RowLine))
		{
			const FLoadoutCosmeticRow &Row = *LitRow;
			BoxTitle = Row.Name;
			const FText Look = Mode == ELoadoutV2Mode::CosmeticChoices && CosmeticChoices.IsValidIndex(Selected) ? CosmeticChoices[Selected].Name : Row.Shown;
			BoxText.Add({FText::Format(LOCTEXT("BoxCosmeticLook", "Look   {0}"), Look), true});
			BoxText.Add({PlaceLine, false, {}, false, EItemTier::F_Tier, true});
			BoxText.Add({FText::Format(LOCTEXT("BoxCosmeticOwned", "Owned looks   {0}"), FText::AsNumber(Row.OwnedCount)), false});
		}
		else if (Members.IsValidIndex(MemberIndex))
		{
			BoxTitle = WoRLoadoutCosmetics::GetPlaceName(Place);
			BoxText.Add({PlaceLine, false, {}, false, EItemTier::F_Tier, true});
			if (WoRLoadoutCosmetics::GetSourceElements(GetWorld(), Members[MemberIndex], Place).IsEmpty())
			{
				BoxText.Add({LOCTEXT("BoxCosmeticNone", "No element from this source in the loadout now."), false});
			}
		}
	}
	else if ((Tab == ELoadoutV2Tab::Apparel || IsOnApparelLine()) && !bPieceBox)
	{
		const FLoadoutScreenRow *Place = GetFocusedApparelRow();
		const FLoadoutScreenRow *Row = Mode == ELoadoutV2Mode::ApparelItems ? (Items.IsValidIndex(GetBoxLine()) ? &Items[GetBoxLine()].Socket.Row : nullptr) : Place;
		if (Row && Row->Kind == ELoadoutScreenRowKind::Apparel)
		{
			BoxTitle = Row->Name;
			if (!bSimpleView)
			{
				BoxText.Add({FText::Format(LOCTEXT("BoxApparelKind", "{0}  {1}"), Row->KindLine, Row->Tier), true});
				for (const FLoadoutScreenSocket &Socket : Row->Sockets)
				{
					BoxText.Add({FText::Format(LOCTEXT("BoxStat", "{0}   {1}"), Socket.Label, Socket.bEmpty ? LOCTEXT("SocketEmpty", "empty") : Socket.Name), false});
				}
			}
			// TODO: B-476d: the piece's HP / Defence / Amp lines (tier-scaled in ULoadoutComponent) and its effects' text.
			for (const FLoadoutScreenDetail &Detail : Row->Details)
			{
				BoxText.Add({Detail.Label.IsEmpty() ? Detail.Value : FText::Format(LOCTEXT("BoxStat", "{0}   {1}"), Detail.Label, Detail.Value), false});
			}
			if (!bSimpleView)
			{
				BoxText.Add({Row->CostLine, false});
			}
		}
	}
	else
	{
		const FLoadoutV2Entry *Entry = GetFocusedEntry();
		const bool bSlotBox = bPieceBox && Mode == ELoadoutV2Mode::WindowSlots && Slots.IsValidIndex(GetBoxLine());
		BoxTitle = bSlotBox ? GetSlotName(Slots[GetBoxLine()]) : bPieceBox ? GetLineName(GetBoxLine()) : Entry ? Entry->Name : FText::GetEmpty();
		if ((Mode == ELoadoutV2Mode::SkillRows || Mode == ELoadoutV2Mode::SkillPicker) && Details.IsEmpty())
		{
			const bool bFull = Mode == ELoadoutV2Mode::SkillRows && SkillRows.IsValidIndex(GetBoxLine()) && SkillRows[GetBoxLine()].IsFullAddRow();
			const bool bHeader = Mode == ELoadoutV2Mode::SkillRows && SkillRows.IsValidIndex(GetBoxLine()) && SkillRows[GetBoxLine()].bHeader;
			BoxTitle = bHeader ? GetLineName(GetBoxLine())
					   : bFull ? GetSkillsFullMessage()
							   : LOCTEXT("BoxEmptySlot", "Empty slot: pick a skill for it");
		}
		for (const FLoadoutV2DetailLine &Line : Details)
		{
			FBoxLine BoxLine;
			BoxLine.Icon = Line.Icon;
			switch (Line.Kind)
			{
			case ELoadoutV2DetailKind::Piece:
			{
				// D-248
				BoxLine.bLit = true;
				BoxLine.Text = Line.TypeName.IsEmpty() && Line.bHasTier ? FText::Format(LOCTEXT("BoxPiece", "{0}  {1}"), Line.Label, Line.Value) : Line.Label;
				BoxText.Add(BoxLine);
				if (!Line.TypeName.IsEmpty())
				{
					FBoxLine TypeLine{Line.bHasTier ? WoRLoadoutV2Grid::GetTypeTierLine(Line.TypeName, Line.Tier) : Line.TypeName};
					TypeLine.bQuiet = true;
					BoxText.Add(TypeLine);
				}
				continue;
			}
			case ELoadoutV2DetailKind::Effect:
				BoxLine.Text = FText::Format(LOCTEXT("BoxEffect", "{0}{1}"), FText::FromString(FString::ChrN(Line.Depth * IndentSpaces, TEXT(' '))), Line.Value);
				break;
			case ELoadoutV2DetailKind::Socket:
				if (FindIcon(Line.Icon))
				{
					BoxLine.Text = Line.bHasTier ? FText::Format(LOCTEXT("BoxSocketFilled", "{0} ({1})"), Line.Icon.Name, WoRGameNames::GetTierLetter(Line.Tier)) : Line.Value;
					break;
				}
				[[fallthrough]];
			case ELoadoutV2DetailKind::Stat:
			case ELoadoutV2DetailKind::SkillSlots:
			default:
				BoxLine.Text = FText::Format(LOCTEXT("BoxStat", "{0}   {1}"), Line.Label, Line.Value);
				break;
			}
			BoxText.Add(BoxLine);
		}
		if (!Details.IsEmpty() && Details[0].Kind == ELoadoutV2DetailKind::Piece)
		{
			BoxHeader = BoxText[0];
			BoxText.RemoveAt(0);
			if (BoxText.Num() > 0 && BoxText[0].bQuiet)
			{
				BoxType = BoxText[0];
				BoxText.RemoveAt(0);
			}
		}
		// D-248
		if (IsGridOpen() && Items.IsValidIndex(GetBoxLine()))
		{
			const FLoadoutV2WindowItem &Item = Items[GetBoxLine()];
			FBoxLine Note{Item.Refusal.IsEmpty() ? Item.Line : Item.Refusal};
			Note.bWarn = !Item.Refusal.IsEmpty();
			Note.bQuiet = !Note.bWarn;
			if (!Note.Text.IsEmpty())
			{
				BoxText.Insert(Note, 0);
			}
		}
	}
	BoxTitleText->SetText(BoxTitle);
	BoxTypeText->SetText(BoxType.Text);
	SetIcon(BoxTitleIcon, nullptr);
	SetShown(BoxTypeRow, !BoxType.Text.IsEmpty());
	const bool bTitleTier = SetIcon(BoxTitleTier, BoxHeader.bHasTier ? WoRIcons::GetTierBadge(BoxHeader.Tier) : nullptr);
	if (UHorizontalBoxSlot *TitleSlot = Cast<UHorizontalBoxSlot>(BoxTitleText->Slot))
	{
		TitleSlot->SetSize(FSlateChildSize(bTitleTier ? ESlateSizeRule::Automatic : ESlateSizeRule::Fill));
	}
	DetailsBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	const bool bPicture = SetIcon(BoxPicture, FindIcon(BoxHeader.Icon));
	SetShown(BoxPictureFrame, bPicture);
	while (BoxTexts.Num() < BoxText.Num())
	{
		UHorizontalBox *BoxRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UImage *Icon = MakeIcon(WidgetTree, BoxIconSize);
		UTextBlock *Text = MakeText(WidgetTree, LineFontSize, TextColor);
		UImage *TierIcon = MakeIcon(WidgetTree, BadgeSize);
		AddToRow(BoxRow, Icon, FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Top);
		AddToRow(BoxRow, Text, FMargin(0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToRow(BoxRow, TierIcon, FMargin(WordGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
		AddToColumn(BoxLines, BoxRow, FMargin(0.0f, 0.0f, 0.0f, BoxLineGap));
		BoxRows.Add(BoxRow);
		BoxIcons.Add(Icon);
		BoxTexts.Add(Text);
		BoxTierIcons.Add(TierIcon);
	}
	const bool bAnyBoxIcon = BoxText.ContainsByPredicate([](const FBoxLine &Line) { return FindIcon(Line.Icon) != nullptr; });
	for (int32 Index = 0; Index < BoxTexts.Num(); ++Index)
	{
		const bool bShown = BoxText.IsValidIndex(Index);
		SetShown(BoxRows[Index], bShown);
		if (bShown)
		{
			const FBoxLine &Line = BoxText[Index];
			BoxTexts[Index]->SetText(Line.Text);
			BoxTexts[Index]->SetWrapTextAt(CardTextWidth - (bAnyBoxIcon ? BoxIconSize + WordGap : 0.0f) - (Line.bHasTier ? BadgeSize + WordGap : 0.0f));
			BoxTexts[Index]->SetColorAndOpacity(FSlateColor(Line.bWarn ? WarnColor : Line.bLit ? CyanColor : Line.bQuiet ? DimColor : TextColor));
			SetIcon(BoxIcons[Index], FindIcon(Line.Icon), /*bKeepSpace=*/bAnyBoxIcon);
			const bool bTier = SetIcon(BoxTierIcons[Index], Line.bHasTier ? WoRIcons::GetTierBadge(Line.Tier) : nullptr);
			if (UHorizontalBoxSlot *TextSlot = Cast<UHorizontalBoxSlot>(BoxTexts[Index]->Slot))
			{
				TextSlot->SetSize(FSlateChildSize(bTier ? ESlateSizeRule::Automatic : ESlateSizeRule::Fill));
			}
		}
	}
	RefreshRightPanel();

	FText Compare;
	if (Mode == ELoadoutV2Mode::WindowItems && bComparing && Items.IsValidIndex(Selected) && Slots.IsValidIndex(SlotIndex))
	{
		FLoadoutV2Compare Result;
		FText EquippedName;
		if (BuildEquipCompare(Result, EquippedName))
		{
			Compare = FText::Format(LOCTEXT("CompareLine", "Equipped {0} / Selected {1} · Power {2} / {3} · Cells change {4} · Built-in gained: {5} · lost: {6}"),
									EquippedName, Items[Selected].Name, FText::AsNumber(Result.EquippedPower), FText::AsNumber(Result.SelectedPower),
									FText::AsNumber(Result.CellsChange), JoinNames(Result.BuiltInsGained), JoinNames(Result.BuiltInsLost));
		}
		else
		{
			// TODO: B-476d: Compare for adapters, evolutions and socket pieces (UIScreens: power, element, cells, passive).
			Compare = LOCTEXT("CompareNothing", "Compare shows two weapons: nothing equipped here to set beside it.");
		}
	}
	CompareText->SetText(Compare);
	SetShown(CompareText, !Compare.IsEmpty());
	const FText SlotBlocker = Mode == ELoadoutV2Mode::WindowSlots && Slots.IsValidIndex(Selected) ? GetSlotBlocker(Draft, Slots[Selected]) : FText::GetEmpty();
	const FText MessageLine = PickMessageLine(IsPieceOptionsOpen() ? GetPieceOptionsLine() : Message.IsEmpty() ? SlotBlocker : Message, StandingNote);
	WoRKeyHints::SetHint(MessageText, MessageLine);
	SetShown(MessageText, !MessageLine.IsEmpty());
	FFormatNamedArguments HintArguments;
	HintArguments.Add(TEXT("ViewName"), bSimpleView ? LOCTEXT("ViewFull", "Full") : LOCTEXT("ViewSimple", "Simple"));
	WoRKeyHints::SetHint(HintsText, GetHints(), HintArguments);
}

bool ULoadoutV2ScreenWidget::BuildEquipCompare(FLoadoutV2Compare &OutResult, FText &OutEquippedName) const
{
	if (!Items.IsValidIndex(Selected) || !Slots.IsValidIndex(SlotIndex) || !Items[Selected].Weapon.IsValid())
	{
		return false;
	}
	const ELoadoutV2Slot GearSlot = Slots[SlotIndex];
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if ((GearSlot != ELoadoutV2Slot::MainHand && GearSlot != ELoadoutV2Slot::OffHand) || !FindActive(Loadout, Inventory, Active))
	{
		return false;
	}
	FWeaponInventoryEntry Equipped;
	if (bEditing)
	{
		const FLoadoutV2Draft Current = WoRLoadoutV2::DraftFromEntry(*Active, EditEntry);
		Equipped = GearSlot == ELoadoutV2Slot::MainHand ? Current.MainHand : Current.OffHand;
	}
	else if (GearSlot == ELoadoutV2Slot::MainHand)
	{
		const bool bSecondInHand = Page.Entries.ContainsByPredicate([](const FLoadoutV2Entry &Entry)
																	{ return Entry.bActive && Entry.Place == ELoadoutV2Place::Secondary; });
		Equipped = bSecondInHand ? Active->SecondaryWeapon.WeaponEntry : Active->PrimaryWeapon.WeaponEntry;
	}
	if (!Equipped.IsValid())
	{
		return false;
	}
	OutResult = WoRLoadoutV2::BuildCompare(Equipped, Items[Selected].Weapon);
	OutEquippedName = LoadoutV2ScreenStyle::WeaponName(Equipped);
	return true;
}

void ULoadoutV2ScreenWidget::RefreshRightPanel()
{
	using namespace LoadoutV2ScreenStyle;
	TArray<TPair<FText, FText>> Rows;
	TArray<FLinearColor> Tones;
	const auto AddToned = [&Rows, &Tones](const FText &Label, const FText &Value, const FLinearColor &Tone)
	{
		while (Tones.Num() < Rows.Num())
		{
			Tones.Add(TextColor);
		}
		Rows.Emplace(Label, Value);
		Tones.Add(Tone);
	};
	const auto AddChanges = [&AddToned](const TArray<FCharacterSheetChange> &Changes)
	{
		for (const FCharacterSheetChange &Change : Changes)
		{
			AddToned(Change.Label, Change.Text, Change.bBetter ? GoodColor : BadColor);
		}
	};
	FText Sub;
	if (IsOnInventoryPage())
	{
		if (!IsAboveInventoryTiles() && InvPage.Tiles.IsValidIndex(InvSelected))
		{
			const FInventoryScreenTile &Tile = InvPage.Tiles[InvSelected];
			Sub = bGiving				? FText::Format(LOCTEXT("RightGiving", "Give the {0} to"), Tile.Name)
				  : Tile.Tier.IsEmpty() ? Tile.Name
										: FText::Format(LOCTEXT("RightPiece", "{0}  ·  {1}"), Tile.Name, Tile.Tier);
			for (const FLoadoutScreenDetail &Fact : InvFacts)
			{
				Rows.Emplace(Fact.Label, Fact.Value);
			}
		}
	}
	else if (IsGridOpen() && !IsOnGridKinds() && Items.IsValidIndex(Selected) && !Items[Selected].bEquipped && !Items[Selected].bRestore)
	{
		// Q-641
		const FLoadoutV2WindowItem &Item = Items[Selected];
		Sub = FText::Format(IsSocketGrid() ? LOCTEXT("RightIfPutIn", "If you put in the {0}") : LOCTEXT("RightIfEquip", "If you equip the {0}"), Item.Name);
		FLoadoutV2Compare Result;
		FText EquippedName;
		if (BuildEquipCompare(Result, EquippedName))
		{
			Rows.Emplace(LOCTEXT("RightReplaces", "Replaces"), EquippedName);
			const int32 PowerChange = Result.SelectedPower - Result.EquippedPower;
			if (PowerChange != 0)
			{
				FNumberFormattingOptions Signed;
				Signed.AlwaysSign = true;
				AddToned(LOCTEXT("RightPower", "Power"),
						 FText::Format(LOCTEXT("RightChange", "{0} → {1} ({2})"), Result.EquippedPower, Result.SelectedPower, FText::AsNumber(PowerChange, &Signed)),
						 PowerChange > 0 ? GoodColor : BadColor);
			}
			if (!Result.BuiltInsGained.IsEmpty())
			{
				AddToned(LOCTEXT("RightGained", "Built-in gained"), JoinNames(Result.BuiltInsGained), GoodColor);
			}
			if (!Result.BuiltInsLost.IsEmpty())
			{
				AddToned(LOCTEXT("RightLost", "Built-in lost"), JoinNames(Result.BuiltInsLost), BadColor);
			}
		}
		const TArray<FCharacterSheetChange> Changes = GetLitStatChanges();
		AddChanges(Changes);
		if (Changes.IsEmpty() && Item.Refusal.IsEmpty())
		{
			Rows.Emplace(LOCTEXT("RightStats", "Stats"), LOCTEXT("RightNoStatChange", "no change"));
		}
		if (Item.Weapon.Weapon)
		{
			FWeaponLoadoutEntry Alone;  // Q-640b
			Alone.WeaponEntry = Item.Weapon;
			Rows.Emplace(LOCTEXT("RightSkillSlots", "Skill slots"), FText::AsNumber(Alone.GetSkillSlotCount()));
		}
		if (!Item.Refusal.IsEmpty())
		{
			Rows.Emplace(LOCTEXT("RightCant", "Can't"), Item.Refusal);
		}
	}
	else if (Mode == ELoadoutV2Mode::SkillPicker && !IsOnSkillFits() && SkillChoices.IsValidIndex(Selected) && SkillRows.IsValidIndex(SkillRowSelected) &&
			 SkillsPage.Entries.IsValidIndex(GetSkillEntry()))
	{
		const FLoadoutScreenChoice &Choice = SkillChoices[Selected];
		const FLoadoutV2SkillEntry &Shown = SkillsPage.Entries[GetSkillEntry()];
		const FLoadoutScreenRow *SlotRow = WoRLoadoutV2Skills::FindRow(SkillsPage, SkillRows[SkillRowSelected]);
		const USkillDataBase *Now = SlotRow ? SlotRow->Skill : nullptr;
		const int32 Added = Now ? 0 : 1;
		const FText NowThen = LOCTEXT("RightNowThen", "{0} → {1}");
		Sub = FText::Format(LOCTEXT("RightSkillPick", "Slot {0} on {1}  ·  if you put in {2}"), GetPickedSlotNumber(), Shown.Name, Choice.Row.Name);
		Rows.Emplace(LOCTEXT("RightReplaces", "Replaces"), Now ? SlotRow->Name : LOCTEXT("RightNothing", "nothing (empty slot)"));
		Rows.Emplace(LOCTEXT("RightSkills", "Skills"), FText::Format(NowThen, Shown.Filled, Shown.Filled + Added));
		Rows.Emplace(LOCTEXT("RightSlotsFree", "Slots free"), FText::Format(NowThen, Shown.Total - Shown.Filled, Shown.Total - Shown.Filled - Added));
		if (Choice.Row.Skill)
		{
			Rows.Emplace(LOCTEXT("RightEP", "EP"), FText::Format(NowThen, Now ? FText::AsNumber(Now->BaseEnergyCost) : LOCTEXT("RightNone", "none"),
																 FText::AsNumber(Choice.Row.Skill->BaseEnergyCost)));
		}
		if (Shown.bInnate)
		{
			Rows.Emplace(LOCTEXT("RightPoints", "Points"), FText::Format(NowThen, SkillsPage.Source.Points, Choice.NewSpent));
		}
		if (!Choice.Refusal.IsEmpty())
		{
			Rows.Emplace(LOCTEXT("RightCant", "Can't"), Choice.Refusal);
		}
	}
	else if (Mode == ELoadoutV2Mode::SkillRows && SkillsPage.Entries.IsValidIndex(GetSkillEntry()))
	{
		Sub = SkillsPage.Entries[GetSkillEntry()].Name;
		for (const FLoadoutScreenDetail &Fact : WoRLoadoutV2Skills::BuildEntryFacts(SkillsPage, GetSkillEntry()))
		{
			Rows.Emplace(Fact.Label, Fact.Value);
		}
	}
	else if (const FLoadoutV2ListRow *Row = GetListRow(GetBoxLine()); Row && Row->Kind == ELoadoutV2ListRowKind::Innate)
	{
		// Q-641
		Sub = FText::Format(LOCTEXT("RightInnate", "Your innate element: {0}"), WoRGameNames::GetElementName(Page.InnateElement));
		Rows.Emplace(LOCTEXT("RightInnateSpells", "Generic spells"), FText::Format(LOCTEXT("RightInnateSpellsCast", "cast as {0}"), WoRGameNames::GetElementName(Page.InnateElement)));
		AddChanges(GetLitStatChanges());
	}
	else if (Members.IsValidIndex(MemberIndex))
	{
		Sub = FText::Format(LOCTEXT("RightLoadout", "{0}  ·  {1}"), Members[MemberIndex].Name, LoadoutName);
	}
	SkillButtons.Reset();
	if (Mode == ELoadoutV2Mode::SkillRows && SkillRows.IsValidIndex(Selected) && !SkillRows[Selected].bHeader)
	{
		const FLoadoutScreenRow *Row = WoRLoadoutV2Skills::FindRow(SkillsPage, SkillRows[Selected]);
		SkillButtons.SetNum(SKILL_BUTTON_VIEW + 1);
		SkillButtons[SKILL_BUTTON_CHANGE].Label = LOCTEXT("SkillButtonChange", "{Confirm}  Change this slot");
		SkillButtons[SKILL_BUTTON_TAKE_OUT].Label = LOCTEXT("SkillButtonTakeOut", "{Second}  Take it out");
		SkillButtons[SKILL_BUTTON_TAKE_OUT].Refusal = Row && Row->Skill ? FText::GetEmpty() : LOCTEXT("SkillButtonEmpty", "The slot is empty.");
		if (SkillRows[Selected].bAdd)
		{
			// Q-643
			SkillButtons[SKILL_BUTTON_CHANGE].Label = LOCTEXT("SkillButtonAdd", "{Confirm}  Add a skill");
			SkillButtons[SKILL_BUTTON_CHANGE].Refusal = SkillRows[Selected].IsFullAddRow() ? GetSkillsFullMessage() : FText::GetEmpty();
			SkillButtons[SKILL_BUTTON_TAKE_OUT].Refusal = LOCTEXT("SkillButtonNothing", "Nothing to take out.");
		}
		SkillButtons[SKILL_BUTTON_VIEW].Label = LOCTEXT("SkillButtonView", "{Toggle}  Short / full");
	}
	RightSubText->SetText(Sub);
	while (RightLabels.Num() < Rows.Num())
	{
		UHorizontalBox *Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock *Label = MakeText(WidgetTree, LineFontSize, DimColor);
		Label->SetMinDesiredWidth(RightLabelWidth);
		UTextBlock *Value = MakeText(WidgetTree, LineFontSize, TextColor, true);
		Value->SetJustification(ETextJustify::Right);
		Value->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToRow(Row, Label, FMargin(0.0f), VAlign_Center);
		AddToRow(Row, Value, FMargin(WordGap, 0.0f, 0.0f, 0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToColumn(RightLines, Row, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		RightLabels.Add(Label);
		RightValues.Add(Value);
	}
	for (int32 Index = 0; Index < RightLabels.Num(); ++Index)
	{
		const bool bShown = Rows.IsValidIndex(Index);
		SetShown(RightLabels[Index]->GetParent(), bShown);
		if (bShown)
		{
			RightLabels[Index]->SetText(Rows[Index].Key);
			RightValues[Index]->SetText(Rows[Index].Value);
			RightValues[Index]->SetColorAndOpacity(FSlateColor(Tones.IsValidIndex(Index) ? Tones[Index] : TextColor));
		}
	}
	const TArray<FInventoryAction> &Actions = GetRightActions();
	while (RightButtonPlates.Num() < Actions.Num())
	{
		UBorder *Plate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Plate->SetPadding(FMargin(TabPaddingX, TabPaddingY));
		UVerticalBox *Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Plate->SetContent(Lines);
		UTextBlock *Verb = MakeHintText(WidgetTree, LineFontSize, TextColor, true);
		UTextBlock *Reason = MakeText(WidgetTree, SmallFontSize, WarnColor);
		Reason->SetAutoWrapText(true);
		AddToColumn(Lines, Verb);
		AddToColumn(Lines, Reason);
		AddToColumn(RightButtons, Plate, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		RightButtonPlates.Add(Plate);
		RightButtonTexts.Add(Verb);
		RightButtonReasons.Add(Reason);
	}
	for (int32 Index = 0; Index < RightButtonPlates.Num(); ++Index)
	{
		const bool bShown = Actions.IsValidIndex(Index);
		SetShown(RightButtonPlates[Index], bShown);
		if (!bShown)
		{
			continue;
		}
		const FInventoryAction &Action = Actions[Index];
		const bool bRefused = !Action.Refusal.IsEmpty();
		RightButtonPlates[Index]->SetBrushColor(bGiving && Index == GiveSelected ? FocusColor : PlateColor);
		WoRKeyHints::SetHint(RightButtonTexts[Index], Action.Label);
		RightButtonTexts[Index]->SetColorAndOpacity(FSlateColor(bRefused ? OffColor : TextColor));
		RightButtonReasons[Index]->SetText(Action.Refusal);
		SetShown(RightButtonReasons[Index], bRefused);
	}
	SetShown(RightNoteText, false);
}

void ULoadoutV2ScreenWidget::PressEquipOn()
{
	if (!IsInventoryBox() || IsAboveInventoryTiles() || !InvPage.Tiles.IsValidIndex(InvSelected) || InvActions.IsEmpty())
	{
		return;
	}
	if (!InvActions[ACTION_PRIMARY].Refusal.IsEmpty())
	{
		Message = InvActions[ACTION_PRIMARY].Refusal;
		RefreshView();
		return;
	}
	const FInventoryScreenTile Tile = InvPage.Tiles[InvSelected];
	constexpr int32 APPAREL_PAGE = EQUIPMENT_PAGE + static_cast<int32>(ELoadoutV2Tab::Apparel) - static_cast<int32>(ELoadoutV2Tab::Weapons);
	ShowPage(Tile.Kind == EInventoryScreenKind::Apparel ? APPAREL_PAGE : EQUIPMENT_PAGE);
	PendingEquipGear = Tile.Row.GearID;
	Message = FText::Format(LOCTEXT("EquipOnPick", "Pick where the {0} goes: an entry, then its slot."), Tile.Name);
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] Equip on: %s (%s)"), *Tile.Name.ToString(), *PendingEquipGear.ToString());
	RefreshView();
}

void ULoadoutV2ScreenWidget::PressFightPick()
{
	if (!IsOnPouch() || IsAboveInventoryTiles() || bGiving || !InvPage.Tiles.IsValidIndex(InvSelected) || InvActions.IsEmpty() || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	if (!InvActions[ACTION_PRIMARY].Refusal.IsEmpty())
	{
		Message = InvActions[ACTION_PRIMARY].Refusal;
		RefreshView();
		return;
	}
	const FInventoryScreenTile Tile = InvPage.Tiles[InvSelected];
	if (WoRInventoryScreen::ToggleFightPick(GetWorld(), Members[MemberIndex].Key, Tile))
	{
		Message = FText::Format(Tile.bFightItem ? LOCTEXT("Unpicked", "Left in the bag: the {0}.") : LOCTEXT("Picked", "Picked for a fight: the {0}."), Tile.Name);
	}
	RefreshData();
}

void ULoadoutV2ScreenWidget::PressGive()
{
	if (!IsInventoryBox() || IsAboveInventoryTiles() || bGiving || !InvActions.IsValidIndex(ACTION_GIVE))
	{
		return;
	}
	if (!InvActions[ACTION_GIVE].Refusal.IsEmpty())
	{
		Message = InvActions[ACTION_GIVE].Refusal;
		RefreshView();
		return;
	}
	bGiving = true;
	GiveSelected = 0;
	Message = FText::GetEmpty();
	RefreshView();
}

bool ULoadoutV2ScreenWidget::IsInventoryPieceAsked() const
{
	return InvAskedGear.IsValid() && IsInventoryBox() && InvPage.Tiles.IsValidIndex(InvSelected) && InvPage.Tiles[InvSelected].Row.GearID == InvAskedGear;
}

void ULoadoutV2ScreenWidget::PressInventoryPieceOption()
{
	if (!InvActions.IsValidIndex(ACTION_PIECE) || !InvPage.Tiles.IsValidIndex(InvSelected) || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	const FInventoryScreenTile Tile = InvPage.Tiles[InvSelected];
	if (!IsInventoryPieceAsked())
	{
		// D-231
		InvAskedGear = Tile.Row.GearID;
		Message = FText::GetEmpty();
		RefreshView();
		return;
	}
	InvAskedGear.Invalidate();
	FText Note;
	const FText Refusal = Tile.IsSet() ? WoRLoadoutScreen::BreakDownSet(GetWorld(), Members[MemberIndex], Tile.Row.GearID, Note)
									   : WoRLoadoutScreen::StripSockets(GetWorld(), Members[MemberIndex], Tile.Row.GearID, Note);
	Message = !Refusal.IsEmpty() ? Refusal
			  : !Note.IsEmpty()	 ? Note
			  : Tile.IsSet()	 ? LOCTEXT("PieceBrokenDown", "Broken down: both pieces are back, their sockets empty.")
								 : LOCTEXT("PieceStripped", "Its sockets are emptied.");
	RefreshData();
}

void ULoadoutV2ScreenWidget::PressInventoryButton(int32 Button)
{
	if (YesNoBox && YesNoBox->IsOpen())
	{
		YesNoBox->Answer();
		return;
	}
	if (!InvActions.IsValidIndex(Button) || !InvPage.Tiles.IsValidIndex(InvSelected) || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	if (Button != ACTION_PIECE || Button == InvConvertAction)
	{
		InvAskedGear.Invalidate();
	}
	if (!bGiving)
	{
		// S-71: checked first, as with no piece option it sits at ACTION_PIECE's index
		if (Button == InvConvertAction && InvActions[Button].Refusal.IsEmpty())
		{
			PressConvertToEssence();
		}
		else if (Button == InvConvertAction)
		{
			Message = InvActions[Button].Refusal;
			RefreshView();
		}
		else if (Button == ACTION_PRIMARY)
		{
			IsOnPouch() ? PressFightPick() : PressEquipOn();
		}
		else if (Button == ACTION_GIVE)
		{
			PressGive();
		}
		else if (Button == ACTION_PIECE)
		{
			PressInventoryPieceOption();
		}
		else
		{
			Message = InvActions[Button].Refusal;
			RefreshView();
		}
		return;
	}
	const FInventoryAction Receiver = InvActions[Button];
	if (!Receiver.Refusal.IsEmpty())
	{
		Message = Receiver.Refusal;
		RefreshView();
		return;
	}
	const FInventoryScreenTile Tile = InvPage.Tiles[InvSelected];
	const FName Member = Members[MemberIndex].Key;
	const int32 Count = WoRInventoryScreen::GetMoveCount(GetWorld(), EInventoryVerb::Give, Member, Receiver.Receiver, Tile, /*bWholeStack=*/false);
	const FText Refusal = WoRInventoryVerbs::Run(GetWorld(), EInventoryVerb::Give, Member, Receiver.Receiver, Tile.Row, Count);
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] Give %s x%d to %s: %s"), *Tile.Name.ToString(), Count, *Receiver.Receiver.ToString(),
		   Refusal.IsEmpty() ? TEXT("given") : *Refusal.ToString());
	bGiving = false;
	Message = Refusal.IsEmpty() ? FText::Format(LOCTEXT("Given", "Given: the {0}."), Tile.Name) : Refusal;
	RefreshData();
}

const TArray<ULoadoutV2ScreenWidget::FInventoryAction> &ULoadoutV2ScreenWidget::GetRightActions() const
{
	static const TArray<FInventoryAction> NoActions;
	return IsOnInventoryPage() ? InvActions : Mode == ELoadoutV2Mode::SkillRows ? SkillButtons : NoActions;
}

int32 ULoadoutV2ScreenWidget::FindRightButtonUnder(const FVector2D &ScreenPosition) const
{
	for (int32 Index = 0; Index < FMath::Min(GetRightActions().Num(), RightButtonPlates.Num()); ++Index)
	{
		if (RightButtonPlates[Index]->GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

// D-248

bool ULoadoutV2ScreenWidget::IsGridOpen() const
{
	return Mode == ELoadoutV2Mode::WindowItems && Slots.IsValidIndex(SlotIndex) && HasSlotGrid(Slots[SlotIndex]);
}

bool ULoadoutV2ScreenWidget::HasSlotGrid(ELoadoutV2Slot GearSlot)
{
	return GearSlot == ELoadoutV2Slot::MainHand || GearSlot == ELoadoutV2Slot::OffHand || GearSlot == ELoadoutV2Slot::Socket1 ||
		   GearSlot == ELoadoutV2Slot::Socket2 || GearSlot == ELoadoutV2Slot::Adapter || GearSlot == ELoadoutV2Slot::Evolution;
}

bool ULoadoutV2ScreenWidget::IsSocketSlot() const
{
	return Slots.IsValidIndex(SlotIndex) && (Slots[SlotIndex] == ELoadoutV2Slot::Socket1 || Slots[SlotIndex] == ELoadoutV2Slot::Socket2);
}

bool ULoadoutV2ScreenWidget::IsSocketGrid() const
{
	return IsGridOpen() && IsSocketSlot();
}

namespace LoadoutV2Kinds
{
	ELoadoutV2PieceKind FromDraftKind(ELoadoutV2DraftKind Kind)
	{
		return Kind == ELoadoutV2DraftKind::Adapter ? ELoadoutV2PieceKind::Adapter : Kind == ELoadoutV2DraftKind::Evolution ? ELoadoutV2PieceKind::Evolution : ELoadoutV2PieceKind::Weapon;
	}

	ELoadoutV2DraftKind ToDraftKind(ELoadoutV2PieceKind Kind)
	{
		return Kind == ELoadoutV2PieceKind::Adapter ? ELoadoutV2DraftKind::Adapter : Kind == ELoadoutV2PieceKind::Evolution ? ELoadoutV2DraftKind::Evolution : ELoadoutV2DraftKind::Weapon;
	}

	bool GetChoiceKind(const FLoadoutV2WindowItem &Item, ELoadoutV2PieceKind &OutKind)
	{
		if (Item.bEquipped || Item.bRestore || Item.Socket.Attachment.IsEmpty())
		{
			return false;
		}
		const EAttachedItemKind Kind = Item.Socket.Attachment.Kind;
		OutKind = Kind == EAttachedItemKind::Evolution ? ELoadoutV2PieceKind::Evolution : Kind == EAttachedItemKind::AugmentStone ? ELoadoutV2PieceKind::Stone : ELoadoutV2PieceKind::Crystal;
		return true;
	}
}

TArray<ELoadoutV2PieceKind> ULoadoutV2ScreenWidget::GetSlotKinds(ELoadoutV2Slot GearSlot)
{
	if (GearSlot == ELoadoutV2Slot::Socket1 || GearSlot == ELoadoutV2Slot::Socket2)
	{
		return {ELoadoutV2PieceKind::Crystal, ELoadoutV2PieceKind::Stone, ELoadoutV2PieceKind::Evolution};
	}
	return {ELoadoutV2PieceKind::Weapon, ELoadoutV2PieceKind::Adapter, ELoadoutV2PieceKind::Evolution};
}

FText ULoadoutV2ScreenWidget::GetPieceKindName(ELoadoutV2PieceKind Kind)
{
	switch (Kind)
	{
	case ELoadoutV2PieceKind::Adapter:
		return LOCTEXT("PieceKindAdapter", "Adapter");
	case ELoadoutV2PieceKind::Evolution:
		return LOCTEXT("PieceKindEvolution", "Evolution");
	case ELoadoutV2PieceKind::Crystal:
		return LOCTEXT("PieceKindCrystal", "Crystal");
	case ELoadoutV2PieceKind::Stone:
		return LOCTEXT("PieceKindStone", "Stone");
	case ELoadoutV2PieceKind::Weapon:
	default:
		return LOCTEXT("PieceKindWeapon", "Weapon");
	}
}

TArray<ELoadoutV2PieceKind> ULoadoutV2ScreenWidget::GetGridKinds() const
{
	return IsGridOpen() ? GetSlotKinds(Slots[SlotIndex]) : TArray<ELoadoutV2PieceKind>();
}

ELoadoutV2PieceKind ULoadoutV2ScreenWidget::GetGridKind() const
{
	return IsSocketSlot() ? SocketKind : LoadoutV2Kinds::FromDraftKind(Draft.Kind);
}

FText ULoadoutV2ScreenWidget::GetGridKindRefusal(ELoadoutV2PieceKind Kind) const
{
	if (IsSocketSlot())
	{
		return SocketKindsPresent.Contains(Kind) || Kind == SocketKind ? FText::GetEmpty()
																	   : LOCTEXT("RefuseKindNoneFits", "You have nothing of this kind that fits here.");
	}
	const ELoadoutV2DraftKind DraftKind = LoadoutV2Kinds::ToDraftKind(Kind);
	const FLoadoutV2KindChoice *Choice = Kinds.FindByPredicate([DraftKind](const FLoadoutV2KindChoice &Each) { return Each.Kind == DraftKind; });
	return Choice && DraftKind != Draft.Kind ? Choice->Refusal : FText::GetEmpty();
}

void ULoadoutV2ScreenWidget::TurnGridKind(int32 Delta)
{
	const TArray<ELoadoutV2PieceKind> GridKinds = GetGridKinds();
	const int32 Current = GridKinds.IndexOfByKey(GetGridKind());
	if (GridKinds.IsEmpty() || Current == INDEX_NONE)
	{
		return;
	}
	const int32 Step = Delta < 0 ? -1 : 1;
	for (int32 Turn = 1; Turn < GridKinds.Num(); ++Turn)
	{
		const int32 Index = ((Current + Step * Turn) % GridKinds.Num() + GridKinds.Num()) % GridKinds.Num();
		if (GetGridKindRefusal(GridKinds[Index]).IsEmpty())
		{
			PickGridKind(Index);
			return;
		}
	}
	Message = GetGridKindRefusal(GridKinds[((Current + Step) % GridKinds.Num() + GridKinds.Num()) % GridKinds.Num()]);
	RefreshView();
}

void ULoadoutV2ScreenWidget::PickGridKind(int32 Index)
{
	const TArray<ELoadoutV2PieceKind> GridKinds = GetGridKinds();
	if (!GridKinds.IsValidIndex(Index) || GridKinds[Index] == GetGridKind())
	{
		return;
	}
	const FText Refusal = GetGridKindRefusal(GridKinds[Index]);
	if (!Refusal.IsEmpty())
	{
		Message = Refusal;
		RefreshView();
		return;
	}
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] kind selector: %s"), *GetPieceKindName(GridKinds[Index]).ToString());
	if (IsSocketSlot())
	{
		SocketKind = GridKinds[Index];
		Selected = 0;
		bComparing = false;
		bRemoveArmed = false;
		SwapArmedLine = INDEX_NONE;
		PickedSocket = INDEX_NONE;
		Message = FText::GetEmpty();
		RefreshData();
		LogGrid();
		return;
	}
	TurnEntryKind(LoadoutV2Kinds::ToDraftKind(GridKinds[Index]));
}

void ULoadoutV2ScreenWidget::OpenSlot(int32 Index)
{
	if (!Slots.IsValidIndex(Index))
	{
		return;
	}
	SlotIndex = Index;
	Mode = ELoadoutV2Mode::WindowItems;
	Selected = 0;
	bComparing = false;
	bRemoveArmed = false;
	SwapArmedLine = INDEX_NONE;
	bOnGridKinds = false;
	PickedSocket = INDEX_NONE;
	bGridFiltered = false;  // D-248
	SocketKind = Slots[Index] == ELoadoutV2Slot::Socket2 ? ELoadoutV2PieceKind::Stone : ELoadoutV2PieceKind::Crystal;
	Message = FText::GetEmpty();
	RefreshData();
	if (IsSocketSlot() && !SocketKindsPresent.IsEmpty() && !SocketKindsPresent.Contains(SocketKind))
	{
		SocketKind = SocketKindsPresent[0];
		RefreshData();
	}
	if (Items.IsEmpty())
	{
		Message = Message.IsEmpty() ? LOCTEXT("NothingToPick", "You own nothing that goes here.") : Message;
		RefreshView();
	}
	else if (PendingEquipGear.IsValid())
	{
		const int32 Pending = Items.IndexOfByPredicate([this](const FLoadoutV2WindowItem &Item)
													   { return Item.Weapon.PersistentID == PendingEquipGear || Item.Adapter.PersistentID == PendingEquipGear; });
		if (Pending != INDEX_NONE)
		{
			Selected = Pending;
			PendingEquipGear.Invalidate();
			RefreshView();
		}
	}
	if (IsGridOpen())
	{
		LogGrid();
	}
}

void ULoadoutV2ScreenWidget::TurnEntryKind(ELoadoutV2DraftKind Kind)
{
	KindDrafts.Add(Draft.Kind, Draft);
	StartDraft(Kind);
	if (const FLoadoutV2Draft *Kept = KindDrafts.Find(Kind))
	{
		Draft = *Kept;
		Slots = LoadoutV2ScreenStyle::GetDraftSlots(Draft);
	}
	OpenSlot(0);
	bOnGridKinds = true;
	RefreshView();
}

TArray<FLoadoutV2GridTile> ULoadoutV2ScreenWidget::GetGridTiles() const
{
	TArray<FLoadoutV2GridTile> Tiles;
	if (IsSkillGrid())
	{
		for (const FLoadoutScreenChoice &Choice : SkillChoices)
		{
			FLoadoutV2GridTile &Tile = Tiles.AddDefaulted_GetRef();
			Tile.Icon = LoadoutV2SkillTiles::MakeSkillIcon(Choice);
			Tile.bWorn = Choice.bSlotted;
			Tile.bLocked = !Choice.Refusal.IsEmpty();
			Tile.bHasTier = Choice.Row.Skill != nullptr;
			Tile.Tier = Choice.Row.Skill ? Choice.Row.Skill->Tier : Tile.Tier;
		}
		return Tiles;
	}
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const FLoadoutV2WindowItem &Item = Items[Index];
		FLoadoutV2GridTile &Tile = Tiles.AddDefaulted_GetRef();
		if (Item.Weapon.Weapon)
		{
			Tile.Icon.Kind = ELoadoutV2IconKind::WeaponType;
			Tile.Icon.WeaponType = Item.Weapon.Weapon->WeaponType;
			Tile.Icon.Name = WoRGameNames::GetWeaponTypeName(Item.Weapon.Weapon->WeaponType);
		}
		else
		{
			Tile.Icon = GetLineIcons(Index).Type;
		}
		Tile.Count = Item.Count;
		Tile.bWorn = Item.bWorn;
		Tile.bLocked = !Item.Refusal.IsEmpty();
	}
	return Tiles;
}

void ULoadoutV2ScreenWidget::ApplyGridFilter()
{
	TArray<EWeaponType> Types;
	GridPieceCount = 0;
	SocketKindsPresent.Reset();
	const bool bSocket = IsSocketSlot();
	for (const FLoadoutV2WindowItem &Item : Items)
	{
		if (Item.Weapon.Weapon)
		{
			Types.Add(Item.Weapon.Weapon->WeaponType);
		}
		ELoadoutV2PieceKind Kind = ELoadoutV2PieceKind::Crystal;
		const bool bSocketChoice = bSocket && LoadoutV2Kinds::GetChoiceKind(Item, Kind);
		if (bSocketChoice)
		{
			SocketKindsPresent.AddUnique(Kind);
		}
		const bool bPiece = !bSocket && (Item.Weapon.Weapon || Item.Adapter.Ring || Item.Evolution.InstanceID.IsValid());
		GridPieceCount += ((bSocketChoice && Kind == SocketKind) || bPiece) ? Item.Count : 0;
	}
	GridTypes = WoRLoadoutV2Grid::GetTypesPresent(Types);
	bGridFiltered = bGridFiltered && GridTypes.Contains(GridFilter);
	if (bGridFiltered)
	{
		Items.RemoveAll([this](const FLoadoutV2WindowItem &Item) { return !Item.Weapon.Weapon || Item.Weapon.Weapon->WeaponType != GridFilter; });
	}
	if (bSocket)
	{
		Items.RemoveAll([this](const FLoadoutV2WindowItem &Item)
						{
							ELoadoutV2PieceKind Kind = ELoadoutV2PieceKind::Crystal;
							return LoadoutV2Kinds::GetChoiceKind(Item, Kind) && Kind != SocketKind;
						});
	}
}

void ULoadoutV2ScreenWidget::LogGrid() const
{
	if (IsSkillGrid())
	{
		UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] skill grid, slot %d, %s%s, filter %s, %d of %d skill(s):\n%s"), GetPickedSlotNumber(),
			   bSkillsAllLearned ? TEXT("all learned") : TEXT("fits this slot"), IsOnSkillFits() ? TEXT(" (keys on the selector)") : TEXT(""),
			   bGridFiltered ? *WoRGameNames::GetWeaponTypeName(GridFilter).ToString() : TEXT("All"), SkillChoices.Num(), GridPieceCount,
			   *WoRLoadoutV2Grid::GetGridString(GetGridTiles(), WoRLoadoutV2Grid::COLUMNS, Selected));
		return;
	}
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] grid, %s, kind %s%s, filter %s, %d piece(s):\n%s"), Slots.IsValidIndex(SlotIndex) ? *GetSlotName(Slots[SlotIndex]).ToString() : TEXT("?"),
		   *GetPieceKindName(GetGridKind()).ToString(), IsOnGridKinds() ? TEXT(" (keys on the selector)") : TEXT(""),
		   bGridFiltered ? *WoRGameNames::GetWeaponTypeName(GridFilter).ToString() : TEXT("All"), GridPieceCount,
		   *WoRLoadoutV2Grid::GetGridString(GetGridTiles(), WoRLoadoutV2Grid::COLUMNS, Selected));
}

void ULoadoutV2ScreenWidget::MoveInGrid(int32 DeltaX, int32 DeltaY)
{
	if (!IsPickGrid())
	{
		return;
	}
	const int32 Target = WoRLoadoutV2Grid::Move(Selected, GetPickTileCount(), WoRLoadoutV2Grid::COLUMNS, DeltaX, DeltaY);
	if (Target != INDEX_NONE && Target != Selected)
	{
		MoveSelection(Target - Selected);
	}
}

void ULoadoutV2ScreenWidget::ClickGridTab(int32 GridTab)
{
	if (!IsPickGrid() || GridTab < 0 || GridTab > GridTypes.Num())
	{
		return;
	}
	const bool bFiltered = GridTab > 0;
	const EWeaponType Type = bFiltered ? GridTypes[GridTab - 1] : GridFilter;
	if (bFiltered == bGridFiltered && (!bFiltered || Type == GridFilter))
	{
		return;
	}
	bGridFiltered = bFiltered;
	GridFilter = Type;
	Selected = 0;
	bComparing = false;
	bRemoveArmed = false;
	SwapArmedLine = INDEX_NONE;
	Message = FText::GetEmpty();
	RefreshData();
	LogGrid();
}

void ULoadoutV2ScreenWidget::CycleGridFilter(int32 Delta)
{
	const int32 TabCount = GridTypes.Num() + 1;
	const int32 Current = bGridFiltered ? GridTypes.IndexOfByKey(GridFilter) + 1 : 0;
	ClickGridTab(((Current + (Delta < 0 ? -1 : 1)) % TabCount + TabCount) % TabCount);
}

int32 ULoadoutV2ScreenWidget::FindTileUnder(const FVector2D &ScreenPosition) const
{
	const int32 Count = FMath::Min(IsPickGrid() ? GetPickTileCount() : InvPage.Tiles.Num(), GridTiles.Num());
	return WoRMenuStyle::FindScrolledRowUnder(GridScroll, Count, [this](int32 Index) -> const UWidget * { return GridTiles[Index]; }, ScreenPosition);
}

int32 ULoadoutV2ScreenWidget::FindGridTabUnder(const FVector2D &ScreenPosition) const
{
	const int32 Count = FMath::Min(IsPickGrid() ? GridTypes.Num() + 1 : InvFilters.Num(), GridTabs.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (GridTabs[Index] && GridTabs[Index]->GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void ULoadoutV2ScreenWidget::RefreshGrid(bool bSlotGrid)
{
	using namespace LoadoutV2ScreenStyle;
	const bool bSkillGrid = IsSkillGrid();
	const bool bPickGrid = bSlotGrid || bSkillGrid;
	SetShown(ListSizer, bLoadoutOpen && !bPickGrid);
	SetShown(GridSizer, !bLoadoutOpen || bPickGrid);
	SetShown(InvKindsPlate, !bPickGrid);
	SetShown(GridKindsPlate, bSlotGrid);
	const float AreaHeight = ListArea->GetCachedGeometry().GetLocalSize().Y;
	GridSizer->SetMaxDesiredHeight(AreaHeight > 0.0f ? AreaHeight : ListMaxHeight);
	SetShown(GridLegendRow, ShowsGridLegend(bPickGrid, InvTab));
	GridLegendWorn->SetText(bSkillGrid ? LOCTEXT("GridLegendSlotted", "slotted already") : LOCTEXT("GridLegendWorn", "worn"));
	GridLegendLock->SetText(bSkillGrid ? LOCTEXT("GridLegendSkillLocked", "can't go here (why: in the details)") : LOCTEXT("GridLegendLocked", "can't go in this slot (why: in the details)"));

	// D-248, D-249
	const TArray<FLoadoutV2GridTile> Tiles = bPickGrid ? GetGridTiles() : GetInventoryTiles();
	const int32 Columns = GetGridColumns();
	if (bSkillGrid)
	{
		const FLoadoutScreenRow *SlotRow = SkillRows.IsValidIndex(SkillRowSelected) ? WoRLoadoutV2Skills::FindRow(SkillsPage, SkillRows[SkillRowSelected]) : nullptr;
		GridTitleText->SetText(FText::Format(LOCTEXT("SkillGridTitle", "Slot {0}  ·  {1}"), GetPickedSlotNumber(),
											 SlotRow && SlotRow->Skill ? SlotRow->Name : LOCTEXT("SkillGridEmpty", "empty")));
		GridCountText->SetText(bSkillsAllLearned ? FText::Format(LOCTEXT("SkillGridLearned", "{0} learned"), GridPieceCount)
												 : FText::Format(LOCTEXT("SkillGridFit", "{0} fit"), GridPieceCount));
	}
	else if (bSlotGrid)
	{
		GridTitleText->SetText(GetSlotName(Slots[SlotIndex]));
		const bool bHand = Slots[SlotIndex] == ELoadoutV2Slot::MainHand || Slots[SlotIndex] == ELoadoutV2Slot::OffHand;
		GridCountText->SetText(bHand ? FText::Format(LOCTEXT("GridCount", "{0} {0}|plural(one=weapon,other=weapons)"), GridPieceCount)
									 : FText::Format(LOCTEXT("GridCountSocket", "{0} {0}|plural(one=choice,other=choices)"), GridPieceCount));
	}
	else
	{
		GridTitleText->SetText(LOCTEXT("InvTitle", "Bag"));
		GridCountText->SetText(Tiles.IsEmpty()				 ? InvPage.EmptyNote
							   : !InvPage.Heading.IsEmpty() ? InvPage.Heading
															 : FText::Format(LOCTEXT("InvCount", "{0} {0}|plural(one=piece,other=pieces) · Sort: {1}"), Tiles.Num(), WoRInventoryScreen::GetSortName(InvSort)));
	}

	const int32 TabCount = bPickGrid ? GridTypes.Num() + 1 : InvFilters.Num();
	while (GridTabs.Num() < TabCount)
	{
		UBorder *GridTab = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		GridTab->SetPadding(FMargin(GridTabPadding));
		GridTab->SetVerticalAlignment(VAlign_Center);
		UHorizontalBox *Content = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		GridTab->SetContent(Content);
		UImage *Icon = MakeIcon(WidgetTree, GridTabIconSize);
		UTextBlock *Label = MakeText(WidgetTree, SmallFontSize, TextColor, true);
		AddToRow(Content, Icon);
		AddToRow(Content, Label);
		AddToRow(GridTabsRow, GridTab, FMargin(0.0f, 0.0f, TabGap, 0.0f));
		GridTabs.Add(GridTab);
		GridTabIcons.Add(Icon);
		GridTabLabels.Add(Label);
	}
	const int32 CurrentTab = bPickGrid ? (bGridFiltered ? GridTypes.IndexOfByKey(GridFilter) + 1 : 0) : InvFilters.IndexOfByKey(InvFilter);
	for (int32 Index = 0; Index < GridTabs.Num(); ++Index)
	{
		const bool bTabShown = Index < TabCount;
		SetShown(GridTabs[Index], bTabShown);
		if (!bTabShown)
		{
			continue;
		}
		GridTabs[Index]->SetBrushColor(Index == CurrentTab ? FocusColor : Index == HoveredGridTab ? HoverColor : PlateColor);
		FLoadoutV2Icon Icon;
		FText Word = LOCTEXT("GridTabAll", "All");
		if (!bPickGrid)
		{
			Word = WoRInventoryScreen::GetFilterName(InvFilters[Index]);
		}
		else if (Index > 0)
		{
			Icon.Kind = ELoadoutV2IconKind::WeaponType;
			Icon.WeaponType = GridTypes[Index - 1];
			Icon.Name = WoRGameNames::GetWeaponTypeName(Icon.WeaponType);
			Word = Icon.Name;
		}
		const bool bPicture = SetIcon(GridTabIcons[Index], FindIcon(Icon));
		GridTabLabels[Index]->SetText(Word);
		SetShown(GridTabLabels[Index], !bPicture);
	}

	if (GridColumnsLaidOut != Columns)
	{
		for (int32 Index = 0; Index < GridTiles.Num(); ++Index)
		{
			if (UUniformGridSlot *TileSlot = Cast<UUniformGridSlot>(GridTiles[Index]->Slot))
			{
				TileSlot->SetRow(Index / Columns);
				TileSlot->SetColumn(Index % Columns);
			}
		}
		GridColumnsLaidOut = Columns;
	}
	while (GridTiles.Num() < Tiles.Num())
	{
		const int32 Index = GridTiles.Num();
		UBorder *Tile = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		UOverlay *Layers = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Tile->SetContent(MakeSized(WidgetTree, TileSize, TileSize, Layers));
		const auto AddLayer = [Layers](UWidget *Layer, EHorizontalAlignment HAlign, EVerticalAlignment VAlign, float Inset)
		{
			UOverlaySlot *LayerSlot = Layers->AddChildToOverlay(Layer);
			LayerSlot->SetHorizontalAlignment(HAlign);
			LayerSlot->SetVerticalAlignment(VAlign);
			LayerSlot->SetPadding(FMargin(Inset));
		};
		UImage *Icon = MakeIcon(WidgetTree, TileIconSize);
		UTextBlock *Word = MakeText(WidgetTree, SmallFontSize, DimColor);
		Word->SetAutoWrapText(true);
		Word->SetJustification(ETextJustify::Center);
		UWidget *Tick = MakeTick(WidgetTree);
		UWidget *Lock = MakeLock(WidgetTree);
		UTextBlock *CountText = MakeText(WidgetTree, SmallFontSize, TextColor, true);
		AddLayer(Icon, HAlign_Center, VAlign_Center, 0.0f);
		AddLayer(Word, HAlign_Center, VAlign_Center, 0.0f);
		AddLayer(Tick, HAlign_Left, VAlign_Top, 0.0f);
		AddLayer(Lock, HAlign_Right, VAlign_Top, TileMarkInset);
		UWidget *Fight = MakeFightBadge(WidgetTree);
		AddLayer(Fight, HAlign_Right, VAlign_Top, 0.0f);
		AddLayer(CountText, HAlign_Right, VAlign_Bottom, TileMarkInset);
		UImage *TierBadge = MakeIcon(WidgetTree, BadgeSize);
		AddLayer(TierBadge, HAlign_Left, VAlign_Bottom, TileMarkInset);
		GridTilePanel->AddChildToUniformGrid(Tile, Index / Columns, Index % Columns);
		GridTiles.Add(Tile);
		GridTileIcons.Add(Icon);
		GridTileWords.Add(Word);
		GridTileTicks.Add(Tick);
		GridTileLocks.Add(Lock);
		GridTileFights.Add(Fight);
		GridTileCounts.Add(CountText);
		GridTileTiers.Add(TierBadge);
	}
	for (int32 Index = 0; Index < GridTiles.Num(); ++Index)
	{
		const bool bTileShown = Tiles.IsValidIndex(Index);
		SetShown(GridTiles[Index], bTileShown);
		if (!bTileShown)
		{
			continue;
		}
		const FLoadoutV2GridTile &Tile = Tiles[Index];
		GridTiles[Index]->SetBrushColor(GetTileColor(Index, Tile.bLocked, bPickGrid));
		SetIcon(GridTileTiers[Index], Tile.bHasTier ? WoRIcons::GetTierBadge(Tile.Tier) : nullptr);
		const bool bPicture = SetIcon(GridTileIcons[Index], FindIcon(Tile.Icon));
		GridTileIcons[Index]->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, Tile.bLocked ? LockedTileOpacity : 1.0f));
		GridTileWords[Index]->SetText(Tile.Icon.Name);
		GridTileWords[Index]->SetColorAndOpacity(FSlateColor(Tile.bLocked ? OffColor : DimColor));
		SetShown(GridTileWords[Index], !bPicture);
		SetShown(GridTileTicks[Index], Tile.bWorn);
		SetShown(GridTileLocks[Index], Tile.bLocked);
		SetShown(GridTileFights[Index], Tile.bFightItem);
		GridTileCounts[Index]->SetText(FText::Format(LOCTEXT("GridTileCount", "x{0}"), FText::AsNumber(Tile.Count)));
		SetShown(GridTileCounts[Index], Tile.Count > 1);
	}
}

void ULoadoutV2ScreenWidget::SettleViewNextFrame()
{
	if (bSettlingView || bSettlePending)
	{
		return;
	}
	bSettlePending = true;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		bSettlePending = false;
		if (ListBox)
		{
			TGuardValue<bool> Settling(bSettlingView, true);
			RefreshView();
		}
		return false;
	}));
}

void ULoadoutV2ScreenWidget::HandleGridScrolled(float /*CurrentOffset*/)
{
	GridGlideElapsed = GRID_GLIDE_IDLE;
	RefreshSelection();
}

void ULoadoutV2ScreenWidget::PlaceBox(bool bSlotGrid)
{
	using namespace LoadoutV2ScreenStyle;
	UCanvasPanelSlot *BoxSlot = Cast<UCanvasPanelSlot>(BoxSizer->Slot);
	if (!BoxSlot)
	{
		return;
	}
	// D-249
	BoxSizer->SetWidthOverride(CardWidth);
	BoxSizer->SetVisibility(ESlateVisibility::HitTestInvisible);
	BoxFrame->SetBrushColor(CyanColor);
	BoxFrame->SetPadding(FMargin(CardFrameWidth));
	const FGeometry &Area = ListArea->GetCachedGeometry();
	const bool bDrawn = Area.GetLocalSize().Y > 0.0f;
	const float AreaHeight = bDrawn ? Area.GetLocalSize().Y : ListMaxHeight;
	const float GridLeft = bLoadoutOpen ? GridSlotsWidth + GridGap : 0.0f;
	BoxSizer->ForceLayoutPrepass();
	const FVector2D CardSize = BoxSizer->GetDesiredSize();

	const bool bInventoryTile = !bSlotGrid && IsInventoryBox() && !bOnInvFilters;
	const int32 Tile = bSlotGrid ? GetBoxLine() : bInventoryTile ? GetInventoryBoxTile() : static_cast<int32>(INDEX_NONE);
	const int32 TileCount = bSlotGrid ? Items.Num() : InvPage.Tiles.Num();
	if (Tile >= 0 && Tile < TileCount)
	{
		const int32 Columns = GetGridColumns();
		GridSizer->ForceLayoutPrepass();
		const FVector2D ViewOrigin(GridLeft + BoxPadding, BoxPadding + GridHeaderRow->GetDesiredSize().Y + LineGap + GridTabsRow->GetDesiredSize().Y + SectionGap);
		const FVector2D ViewSize(TilePitch * Columns, FMath::Max(AreaHeight - ViewOrigin.Y, 0.0));
		const FVector2D TilePosition = WoRLoadoutV2Grid::GetTilePosition(Tile, Columns, TilePitch, TilePadding, GetGridScrollTarget());
		const WoRLoadoutV2Grid::FCardPlace Place = WoRLoadoutV2Grid::PlaceCard(TilePosition, TileSize, CardSize, ViewSize, CardGap);
		BoxSlot->SetPosition(ViewOrigin + Place.Position);
		UE_LOG(LogWoRUI, Verbose, TEXT("[LoadoutV2] card for tile %d at %s (%s, %s)"), Tile, *Place.Position.ToString(), Place.bLeft ? TEXT("left") : TEXT("right"),
			   Place.bUp ? TEXT("bottoms level") : TEXT("tops level"));
	}
	else
	{
		// shortcut: the line's place is the one it was last drawn at, so on the frame the list itself scrolls the card is level with where the line was; measure the lines (their heights differ) if a long list shows it.
		const int32 Line = GetBoxLine();
		const bool bLineDrawn = bDrawn && LineRows.IsValidIndex(Line) && LineRows[Line]->GetCachedGeometry().GetLocalSize().Y > 0.0f;
		const double LineTop = bLineDrawn ? Area.AbsoluteToLocal(LineRows[Line]->GetCachedGeometry().GetAbsolutePosition()).Y : 0.0;
		BoxSlot->SetPosition(FVector2D(GridLeft + CardGap, FMath::Clamp(LineTop, 0.0, FMath::Max(AreaHeight - CardSize.Y, 0.0))));
	}
	if (!bDrawn)
	{
		SettleViewNextFrame();
	}
}

// D-249

void ULoadoutV2ScreenWidget::ToggleLoadout()
{
	if (!IsLoadoutAtTopLevel())
	{
		Message = LOCTEXT("LoadoutBusy", "Finish or leave what the loadout is doing first.");
		RefreshView();
		PlayCue(EWoRMenuCue::Refused);
		return;
	}
	ShowPage(bLoadoutOpen ? INVENTORY_PAGE : EQUIPMENT_PAGE);
	PlayCue(EWoRMenuCue::Confirm);
}

int32 ULoadoutV2ScreenWidget::GetPageIndex() const
{
	return bLoadoutOpen ? EQUIPMENT_PAGE + static_cast<int32>(Tab) - static_cast<int32>(ELoadoutV2Tab::Weapons) : INVENTORY_PAGE;
}

void ULoadoutV2ScreenWidget::ShowPage(int32 NewPage)
{
	Message = FText::GetEmpty();
	bOnInvFilters = false;
	bOnInvKinds = false;
	if (NewPage == INVENTORY_PAGE)
	{
		bLoadoutOpen = false;
		bOnLoadoutSide = false;
		Tab = ELoadoutV2Tab::Weapons;
		Mode = ELoadoutV2Mode::List;
		SkillsReturnLine = INDEX_NONE;
		PendingEquipGear.Invalidate();
		Selected = 0;
		UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] page Inventory (%s)"), *WoRInventoryScreen::GetTabName(InvTab).ToString());
		RefreshData();
		return;
	}
	bLoadoutOpen = true;
	bOnLoadoutSide = true;
	HoveredInvTile = INDEX_NONE;
	HoveredInvTab = INDEX_NONE;
	ShowTab(static_cast<ELoadoutV2Tab>(static_cast<int32>(ELoadoutV2Tab::Weapons) + FMath::Clamp(NewPage, EQUIPMENT_PAGE, PAGE_COUNT - 1) - EQUIPMENT_PAGE));
}

bool ULoadoutV2ScreenWidget::FocusLoadoutSide()
{
	return false; // OBSOLETE (B-598c): the keys are always on the page shown
}

bool ULoadoutV2ScreenWidget::FocusInventorySide()
{
	return false; // OBSOLETE (B-598c): the keys are always on the page shown
}

void ULoadoutV2ScreenWidget::MoveInventoryTile(int32 DeltaX, int32 DeltaY)
{
	if (bOnLoadoutSide || !IsInventoryGrid())
	{
		return;
	}
	const int32 Columns = GetGridColumns();
	Message = FText::GetEmpty();
	InvAskedGear.Invalidate();
	if (bGiving)
	{
		if (DeltaY != 0 && !InvActions.IsEmpty())
		{
			GiveSelected = FMath::Clamp(GiveSelected + DeltaY, 0, InvActions.Num() - 1);
			RefreshView();
		}
		return;
	}
	if (bOnInvKinds)
	{
		if (DeltaY > 0)
		{
			bOnInvKinds = false;
			bOnInvFilters = InvFilters.Num() > 0;
			RefreshView();
		}
		else if (DeltaX != 0)
		{
			MoveInventoryTab(DeltaX);
		}
		return;
	}
	if (bOnInvFilters)
	{
		if (DeltaY != 0)
		{
			bOnInvFilters = false;
			bOnInvKinds = DeltaY < 0;
			RefreshView();
		}
		else if (DeltaX != 0)
		{
			SelectInventoryFilter(InvFilters.IndexOfByKey(InvFilter) + (DeltaX > 0 ? 1 : -1));
		}
		return;
	}
	if (DeltaY < 0 && InvSelected < Columns)
	{
		bOnInvFilters = InvFilters.Num() > 0;
		bOnInvKinds = !bOnInvFilters;
		RefreshView();
		return;
	}
	const int32 Target = WoRLoadoutV2Grid::Move(InvSelected, InvPage.Tiles.Num(), Columns, DeltaX, DeltaY);
	if (Target != INDEX_NONE && Target != InvSelected)
	{
		InvSelected = Target;
		RefreshSelection();
	}
}

void ULoadoutV2ScreenWidget::SelectInventoryTab(EInventoryScreenTab NewTab)
{
	if (NewTab == InvTab || !IsInventoryGrid())
	{
		return;
	}
	InvTab = NewTab;
	InvFilter = EInventoryScreenFilter::All;
	InvSelected = 0;
	bOnInvFilters = false;
	Message = FText::GetEmpty();
	RefreshData();
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] inventory tab %s:\n%s"), *WoRInventoryScreen::GetTabName(InvTab).ToString(),
		   *WoRLoadoutV2Grid::GetGridString(GetInventoryTiles(), GetGridColumns(), InvSelected));
}

void ULoadoutV2ScreenWidget::MoveInventoryTab(int32 Delta)
{
	using namespace LoadoutV2ScreenStyle;
	const int32 Current = FMath::Max(0, static_cast<int32>(Algo::IndexOf(InventoryTabOrder, InvTab)));
	SelectInventoryTab(InventoryTabOrder[((Current + (Delta < 0 ? -1 : 1)) % INVENTORY_TAB_COUNT + INVENTORY_TAB_COUNT) % INVENTORY_TAB_COUNT]);
}

void ULoadoutV2ScreenWidget::SelectInventoryFilter(int32 Index)
{
	if (!InvFilters.IsValidIndex(Index) || InvFilters[Index] == InvFilter || !IsInventoryGrid())
	{
		return;
	}
	InvFilter = InvFilters[Index];
	InvSelected = 0;
	bOnInvKinds = false;
	RefreshData();
}

void ULoadoutV2ScreenWidget::CycleInventorySort()
{
	if (!IsInventoryGrid())
	{
		return;
	}
	InvSort = WoRInventoryScreen::GetNextSort(InvSort);
	InvSelected = 0;
	RefreshData();
}

void ULoadoutV2ScreenWidget::PlayCue(EWoRMenuCue Cue)
{
	LastCue = Cue;
	const TSoftObjectPtr<USoundBase> &Sound = Cue == EWoRMenuCue::Move		? MoveSound
											: Cue == EWoRMenuCue::Confirm ? ConfirmSound
											: Cue == EWoRMenuCue::Back	? BackSound
																			: RefusedSound;
	if (Cue == EWoRMenuCue::None || Sound.IsNull())
	{
		return;
	}
	if (USoundBase *Loaded = Sound.LoadSynchronous())
	{
		LoadedCueSounds.AddUnique(Loaded);
		UGameplayStatics::PlaySound2D(this, Loaded, 1.0f, 1.0f, Cue == EWoRMenuCue::Move ? WoRMenuFeel::MOVE_SOUND_START_SECONDS : 0.0f);
	}
}

uint32 ULoadoutV2ScreenWidget::GetFocusKey() const
{
	const uint32 GridKindKey = HashCombine(HashCombine(GetTypeHash(IsOnGridKinds() || IsOnSkillFits()), HashCombine(GetTypeHash(GetSkillEntry()), GetTypeHash(bSkillsAllLearned))),
										   HashCombine(GetTypeHash(static_cast<uint8>(GetGridKind())), GetTypeHash(SlotIndex)));
	return HashCombine(HashCombine(HashCombine(HashCombine(GetTypeHash(Selected), GetTypeHash(InvSelected)), HashCombine(GetTypeHash(bOnLoadoutSide), GetTypeHash(bOnInvFilters))),
								   HashCombine(HashCombine(GetTypeHash(static_cast<uint8>(InvFilter)), GetTypeHash(static_cast<uint8>(Mode))),
											   HashCombine(HashCombine(GetTypeHash(bOnInvKinds), GetTypeHash(static_cast<uint8>(InvTab))), HashCombine(GetTypeHash(bGiving), GetTypeHash(GiveSelected))))),
					   GridKindKey);
}

bool ULoadoutV2ScreenWidget::IsLitRefused() const
{
	if (IsOnGridKinds() || IsOnSkillFits())
	{
		return false;
	}
	if (Mode == ELoadoutV2Mode::WindowSlots)
	{
		return IsLineRefused(Selected);
	}
	if (IsGridOpen() || bOnLoadoutSide)
	{
		return Selected >= 0 && Selected < GetLineCount() && IsLineRefused(Selected);
	}
	return true; // TODO: D-249 piece 2: A on an inventory tile only says equipping from here comes next
}

bool ULoadoutV2ScreenWidget::MoveInDirection(int32 DeltaX, int32 DeltaY)
{
	const uint32 FocusBefore = GetFocusKey();
	ON_SCOPE_EXIT
	{
		if (GetFocusKey() != FocusBefore)
		{
			PlayCue(EWoRMenuCue::Move);
		}
	};
	if (!bOnLoadoutSide && IsInventoryGrid())
	{
		MoveInventoryTile(DeltaX, DeltaY);  // D-249
		return true;
	}
	if (IsPieceOptionsOpen())
	{
		if (DeltaX != 0)
		{
			TurnPieceOption(DeltaX);
		}
		return true;
	}
	if (IsGridOpen())
	{
		if (IsOnGridKinds())
		{
			if (DeltaX != 0)
			{
				TurnGridKind(DeltaX);
			}
			else if (DeltaY > 0 && !Items.IsEmpty())
			{
				bOnGridKinds = false;
				RefreshView();
			}
			return true;
		}
		if (DeltaY < 0 && DeltaX == 0 && Selected < WoRLoadoutV2Grid::COLUMNS)
		{
			bOnGridKinds = true;
			RefreshView();
			return true;
		}
		MoveInGrid(DeltaX, DeltaY);  // D-248
		return true;
	}
	if (IsSkillGrid())
	{
		if (IsOnSkillFits())
		{
			if (DeltaX != 0)
			{
				SetSkillsAllLearned(DeltaX > 0);
			}
			else if (DeltaY > 0 && !SkillChoices.IsEmpty())
			{
				bOnGridKinds = false;
				RefreshView();
			}
			return true;
		}
		if ((DeltaY < 0 && DeltaX == 0 && Selected < WoRLoadoutV2Grid::COLUMNS) || SkillChoices.IsEmpty())
		{
			bOnGridKinds = true;
			RefreshView();
			return true;
		}
		MoveInGrid(DeltaX, DeltaY);
		return true;
	}
	if (DeltaY != 0)
	{
		MoveSelection(DeltaY);
		return true;
	}
	return false;
}

void ULoadoutV2ScreenWidget::SetSkillsAllLearned(bool bAll)
{
	if (Mode != ELoadoutV2Mode::SkillPicker || bAll == bSkillsAllLearned)
	{
		return;
	}
	bSkillsAllLearned = bAll;
	Selected = 0;
	Message = FText::GetEmpty();
	RefreshData();
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] skill picker: %s, %d choices"), bAll ? TEXT("all learned") : TEXT("fits this slot"), SkillChoices.Num());
}

void ULoadoutV2ScreenWidget::StartHold(const FKey &Key, int32 DeltaX, int32 DeltaY)
{
	HeldKey = Key;
	HeldDirection = FIntPoint(DeltaX, DeltaY);
	HoldRepeat.Start();
	if (!HoldTicker.IsValid())
	{
		HoldTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaSeconds) { return TickHold(DeltaSeconds); }));
	}
}

void ULoadoutV2ScreenWidget::StopHold()
{
	HeldKey = EKeys::Invalid;
	if (HoldTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(HoldTicker);
		HoldTicker.Reset();
	}
}

bool ULoadoutV2ScreenWidget::TickHold(float DeltaSeconds)
{
	const bool bHasKeys = FSlateApplication::Get().IsActive() && (HasAnyUserFocus() || HasFocusedDescendants());
	if (!HeldKey.IsValid() || !IsActivated() || !bHasKeys)
	{
		HoldTicker.Reset();
		HeldKey = EKeys::Invalid;
		return false;
	}
	for (int32 Repeats = HoldRepeat.Advance(DeltaSeconds); Repeats > 0; --Repeats)
	{
		MoveInDirection(HeldDirection.X, HeldDirection.Y);
	}
	return true;
}

FReply ULoadoutV2ScreenWidget::NativeOnKeyUp(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	if (InKeyEvent.GetKey() == HeldKey)
	{
		StopHold();
	}
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

void ULoadoutV2ScreenWidget::NativeOnFocusLost(const FFocusEvent &InFocusEvent)
{
	StopHold();
	Super::NativeOnFocusLost(InFocusEvent);
}

void ULoadoutV2ScreenWidget::NativeOnDeactivated()
{
	// S-58 step 2c: an options request is for the next activation only, never a later unrelated one
	bOptionsOnActivate = false;
	bBackClosesOptions = false;
	StopHold();
	for (const FItemFade &Fade : ItemFades)
	{
		if (UBorder *Item = Fade.Item.Get())
		{
			Item->SetBrushColor(Fade.To);
		}
	}
	ItemFades.Reset();
	for (const FItemPress &Press : ItemPresses)
	{
		if (UBorder *Item = Press.Item.Get())
		{
			Item->SetRenderTranslation(FVector2D::ZeroVector);
			Item->SetBrushColor(Press.Normal);
		}
	}
	ItemPresses.Reset();
	GridGlideElapsed = GRID_GLIDE_IDLE;
	Super::NativeOnDeactivated();
}

void ULoadoutV2ScreenWidget::MoveSelection(int32 Delta)
{
	const int32 Count = GetLineCount();
	if (Count > 0 && Mode != ELoadoutV2Mode::WindowAsk)
	{
		Selected = ((Selected + Delta) % Count + Count) % Count;
		if (const FLoadoutV2InventoryRow *Row = GetInventoryRow(Selected); Row && !Row->IsPiece() && Count > 1)
		{
			Selected = ((Selected + (Delta < 0 ? -1 : 1)) % Count + Count) % Count;
		}
		Message = FText::GetEmpty();
		const bool bWasArmed = bRemoveArmed;
		bRemoveArmed = false;
		SwapArmedLine = INDEX_NONE;
		bRemoveAllArmed = false;
		if (bWasArmed && Mode == ELoadoutV2Mode::WindowItems)
		{
			RefreshData();
			return;
		}
		RefreshSelection();
	}
}

void ULoadoutV2ScreenWidget::MoveMember(int32 Delta)
{
	if (!IsLoadoutAtTopLevel() || Members.Num() < 2)
	{
		return;
	}
	MemberIndex = ((MemberIndex + Delta) % Members.Num() + Members.Num()) % Members.Num();
	Selected = 0;
	bLandOnPiece = true;
	ClosedSkillEntries.Reset();
	Message = FText::GetEmpty();
	RefreshData();
}

void ULoadoutV2ScreenWidget::ClickTabChip(int32 Chip)
{
	using namespace LoadoutV2ScreenStyle;
	if (!IsLoadoutAtTopLevel())
	{
		return;
	}
	if (Chip >= LoadoutV2Chip_Inventory && Chip <= LoadoutV2Chip_Cosmetics && Chip != GetPageIndex())
	{
		ShowPage(Chip);
	}
}

void ULoadoutV2ScreenWidget::ClickMemberChip(int32 Chip)
{
	if (IsLoadoutAtTopLevel() && Members.IsValidIndex(Chip) && Chip != MemberIndex)
	{
		MoveMember(Chip - MemberIndex);
	}
}

void ULoadoutV2ScreenWidget::ClickLine(int32 Line)
{
	if (Line < 0 || Line >= GetLineCount() || Mode == ELoadoutV2Mode::WindowAsk)
	{
		return;
	}
	if (const FLoadoutV2ListRow *Row = GetListRow(Line); Row && IsLoadoutV2SectionHeader(Row->Kind))
	{
		Selected = Line;
		ToggleSection(Row->Kind, Row->Index);
		PlayCue(EWoRMenuCue::Confirm);
		return;
	}
	if (Mode == ELoadoutV2Mode::SkillRows && SkillRows.IsValidIndex(Line) && SkillRows[Line].bHeader)
	{
		Selected = Line;
		ToggleSkillSection(SkillRows[Line].Entry);
		PlayCue(EWoRMenuCue::Confirm);
		return;
	}
	if (Line == Selected)
	{
		const double Now = FPlatformTime::Seconds();
		const bool bJustOpened = Mode == ELoadoutV2Mode::SkillPicker;
		if ((bRemoveAllArmed || bRemoveArmed || bJustOpened) && Now - LastClickActionSeconds < LoadoutV2ScreenStyle::ARMED_CLICK_DELAY_SECONDS)
		{
			return;
		}
		LastClickActionSeconds = Now;
		UBorder *Pressed = GetLitItem();
		const bool bRefused = IsLitRefused();
		PressA();
		PressItem(Pressed);
		PlayCue(bRefused ? EWoRMenuCue::Refused : EWoRMenuCue::Confirm);
	}
	else
	{
		MoveSelection(Line - Selected);
		PlayCue(EWoRMenuCue::Move);
	}
}

void ULoadoutV2ScreenWidget::ClickTile(int32 Tile)
{
	if (!IsPickGrid() || Tile < 0 || Tile >= GetPickTileCount())
	{
		return;
	}
	bOnGridKinds = false;
	if (Tile == Selected)
	{
		RefreshView();
		return;
	}
	MoveSelection(Tile - Selected);
	PlayCue(EWoRMenuCue::Move);
}

void ULoadoutV2ScreenWidget::DoubleClickTile(int32 Tile)
{
	ClickTile(Tile);
	const double Now = FPlatformTime::Seconds();
	if (Tile != Selected || !IsPickGrid() || Now - LastClickActionSeconds < LoadoutV2ScreenStyle::ARMED_CLICK_DELAY_SECONDS)
	{
		return;
	}
	LastClickActionSeconds = Now;
	UBorder *Pressed = GetLitItem();
	const bool bRefused = IsLitRefused();
	PressA();
	PressItem(Pressed);
	PlayCue(bRefused ? EWoRMenuCue::Refused : EWoRMenuCue::Confirm);
}

FReply ULoadoutV2ScreenWidget::NativeOnMouseButtonDoubleClick(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (YesNoBox && YesNoBox->IsOpen())
	{
		return FReply::Handled();
	}
	if (bRenaming || InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonDoubleClick(InGeometry, InMouseEvent);
	}
	const FVector2D Position = InMouseEvent.GetScreenSpacePosition();
	if (const int32 Tile = IsPickGrid() ? FindTileUnder(Position) : INDEX_NONE; Tile != INDEX_NONE)
	{
		DoubleClickTile(Tile);
		return FReply::Handled();
	}
	if (FindLineUnder(Position) != INDEX_NONE)
	{
		return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	return Super::NativeOnMouseButtonDoubleClick(InGeometry, InMouseEvent);
}

int32 ULoadoutV2ScreenWidget::FindLineUnder(const FVector2D &ScreenPosition) const
{
	if (!bLoadoutOpen || IsPickGrid())
	{
		return INDEX_NONE;
	}
	const int32 Count = FMath::Min(GetLineCount(), LineRows.Num());
	return WoRMenuStyle::FindScrolledRowUnder(ListScroll, Count, [this](int32 Index) -> const UWidget * { return LineRows[Index]; }, ScreenPosition);
}

bool ULoadoutV2ScreenWidget::SetHovered(int32 MemberChip, int32 TabChip, int32 Line)
{
	if (MemberChip == HoveredMemberChip && TabChip == HoveredTabChip && Line == HoveredLine)
	{
		return false;
	}
	HoveredMemberChip = MemberChip;
	HoveredTabChip = TabChip;
	HoveredLine = Line;
	return true;
}

FReply ULoadoutV2ScreenWidget::NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (!bRenaming && !InMouseEvent.GetCursorDelta().IsZero() && !(YesNoBox && YesNoBox->IsOpen()))
	{
		const FVector2D Position = InMouseEvent.GetScreenSpacePosition();
		const bool bList = IsLoadoutAtTopLevel();
		// D-248
		const bool bGrid = IsPickGrid();
		// D-249
		const int32 GridTab = FindGridTabUnder(Position);
		const bool bInventory = IsInventoryGrid();
		const int32 InvTile = bInventory ? FindTileUnder(Position) : static_cast<int32>(INDEX_NONE);
		const int32 InvTabChip = bInventory ? WoRMenuStyle::FindChipUnder(InvTabChips, Position) : static_cast<int32>(INDEX_NONE);
		const bool bOtherChanged = GridTab != HoveredGridTab || InvTile != HoveredInvTile || InvTabChip != HoveredInvTab;
		HoveredGridTab = GridTab;
		HoveredInvTile = InvTile;
		HoveredInvTab = InvTabChip;
		if (SetHovered(bList ? WoRMenuStyle::FindChipUnder(MemberChips, Position) : INDEX_NONE,
					   bList ? WoRMenuStyle::FindChipUnder(TabChips, Position) : INDEX_NONE, bGrid ? FindTileUnder(Position) : FindLineUnder(Position)) ||
			bOtherChanged)
		{
			RefreshHover();
		}
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

void ULoadoutV2ScreenWidget::NativeOnMouseLeave(const FPointerEvent &InMouseEvent)
{
	const bool bTabWasLit = HoveredGridTab != INDEX_NONE || HoveredInvTile != INDEX_NONE || HoveredInvTab != INDEX_NONE;
	HoveredGridTab = INDEX_NONE;
	HoveredInvTile = INDEX_NONE;
	HoveredInvTab = INDEX_NONE;
	if (SetHovered(INDEX_NONE, INDEX_NONE, INDEX_NONE) || bTabWasLit)
	{
		RefreshView();
	}
	Super::NativeOnMouseLeave(InMouseEvent);
}

FReply ULoadoutV2ScreenWidget::NativeOnMouseWheel(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (YesNoBox && YesNoBox->IsOpen())
	{
		return FReply::Handled();
	}
	if (bRenaming || InMouseEvent.GetWheelDelta() == 0.0f)
	{
		return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
	}
	const int32 Step = InMouseEvent.GetWheelDelta() > 0.0f ? -1 : 1;
	if (!bOnLoadoutSide && IsInventoryGrid())
	{
		// D-249
		const int32 Target = InvPage.Tiles.Num() > 0 ? FMath::Clamp(InvSelected + Step, 0, InvPage.Tiles.Num() - 1) : 0;
		if (Target != InvSelected && !IsAboveInventoryTiles())
		{
			InvSelected = Target;
			RefreshSelection();
		}
		return FReply::Handled();
	}
	MoveSelection(Step);
	return FReply::Handled();
}

FReply ULoadoutV2ScreenWidget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (YesNoBox && YesNoBox->IsOpen())
	{
		return FReply::Handled();
	}
	if (bRenaming || InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	const FVector2D Position = InMouseEvent.GetScreenSpacePosition();
	if (const int32 FitsChip = Mode == ELoadoutV2Mode::SkillPicker ? WoRMenuStyle::FindChipUnder(SkillFitsChips, Position) : INDEX_NONE; FitsChip != INDEX_NONE)
	{
		SetSkillsAllLearned(FitsChip == LoadoutV2ScreenStyle::SKILL_PICKER_ALL);
		PlayCue(EWoRMenuCue::Move);
		return FReply::Handled();
	}
	if (IsLoadoutAtTopLevel())
	{
		const int32 MemberChip = WoRMenuStyle::FindChipUnder(MemberChips, Position);
		if (MemberChip != INDEX_NONE)
		{
			ClickMemberChip(MemberChip);
			return FReply::Handled();
		}
		const int32 TabChip = WoRMenuStyle::FindChipUnder(TabChips, Position);
		if (TabChip != INDEX_NONE)
		{
			ClickTabChip(TabChip);
			return FReply::Handled();
		}
	}
	if (const int32 Button = FindRightButtonUnder(Position); Button != INDEX_NONE)
	{
		const bool bRefused = !GetRightActions()[Button].Refusal.IsEmpty();
		UBorder *Pressed = RightButtonPlates[Button].Get();
		if (IsOnInventoryPage())
		{
			GiveSelected = bGiving ? Button : GiveSelected;
			PressInventoryButton(Button);
		}
		else
		{
			using namespace LoadoutV2ScreenStyle;
			Button == SKILL_BUTTON_CHANGE ? PressA() : Button == SKILL_BUTTON_TAKE_OUT ? PressConfirm() : PressCompare();
		}
		PressItem(Pressed);
		PlayCue(bRefused ? EWoRMenuCue::Refused : EWoRMenuCue::Confirm);
		return FReply::Handled();
	}
	if (IsInventoryGrid() && !bGiving)
	{
		const int32 InvTabChip = WoRMenuStyle::FindChipUnder(InvTabChips, Position);
		const int32 FilterTab = FindGridTabUnder(Position);
		const int32 Tile = FindTileUnder(Position);
		if (InvTabChip != INDEX_NONE || FilterTab != INDEX_NONE || Tile != INDEX_NONE)
		{
			if (InvTabChip != INDEX_NONE)
			{
				SelectInventoryTab(LoadoutV2ScreenStyle::InventoryTabOrder[InvTabChip]);
			}
			else if (FilterTab != INDEX_NONE)
			{
				SelectInventoryFilter(FilterTab);
			}
			else
			{
				InvSelected = Tile;
				bOnInvFilters = false;
				bOnInvKinds = false;
				Message = FText::GetEmpty();
				RefreshView();
				PlayCue(EWoRMenuCue::Move);
			}
			return FReply::Handled();
		}
	}
	if (IsGridOpen())
	{
		// D-248
		const int32 GridTab = FindGridTabUnder(Position);
		const int32 Tile = FindTileUnder(Position);
		const int32 SlotRow = FindLineUnder(Position);
		const int32 KindChip = WoRMenuStyle::FindChipUnder(GridKindChips, Position);
		if (KindChip != INDEX_NONE)
		{
			const bool bRefused = GetGridKinds().IsValidIndex(KindChip) && !GetGridKindRefusal(GetGridKinds()[KindChip]).IsEmpty();
			PickGridKind(KindChip);
			PlayCue(bRefused ? EWoRMenuCue::Refused : EWoRMenuCue::Move);
		}
		else if (GridTab != INDEX_NONE)
		{
			ClickGridTab(GridTab);
		}
		else if (Tile != INDEX_NONE)
		{
			ClickTile(Tile);
		}
		else if (SlotRow != INDEX_NONE && SlotRow != SlotIndex)
		{
			HandleBackAction();
			Selected = SlotRow;
			PressA();
		}
		else
		{
			return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
		}
		return FReply::Handled();
	}
	if (IsSkillGrid())
	{
		const int32 GridTab = FindGridTabUnder(Position);
		const int32 Tile = FindTileUnder(Position);
		if (GridTab != INDEX_NONE)
		{
			ClickGridTab(GridTab);
			return FReply::Handled();
		}
		if (Tile != INDEX_NONE)
		{
			ClickTile(Tile);
			return FReply::Handled();
		}
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	const int32 Line = FindLineUnder(Position);
	if (Line != INDEX_NONE)
	{
		ClickLine(Line);
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void ULoadoutV2ScreenWidget::SwitchTab(int32 Delta)
{
	if (!IsLoadoutAtTopLevel())
	{
		return;
	}
	ShowPage(((GetPageIndex() +(Delta < 0 ? -1 : 1)) % PAGE_COUNT + PAGE_COUNT) % PAGE_COUNT);
}

void ULoadoutV2ScreenWidget::ShowTab(ELoadoutV2Tab NewTab)
{
	Tab = NewTab;
	Mode = Tab == ELoadoutV2Tab::Skills ? ELoadoutV2Mode::SkillRows : ELoadoutV2Mode::List;
	SkillsReturnLine = INDEX_NONE;
	Selected = 0;
	bLandOnPiece = true;
	Message = FText::GetEmpty();
	RefreshData();
	if (IsOnSkillsTab())
	{
		LogSkillsTab();
	}
	else if (IsOnInventoryList() && Members.IsValidIndex(MemberIndex))
	{
		UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] Inventory tab, %s:\n%s"), *Members[MemberIndex].Name.ToString(), *WoRLoadoutV2::GetInventoryPageString(InventoryPage));
	}
}

bool ULoadoutV2ScreenWidget::IsGridPackedLeft() const
{
	const UScrollBoxSlot *TilesSlot = GridTilePanel ? Cast<UScrollBoxSlot>(GridTilePanel->Slot) : nullptr;
	return TilesSlot && TilesSlot->GetHorizontalAlignment() == HAlign_Left;
}

void ULoadoutV2ScreenWidget::PutPickedSkill()
{
	if (!SkillChoices.IsValidIndex(Selected) || !SkillRows.IsValidIndex(SkillRowSelected) || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	const FLoadoutScreenChoice Choice = SkillChoices[Selected];
	if (!Choice.Refusal.IsEmpty())
	{
		Message = Choice.Refusal;
		RefreshView();
		return;
	}
	const FLoadoutV2SkillRowRef Ref = SkillRows[SkillRowSelected];
	const FLoadoutScreenRow *Row = WoRLoadoutV2Skills::FindRow(SkillsPage, Ref);
	if (!Row)
	{
		return;
	}
	const FLoadoutSkillTab SkillTab = SkillsPage.Source.Tabs[Ref.Tab];
	const FLoadoutScreenRow SlotRow = *Row;
	Message = WoRLoadoutSkills::ApplySkill(GetWorld(), Members[MemberIndex], SkillTab, SlotRow, Choice.Row.Skill);
	if (Message.IsEmpty())
	{
		UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: %s put in a slot of %s"), *Members[MemberIndex].Name.ToString(), *Choice.Row.Name.ToString(),
			   *SkillTab.Title.ToString());
	}
	Mode = ELoadoutV2Mode::SkillRows;
	Selected = SkillRowSelected;
	RefreshData();
	if (const int32 Landed = WoRLoadoutV2Skills::FindShownLine(SkillRows, Ref); Landed != INDEX_NONE && Landed != Selected)
	{
		Selected = Landed;
		RefreshView();
	}
}

FText ULoadoutV2ScreenWidget::GetSkillsFullMessage() const
{
	const int32 Entry = GetSkillEntry();
	const FLoadoutV2SkillRowRef *Add = SkillRows.FindByPredicate([this, Entry](const FLoadoutV2SkillRowRef &Ref)
																 { return Ref.bAdd && Ref.Entry == Entry && (!SkillRows.IsValidIndex(Selected) || !SkillRows[Selected].bAdd || Ref.Tab == SkillRows[Selected].Tab); });
	const bool bSchool = Add && SkillsPage.Entries.IsValidIndex(Entry) && SkillsPage.Entries[Entry].bInnate && SkillsPage.Source.Tabs.IsValidIndex(Add->Tab);
	const int32 Total = bSchool ? SkillsPage.Source.Tabs[Add->Tab].Rows.Num() : SkillsPage.Entries.IsValidIndex(Entry) ? SkillsPage.Entries[Entry].Total : 0;
	return FText::Format(LOCTEXT("SkillSlotsFull", "All {0} slots are used: take one out first."), Total);
}

int32 ULoadoutV2ScreenWidget::GetPickedSlotNumber() const
{
	return SkillRows.IsValidIndex(SkillRowSelected) ? WoRLoadoutV2Skills::GetSlotNumber(SkillsPage, GetSkillEntry(), SkillRows[SkillRowSelected]) : INDEX_NONE;
}

void ULoadoutV2ScreenWidget::PressA()
{
	if (YesNoBox && YesNoBox->IsOpen())
	{
		YesNoBox->Answer();
		return;
	}
	switch (Mode)
	{
	case ELoadoutV2Mode::ApparelItems:
		PickApparel();
		return;
	case ELoadoutV2Mode::CosmeticChoices:
		PickCosmetic();
		return;
	case ELoadoutV2Mode::SkillRows:
		if (!SkillRows.IsValidIndex(Selected))
		{
			return;
		}
		if (SkillRows[Selected].bHeader)
		{
			ToggleSkillSection(SkillRows[Selected].Entry);
			return;
		}
		if (SkillRows[Selected].IsFullAddRow())
		{
			Message = GetSkillsFullMessage();
			RefreshView();
			return;
		}
		SkillRowSelected = Selected;
		Mode = ELoadoutV2Mode::SkillPicker;
		bSkillsAllLearned = false;
		bGridFiltered = false;
		bOnGridKinds = false;
		Selected = 0;
		Message = FText::GetEmpty();
		RefreshData();
		if (SkillChoices.IsEmpty())
		{
			bOnGridKinds = true;
			Message = LOCTEXT("NoSkillToPick", "No learned skill fits this slot.");
			RefreshView();
		}
		LogGrid();
		return;
	case ELoadoutV2Mode::SkillPicker:
		if (IsOnSkillFits())
		{
			bOnGridKinds = SkillChoices.IsEmpty();
			RefreshView();
			return;
		}
		PutPickedSkill();
		return;
	case ELoadoutV2Mode::List:
		if (Tab == ELoadoutV2Tab::Inventory)
		{
			WearFromInventory();
		}
		else if (Tab == ELoadoutV2Tab::Apparel || IsOnApparelLine())
		{
			OpenApparelItems();
		}
		else if (Tab == ELoadoutV2Tab::Cosmetics && GetCosmeticRow(Selected))
		{
			OpenCosmeticChoices();
		}
		else if (IsOnAddFrame())
		{
			OpenWindowForNew();
		}
		else if (const FLoadoutV2Entry *Entry = GetFocusedEntry())
		{
			OpenWindowForEntry(*Entry);
		}
		else if (const FLoadoutV2ListRow *Row = GetListRow(Selected))
		{
			if (IsLoadoutV2SectionHeader(Row->Kind))
			{
				ToggleSection(Row->Kind, Row->Index);
				return;
			}
			Message = Row->Kind == ELoadoutV2ListRowKind::Innate ? LOCTEXT("InnateCantRemove", "A Refractor's innate element is fixed: it never comes off.")
																 : LOCTEXT("ItemPickOnPouch", "Fight items are picked on the Inventory page's Pouch.");
			RefreshView();
		}
		return;
	case ELoadoutV2Mode::Options:
		SelectOption();
		return;
	case ELoadoutV2Mode::Saved:
		UseSaved();
		return;
	case ELoadoutV2Mode::WindowKind:
		if (!Kinds.IsValidIndex(Selected))
		{
			return;
		}
		if (!Kinds[Selected].Refusal.IsEmpty())
		{
			Message = Kinds[Selected].Refusal;
			RefreshView();
			return;
		}
		StartDraft(Kinds[Selected].Kind);
		return;
	case ELoadoutV2Mode::WindowSlots:
		if (IsLineRefused(Selected))
		{
			Message = LoadoutV2ScreenStyle::GetSlotBlocker(Draft, Slots[Selected]);
			RefreshView();
			return;
		}
		OpenSlot(Selected);
		return;
	case ELoadoutV2Mode::WindowItems:
		if (IsPieceOptionsOpen())
		{
			PickPieceOption();
			return;
		}
		if (IsOnGridKinds())
		{
			bOnGridKinds = false;
			RefreshView();
			return;
		}
		if (!Items.IsValidIndex(Selected))
		{
			return;
		}
		if (Items[Selected].bEquipped || Items[Selected].bRestore)
		{
			RemoveEquipped();
		}
		else
		{
			PickItem();
		}
		return;
	case ELoadoutV2Mode::WindowAsk:
		ApplyWindowDraft();
		return;
	default:
		return;
	}
}

void ULoadoutV2ScreenWidget::PressCompare()
{
	if (Mode == ELoadoutV2Mode::List || Mode == ELoadoutV2Mode::SkillRows || Mode == ELoadoutV2Mode::SkillPicker)
	{
		bSimpleView = !bSimpleView;
		RefreshView();
		return;
	}
	if (Mode == ELoadoutV2Mode::WindowItems)
	{
		bComparing = !bComparing;
		RefreshView();
		return;
	}
	if (Mode == ELoadoutV2Mode::Saved)
	{
		DuplicateSaved();
	}
}

void ULoadoutV2ScreenWidget::PressConfirm()
{
	if (Mode == ELoadoutV2Mode::List)
	{
		if (!Members.IsValidIndex(MemberIndex))
		{
			return;
		}
		ListSelected = Selected;
		Mode = ELoadoutV2Mode::Options;
		Selected = 0;
		bRemoveAllArmed = false;
		Message = FText::GetEmpty();
		RefreshView();
		return;
	}
	// Q-633
	if (Mode == ELoadoutV2Mode::WindowItems && !IsOnGridKinds())
	{
		IsPieceOptionsOpen() ? ClosePieceOptions() : OpenPieceOptions();
		return;
	}
	if (Mode == ELoadoutV2Mode::SkillRows)
	{
		// Q-440d
		if (SkillRows.IsValidIndex(Selected) && SkillRows[Selected].bAdd)
		{
			Message = LOCTEXT("SkillAddNothingOut", "Nothing to take out.");
			RefreshView();
			return;
		}
		const FLoadoutScreenRow *Row = SkillRows.IsValidIndex(Selected) ? WoRLoadoutV2Skills::FindRow(SkillsPage, SkillRows[Selected]) : nullptr;
		if (Row && Members.IsValidIndex(MemberIndex))
		{
			const FLoadoutSkillTab SkillTab = SkillsPage.Source.Tabs[SkillRows[Selected].Tab];
			const FLoadoutScreenRow SlotRow = *Row;
			Message = WoRLoadoutSkills::ApplySkill(GetWorld(), Members[MemberIndex], SkillTab, SlotRow, nullptr);
			RefreshData();
		}
		return;
	}
	if (Mode == ELoadoutV2Mode::Saved)
	{
		StartRename();
	}
}

void ULoadoutV2ScreenWidget::PressSetActive()
{
	if (Mode != ELoadoutV2Mode::List && Mode != ELoadoutV2Mode::Options)
	{
		return;
	}
	const FLoadoutV2Entry *Entry = GetFocusedEntry();
	if (!Entry || Entry->Kind != ELoadoutV2EntryKind::Weapon || !Members.IsValidIndex(MemberIndex))
	{
		Message = LOCTEXT("SetActiveNotWeapon", "Only a weapon entry can be set active.");
		RefreshView();
		return;
	}
	// D-207
	FLoadoutScreenRow Row;
	Row.Kind = ELoadoutScreenRowKind::Weapon;
	Row.Place = Entry->Place == ELoadoutV2Place::Secondary ? ELoadoutScreenPlace::Secondary : ELoadoutScreenPlace::Primary;
	Row.bActive = Entry->bActive || !Page.Entries.ContainsByPredicate([](const FLoadoutV2Entry &Each) { return Each.bActive; });
	const FText Name = Entry->Name;
	Message = WoRLoadoutScreen::SetRowActive(GetWorld(), Members[MemberIndex], Row);
	if (Message.IsEmpty())
	{
		UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: %s set active"), *Members[MemberIndex].Name.ToString(), *Name.ToString());
	}
	if (Mode == ELoadoutV2Mode::Options)
	{
		Mode = ELoadoutV2Mode::List;
		Selected = ListSelected;
	}
	RefreshData();
}

bool ULoadoutV2ScreenWidget::JumpToEntrySkills()
{
	if (Mode != ELoadoutV2Mode::List && Mode != ELoadoutV2Mode::Options)
	{
		return false;
	}
	const int32 Line = Mode == ELoadoutV2Mode::List ? Selected : ListSelected;
	const FLoadoutV2Entry *Entry = GetFocusedEntry();
	const int32 EntryIndex = ListRows.IsValidIndex(Line) && ListRows[Line].Kind == ELoadoutV2ListRowKind::Entry ? ListRows[Line].Index : INDEX_NONE;
	const int32 Found = Entry && EntryIndex != INDEX_NONE && Members.IsValidIndex(MemberIndex)
							? WoRLoadoutV2Skills::FindEntryFor(WoRLoadoutV2Skills::Build(WoRLoadoutSkills::BuildSkillsPage(GetWorld(), Members[MemberIndex]), Page), EntryIndex)
							: INDEX_NONE;
	if (Found == INDEX_NONE)
	{
		Mode = ELoadoutV2Mode::List;
		Selected = Line;
		Message = LOCTEXT("SkillsJumpNone", "This line has no skill slots. Focus a weapon or an adapter.");
		RefreshData();
		return false;
	}
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: Equipment line %d -> its skill slots (Skills entry %d)"), *Members[MemberIndex].Name.ToString(), Line, Found);
	ShowTab(ELoadoutV2Tab::Skills);
	SkillsReturnLine = Line;
	ClosedSkillEntries.Remove(Found);
	Mode = ELoadoutV2Mode::SkillRows;
	RefreshData();
	const int32 Header = SkillRows.IndexOfByPredicate([Found](const FLoadoutV2SkillRowRef &Ref) { return Ref.bHeader && Ref.Entry == Found; });
	Selected = SkillRows.IsValidIndex(Header + 1) && SkillRows[Header + 1].Entry == Found ? Header + 1 : FMath::Max(0, Header);
	RefreshView();
	return Mode == ELoadoutV2Mode::SkillRows;
}

bool ULoadoutV2ScreenWidget::NativeOnHandleBackAction()
{
	PlayCue(EWoRMenuCue::Back);
	if (YesNoBox && YesNoBox->IsOpen())
	{
		YesNoBox->Choose(false);
		return true;
	}
	Message = FText::GetEmpty();
	if (bRenaming)
	{
		CancelRename();
		return true;
	}
	if (InvAskedGear.IsValid())
	{
		InvAskedGear.Invalidate();
		RefreshView();
		return true;
	}
	if (bGiving)
	{
		bGiving = false;
		RefreshView();
		return true;
	}
	if (!bOnLoadoutSide && IsAboveInventoryTiles())
	{
		bOnInvFilters = false;  // D-249
		bOnInvKinds = false;
		RefreshView();
		return true;
	}
	switch (Mode)
	{
	case ELoadoutV2Mode::Options:
		if (bBackClosesOptions)
		{
			bBackClosesOptions = false;
			return Super::NativeOnHandleBackAction();
		}
		Mode = ELoadoutV2Mode::List;
		Selected = ListSelected;
		bRemoveAllArmed = false;
		RefreshData();
		return true;
	case ELoadoutV2Mode::SkillPicker:
		Mode = ELoadoutV2Mode::SkillRows;
		Selected = SkillRowSelected;
		SkillChoices.Reset();
		RefreshData();
		return true;
	case ELoadoutV2Mode::SkillRows:
		if (SkillsReturnLine != INDEX_NONE)
		{
			const int32 Line = SkillsReturnLine;
			ShowTab(ELoadoutV2Tab::Weapons);
			Selected = Line;
			RefreshData();
			return true;
		}
		return Super::NativeOnHandleBackAction();
	case ELoadoutV2Mode::ApparelItems:
		Mode = ELoadoutV2Mode::List;
		Selected = ListSelected;
		Items.Reset();
		RefreshData();
		return true;
	case ELoadoutV2Mode::CosmeticChoices:
		Mode = ELoadoutV2Mode::List;
		Selected = ListSelected;
		RefreshData();
		return true;
	case ELoadoutV2Mode::Saved:
		Mode = ELoadoutV2Mode::Options;
		Selected = FMath::Max(0, static_cast<int32>(Algo::IndexOf(LoadoutV2ScreenStyle::OptionOrder, ELoadoutV2Option::SavedLoadouts)));
		RefreshView();
		return true;
	case ELoadoutV2Mode::WindowAsk:
	{
		ResetDraftToLoadout();
		Mode = ELoadoutV2Mode::WindowItems;
		bComparing = false;
		bOnGridKinds = false;
		PickedSocket = INDEX_NONE;
		Message = FText::GetEmpty();
		RefreshData();
		Selected = FMath::Clamp(Selected, 0, FMath::Max(0, Items.Num() - 1));
		RefreshView();
		return true;
	}
	case ELoadoutV2Mode::WindowItems:
		if (IsPieceOptionsOpen())
		{
			ClosePieceOptions();
			return true;
		}
		if (SwapArmedLine != INDEX_NONE)
		{
			SwapArmedLine = INDEX_NONE;  // Q-648
			Message = FText::GetEmpty();
			RefreshView();
			return true;
		}
		SetHovered(INDEX_NONE, INDEX_NONE, INDEX_NONE);  // D-248
		HoveredGridTab = INDEX_NONE;
		Mode = ELoadoutV2Mode::WindowSlots;
		Selected = SlotIndex;
		Items.Reset();
		PickedSocket = INDEX_NONE;
		bComparing = false;
		bRemoveArmed = false;
		SwapArmedLine = INDEX_NONE;
		RefreshView();
		return true;
	case ELoadoutV2Mode::WindowKind:
	case ELoadoutV2Mode::WindowSlots:
		CloseWindow();
		return true;
	case ELoadoutV2Mode::List:
	default:
		return Super::NativeOnHandleBackAction();
	}
}

FReply ULoadoutV2ScreenWidget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	using namespace WoRMenuStyle;
	const FKey Key = InKeyEvent.GetKey();
	if (bRenaming)
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	if (YesNoBox && YesNoBox->IsOpen())
	{
		if (!InKeyEvent.IsRepeat())
		{
			YesNoBox->HandleKey(Key);
		}
		return FReply::Handled();
	}
	const int32 DeltaX = IsRightKey(Key) ? 1 : IsLeftKey(Key) ? -1 : 0;
	const int32 DeltaY = IsDownKey(Key) ? 1 : IsUpKey(Key) ? -1 : 0;
	if (DeltaX != 0 || DeltaY != 0)
	{
		if (InKeyEvent.IsRepeat())
		{
			return FReply::Handled();
		}
		if (MoveInDirection(DeltaX, DeltaY))
		{
			StartHold(Key, DeltaX, DeltaY);
			return FReply::Handled();
		}
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	if (!bOnLoadoutSide && IsInventoryGrid())
	{
		if (IsTabPrevKey(Key) || IsTabNextKey(Key) || IsSecondActionKey(Key) || IsHelpKey(Key) || IsConfirmKey(Key) || IsToggleKey(Key))
		{
			if (InKeyEvent.IsRepeat())
			{
				return FReply::Handled();
			}
			if (IsTabPrevKey(Key) || IsTabNextKey(Key))
			{
				SwitchTab(IsTabNextKey(Key) ? 1 : -1);
				PlayCue(EWoRMenuCue::Move);
			}
			else if (IsSecondActionKey(Key) || IsHelpKey(Key))
			{
				CycleInventorySort();
				PlayCue(EWoRMenuCue::Confirm);
			}
			else if (IsConfirmKey(Key) && IsAboveInventoryTiles())
			{
				bOnInvFilters = false;
				bOnInvKinds = false;
				RefreshView();
				PlayCue(EWoRMenuCue::Confirm);
			}
			else if (IsConfirmKey(Key) && InvPage.Tiles.IsValidIndex(InvSelected))
			{
				const int32 Button = bGiving ? GiveSelected : IsInventoryPieceAsked() ? ACTION_PIECE : ACTION_PRIMARY;
				const bool bRefused = !InvActions.IsValidIndex(Button) || !InvActions[Button].Refusal.IsEmpty();
				UBorder *Pressed = bGiving && RightButtonPlates.IsValidIndex(Button) ? RightButtonPlates[Button].Get() : GetLitItem();
				PressInventoryButton(Button);
				PressItem(Pressed);
				PlayCue(bRefused ? EWoRMenuCue::Refused : EWoRMenuCue::Confirm);
			}
			else if (IsToggleKey(Key) && !bGiving && InvPage.Tiles.IsValidIndex(InvSelected))
			{
				const bool bRefused = !InvActions.IsValidIndex(ACTION_GIVE) || !InvActions[ACTION_GIVE].Refusal.IsEmpty();
				PressGive();
				PlayCue(bRefused ? EWoRMenuCue::Refused : EWoRMenuCue::Confirm);
			}
			return FReply::Handled();
		}
		if (Key == EKeys::V || Key == EKeys::Gamepad_LeftThumbstick || Key == EKeys::Six)
		{
			return FReply::Handled();
		}
	}
	if (IsPickGrid())
	{
		// D-248
		if (IsTabPrevKey(Key) || IsTabNextKey(Key))
		{
			if (!InKeyEvent.IsRepeat())
			{
				CycleGridFilter(IsTabNextKey(Key) ? 1 : -1);
				PlayCue(EWoRMenuCue::Move);
			}
			return FReply::Handled();
		}
	}
	if (IsSubTabPrevKey(Key) || IsSubTabNextKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			MoveMember(IsSubTabNextKey(Key) ? 1 : -1);
			PlayCue(EWoRMenuCue::Move);
		}
		return FReply::Handled();
	}
	if ((IsTabPrevKey(Key) || IsTabNextKey(Key)) && IsLoadoutAtTopLevel())
	{
		if (!InKeyEvent.IsRepeat())
		{
			SwitchTab(IsTabNextKey(Key) ? 1 : -1);
			PlayCue(EWoRMenuCue::Move);
		}
		return FReply::Handled();
	}
	if (Key == EKeys::V && (Mode == ELoadoutV2Mode::List || Mode == ELoadoutV2Mode::SkillRows || Mode == ELoadoutV2Mode::SkillPicker))
	{
		if (!InKeyEvent.IsRepeat())
		{
			PressCompare();
		}
		return FReply::Handled();
	}
	if (Key == EKeys::Gamepad_LeftThumbstick || Key == EKeys::Six)  // D-207
	{
		if (!InKeyEvent.IsRepeat())
		{
			PressSetActive();
		}
		return FReply::Handled();
	}
	if (LoadoutV2ScreenStyle::IsSkillsJumpKey(Key) && Mode == ELoadoutV2Mode::List && Tab == ELoadoutV2Tab::Weapons && !IsInventoryBox())
	{
		if (!InKeyEvent.IsRepeat())
		{
			PlayCue(JumpToEntrySkills() ? EWoRMenuCue::Confirm : EWoRMenuCue::Refused);
		}
		return FReply::Handled();
	}
	if (IsConfirmKey(Key) || IsToggleKey(Key) || IsSecondActionKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			UBorder *Pressed = IsConfirmKey(Key) ? GetLitItem() : nullptr;
			const bool bRefused = IsConfirmKey(Key) && IsLitRefused();
			IsConfirmKey(Key) ? PressA() : IsToggleKey(Key) ? PressCompare() : PressConfirm();
			PressItem(Pressed);
			PlayCue(bRefused ? EWoRMenuCue::Refused : EWoRMenuCue::Confirm);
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

void ULoadoutV2ScreenWidget::SelectOption()
{
	using namespace LoadoutV2ScreenStyle;
	if (Selected < 0 || Selected >= OptionCount || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	switch (OptionOrder[Selected])
	{
	case ELoadoutV2Option::SetActive:
		PressSetActive();
		return;
	case ELoadoutV2Option::Skills:
		JumpToEntrySkills();
		return;
	case ELoadoutV2Option::RemoveAllGear:
	{
		if (!bRemoveAllArmed)
		{
			bRemoveAllArmed = true;
			RefreshView();
			return;
		}
		bRemoveAllArmed = false;
		ULoadoutComponent *Loadout = nullptr;
		UInventoryComponent *Inventory = nullptr;
		const FCombatLoadout *Active = nullptr;
		if (!FindActive(Loadout, Inventory, Active))
		{
			Message = LOCTEXT("MemberNotHere", "This character isn't here.");
			RefreshView();
			return;
		}
		const ECharacterClass Class = Members[MemberIndex].Class;
		int32 Removed = 0;
		FText Refusal;
		if (!Loadout->TryChangeGear(Inventory->ActiveLoadoutIndex, [Class, &Removed](FCombatLoadout &Changed) { Removed = WoRLoadoutV2::RemoveAllGear(Changed, Class); },
									Refusal))
		{
			Message = Refusal;
		}
		else
		{
			Message = Removed > 0 ? FText::Format(LOCTEXT("RemovedAll", "{0} entries came out. The first stays: every loadout keeps one."), FText::AsNumber(Removed))
								  : LOCTEXT("RemovedNone", "Nothing to remove: every loadout keeps its first entry.");
			UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: Remove all gear took out %d entries"), *Members[MemberIndex].Name.ToString(), Removed);
		}
		Mode = ELoadoutV2Mode::List;
		Selected = 0;
		RefreshData();
		return;
	}
	case ELoadoutV2Option::Help:
		Message = LOCTEXT("HelpText", "Left: your entries; the box shows the focused one. {Confirm} edits an entry, or adds one on the frame. {Toggle} switches the full and "
									  "simple view. {SetActive} puts a weapon entry in hand. {Skills} opens a weapon's or adapter's skill slots. Cells: only what sits in the sockets costs (crystal or stone 1, "
									  "evolution 2).");
		RefreshView();
		return;
	case ELoadoutV2Option::SavedLoadouts:
		OpenSaved();
		return;
	case ELoadoutV2Option::CosmeticsShortcuts:
	default:
		Message = LOCTEXT("OptionNotYet", "Not here yet.");
		RefreshView();
		return;
	}
}

void ULoadoutV2ScreenWidget::OpenApparelItems()
{
	if (!GetFocusedApparelRow())
	{
		return;
	}
	ListSelected = Selected;
	Mode = ELoadoutV2Mode::ApparelItems;
	Selected = 0;
	PickedSocket = INDEX_NONE;
	Message = FText::GetEmpty();
	RefreshData();
	if (Items.IsEmpty())
	{
		Mode = ELoadoutV2Mode::List;
		Selected = ListSelected;
		Message = LOCTEXT("NoApparelToPick", "You own no apparel that isn't worn already.");
		RefreshView();
	}
}

void ULoadoutV2ScreenWidget::BuildApparelItems()
{
	Items.Reset();
	const FLoadoutScreenRow *Row = GetFocusedApparelRow();
	if (!Row || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	if (Row->Kind == ELoadoutScreenRowKind::Apparel)
	{
		FLoadoutV2WindowItem &Worn = Items.AddDefaulted_GetRef();
		Worn.Name = Row->Name;
		Worn.Line = LoadoutV2ScreenStyle::ApparelLine(*Row);
		Worn.bEquipped = true;
		Worn.Socket.Row = *Row;
	}
	for (const FLoadoutScreenChoice &Choice : WoRLoadoutApparel::BuildApparelChoices(GetWorld(), Members[MemberIndex], *Row))
	{
		FLoadoutV2WindowItem &Item = Items.AddDefaulted_GetRef();
		Item.Name = Choice.Row.Name;
		Item.Line = LoadoutV2ScreenStyle::ApparelLine(Choice.Row);
		Item.Refusal = Choice.Refusal;
		Item.Socket = Choice;
	}
}

void ULoadoutV2ScreenWidget::PickApparel()
{
	const FLoadoutScreenRow *Row = GetFocusedApparelRow();
	if (!Row || !Items.IsValidIndex(Selected) || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	const FLoadoutScreenRow Place = *Row;
	const FLoadoutV2WindowItem Item = Items[Selected];
	Message = Item.bEquipped ? WoRLoadoutApparel::TakeOffRow(GetWorld(), Members[MemberIndex], Place)
							 : WoRLoadoutApparel::ApplyApparelChoice(GetWorld(), Members[MemberIndex], Place, Item.Socket);
	if (Message.IsEmpty())
	{
		UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: apparel %s %s"), *Members[MemberIndex].Name.ToString(), *Item.Name.ToString(),
			   Item.bEquipped ? TEXT("taken off") : TEXT("put on"));
		Mode = ELoadoutV2Mode::List;
		Selected = ListSelected;
		Items.Reset();
	}
	RefreshData();
}

void ULoadoutV2ScreenWidget::OpenCosmeticChoices()
{
	if (!GetCosmeticRow(Selected))
	{
		return;
	}
	ListSelected = Selected;
	Mode = ELoadoutV2Mode::CosmeticChoices;
	Message = FText::GetEmpty();
	RefreshData();
	Selected = FMath::Max(0, CosmeticChoices.IndexOfByPredicate([](const FLoadoutCosmeticChoice &Choice) { return Choice.bPicked; }));
	if (CosmeticChoices.Num() == 1)
	{
		Message = LOCTEXT("NoCosmeticLooks", "No other look for this element yet: looks come as items.");
	}
	RefreshView();
}

void ULoadoutV2ScreenWidget::PickCosmetic()
{
	UPoolSubsystem *Pool = WoRLoadoutCosmetics::FindPool(GetWorld());
	const FLoadoutCosmeticRow *Lit = GetCosmeticRow(ListSelected);
	if (!Pool || !CosmeticChoices.IsValidIndex(Selected) || !Lit || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	const FLoadoutCosmeticRow Row = *Lit;
	const FLoadoutCosmeticChoice Choice = CosmeticChoices[Selected];
	const EInfusionLookKind Place = GetCosmeticPlace();
	if (WoRLoadoutCosmetics::PickChoice(*Pool, Members[MemberIndex].Key, Place, Row.LookKey, Choice))
	{
		const FText PlaceName = WoRLoadoutCosmetics::GetPlaceName(Place);
		UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: %s %s look %s"), *Members[MemberIndex].Name.ToString(), *PlaceName.ToString(), *Row.Name.ToString(), *Choice.Name.ToString());
		Message = FText::Format(LOCTEXT("CosmeticWornPlace", "{0} wears {1} for {2} ({3})."), Members[MemberIndex].Name, Choice.Name, Row.Name, PlaceName);
		Mode = ELoadoutV2Mode::List;
		Selected = ListSelected;
	}
	else
	{
		Message = LOCTEXT("CosmeticRefused", "That look can't be worn (not owned).");
	}
	PlayCue(Mode == ELoadoutV2Mode::List ? EWoRMenuCue::Confirm : EWoRMenuCue::Refused);
	RefreshData();
}

EInfusionLookKind ULoadoutV2ScreenWidget::GetCosmeticPlace() const
{
	const TArray<EInfusionLookKind> &Places = WoRLoadoutCosmetics::GetPlaces();
	int32 Line = Mode == ELoadoutV2Mode::CosmeticChoices ? ListSelected : Selected;
	while (ListRows.IsValidIndex(Line) && ListRows[Line].Kind != ELoadoutV2ListRowKind::CosmeticHeader)
	{
		--Line;
	}
	return Places[ListRows.IsValidIndex(Line) ? FMath::Clamp(ListRows[Line].Index, 0, Places.Num() - 1) : 0];
}

const FLoadoutCosmeticRow *ULoadoutV2ScreenWidget::GetCosmeticRow(int32 Line) const
{
	const FLoadoutV2ListRow *Row = Tab == ELoadoutV2Tab::Cosmetics && ListRows.IsValidIndex(Line) ? &ListRows[Line] : nullptr;
	return Row && Row->Kind == ELoadoutV2ListRowKind::Cosmetic && CosmeticRows.IsValidIndex(Row->Index) ? &CosmeticRows[Row->Index] : nullptr;
}

void ULoadoutV2ScreenWidget::OpenSaved()
{
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!FindActive(Loadout, Inventory, Active))
	{
		Message = LOCTEXT("MemberNotHere", "This character isn't here.");
		RefreshView();
		return;
	}
	Mode = ELoadoutV2Mode::Saved;
	Selected = FMath::Max(0, Inventory->ActiveLoadoutIndex);
	Message = FText::GetEmpty();
	RefreshData();
}

void ULoadoutV2ScreenWidget::UseSaved()
{
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!Saved.Rows.IsValidIndex(Selected) || !FindActive(Loadout, Inventory, Active))
	{
		return;
	}
	const FLoadoutSavedRow Row = Saved.Rows[Selected];
	if (Row.IsNewLine())
	{
		int32 NewIndex = INDEX_NONE;
		Message = WoRLoadoutSaved::CreateNew(*Loadout, *Inventory, NewIndex);
		Selected = NewIndex != INDEX_NONE ? NewIndex : Selected;
		RefreshData();
		return;
	}
	Message = WoRLoadoutSaved::SetActive(*Loadout, *Inventory, Row.LoadoutIndex);
	if (Message.IsEmpty())
	{
		Message = FText::Format(LOCTEXT("SavedNowUsed", "{0} is now in use."), WoRKeyHints::Literal(Row.Name));
		Mode = ELoadoutV2Mode::List;
		Selected = 0;
		ListSelected = 0;
	}
	RefreshData();
}

void ULoadoutV2ScreenWidget::DuplicateSaved()
{
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!Saved.Rows.IsValidIndex(Selected) || Saved.Rows[Selected].IsNewLine() || !FindActive(Loadout, Inventory, Active))
	{
		return;
	}
	int32 NewIndex = INDEX_NONE;
	Message = WoRLoadoutSaved::Duplicate(*Loadout, *Inventory, Saved.Rows[Selected].LoadoutIndex, NewIndex);
	Selected = NewIndex != INDEX_NONE ? NewIndex : Selected;
	RefreshData();
}

void ULoadoutV2ScreenWidget::StartRename()
{
	if (bRenaming || !Saved.Rows.IsValidIndex(Selected))
	{
		return;
	}
	if (Saved.Rows[Selected].IsNewLine())
	{
		Message = LOCTEXT("RenameNewLine", "Make the loadout first ({Confirm}), then name it.");
		RefreshView();
		return;
	}
	bRenaming = true;
	SetHovered(INDEX_NONE, INDEX_NONE, INDEX_NONE);
	Message = FText::GetEmpty();
	if (NameBox)
	{
		NameBox->SetText(Saved.Rows[Selected].Name);
		NameBox->SetVisibility(ESlateVisibility::Visible);
		NameBox->SetKeyboardFocus();
	}
	RefreshView();
}

void ULoadoutV2ScreenWidget::CommitRename(const FText &NewName)
{
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (bRenaming && Saved.Rows.IsValidIndex(Selected) && FindActive(Loadout, Inventory, Active))
	{
		Message = WoRLoadoutSaved::Rename(*Loadout, *Inventory, Saved.Rows[Selected].LoadoutIndex, NewName);
	}
	CancelRename();
}

void ULoadoutV2ScreenWidget::CancelRename()
{
	if (!bRenaming)
	{
		return;
	}
	bRenaming = false;
	if (NameBox)
	{
		WoRMenuStyle::SetShown(NameBox, false);
		if (UWidget *Target = GetDesiredFocusTarget())
		{
			Target->SetFocus();
		}
	}
	RefreshData();
}

void ULoadoutV2ScreenWidget::HandleNameCommitted(const FText &Text, ETextCommit::Type CommitMethod)
{
	if (!bRenaming)
	{
		return;
	}
	CommitMethod == ETextCommit::OnEnter ? CommitRename(Text) : CancelRename();
}

bool ULoadoutV2ScreenWidget::PrepareWindow(const FLoadoutV2Entry *Entry)
{
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!FindActive(Loadout, Inventory, Active))
	{
		return false;
	}
	ListSelected = Selected;
	bEditing = Entry != nullptr;
	EditEntry = Entry ? *Entry : FLoadoutV2Entry();
	Draft = Entry ? WoRLoadoutV2::DraftFromEntry(*Active, *Entry) : FLoadoutV2Draft();
	KindDrafts.Reset();
	Slots.Reset();
	Items.Reset();
	Mode = ELoadoutV2Mode::WindowSlots; // B-633: any window step reads the kinds (RefreshData); WindowKind is OBSOLETE
	Selected = 0;
	Message = FText::GetEmpty();
	RefreshData();
	return true;
}

void ULoadoutV2ScreenWidget::OpenWindowForNew()
{
	if (!PrepareWindow(nullptr))
	{
		return;
	}
	const FLoadoutV2KindChoice *Open = Kinds.FindByPredicate([](const FLoadoutV2KindChoice &Kind) { return Kind.Refusal.IsEmpty(); });
	if (!Open)
	{
		const FText Refusal = Kinds.IsEmpty() ? LOCTEXT("InventoryNoPlace", "There's no place for it.") : Kinds[0].Refusal;
		CloseWindow();
		Message = Refusal;
		RefreshView();
		return;
	}
	StartDraft(Open->Kind);
	OpenSlot(0);
}

void ULoadoutV2ScreenWidget::OpenWindowForEntry(const FLoadoutV2Entry &Entry)
{
	if (!PrepareWindow(&Entry))
	{
		return;
	}
	StartDraft(Draft.Kind);
	OpenSlot(0);
}

bool ULoadoutV2ScreenWidget::IsReplacingKind() const
{
	return bEditing && Draft.Kind != WoRLoadoutV2::GetDraftKind(EditEntry.Kind);
}

void ULoadoutV2ScreenWidget::StartDraft(ELoadoutV2DraftKind Kind)
{
	if (!bEditing || Kind != WoRLoadoutV2::GetDraftKind(EditEntry.Kind))
	{
		Draft = FLoadoutV2Draft();
		Draft.Kind = Kind;
	}
	Slots = LoadoutV2ScreenStyle::GetDraftSlots(Draft);
	SlotIndex = 0;
	Items.Reset();
	PickedSocket = INDEX_NONE;
	bComparing = false;
	bRemoveArmed = false;
	SwapArmedLine = INDEX_NONE;
	Mode = ELoadoutV2Mode::WindowSlots;
	Selected = 0;
	Message = FText::GetEmpty();
	RefreshView();
}

FText ULoadoutV2ScreenWidget::GetSlotName(ELoadoutV2Slot GearSlot) const
{
	switch (GearSlot)
	{
	case ELoadoutV2Slot::MainHand:
		return LOCTEXT("SlotMainHand", "Main hand");
	case ELoadoutV2Slot::OffHand:
		return LOCTEXT("SlotOffHand", "Off hand");
	case ELoadoutV2Slot::Adapter:
		return WoRGameNames::GetAdapterWord();
	case ELoadoutV2Slot::Evolution:
		return Members.IsValidIndex(MemberIndex) ? FText::Format(LOCTEXT("SlotEvolution", "{0}'s evolution"), Members[MemberIndex].Name)
												 : LOCTEXT("SlotEvolutionPlain", "Evolution");
	case ELoadoutV2Slot::Socket1:
		return LOCTEXT("SlotSocket1", "Augment socket 1");
	case ELoadoutV2Slot::Socket2:
	default:
		return LOCTEXT("SlotSocket2", "Augment socket 2");
	}
}

FText ULoadoutV2ScreenWidget::GetSlotValue(ELoadoutV2Slot GearSlot) const
{
	using namespace LoadoutV2ScreenStyle;
	switch (GearSlot)
	{
	case ELoadoutV2Slot::MainHand:
		return Draft.MainHand.IsValid() ? WeaponName(Draft.MainHand) : LOCTEXT("SlotPick", "pick one");
	case ELoadoutV2Slot::OffHand:
		return Draft.OffHand.IsValid() ? WeaponName(Draft.OffHand) : LOCTEXT("SlotOffHandEmpty", "empty (a weapon alone)");
	case ELoadoutV2Slot::Adapter:
		return Draft.Adapter.Ring ? WoRGameNames::GetAdapterName(Draft.Adapter.Ring, Draft.Socket1) : LOCTEXT("SlotPick", "pick one");
	case ELoadoutV2Slot::Evolution:
		return Draft.Socket1.IsEvolution() && Draft.Socket1.Evolution.Item ? FText::FromString(Draft.Socket1.Evolution.Item->ItemName) : LOCTEXT("SlotPick", "pick one");
	case ELoadoutV2Slot::Socket1:
		return AttachmentText(Draft.Socket1);
	case ELoadoutV2Slot::Socket2:
	default:
		return AttachmentText(Draft.Socket2);
	}
}

namespace LoadoutV2DraftSocket
{
	FText FindDraftRow(const FCombatLoadout &Active, ECharacterClass Class, const FLoadoutV2Draft &Draft, const FLoadoutV2Entry *Replacing, FCombatLoadout &OutPreview,
					   FLoadoutScreenRow &OutRow)
	{
		const bool bAdapter = Draft.Kind == ELoadoutV2DraftKind::Adapter;
		const FGuid PieceID = bAdapter ? Draft.Adapter.PersistentID : Draft.Kind == ELoadoutV2DraftKind::Weapon ? Draft.MainHand.PersistentID : FGuid();
		if (!PieceID.IsValid())
		{
			return LOCTEXT("SocketPickPieceFirst", "Pick the piece first.");
		}
		OutPreview = Active;
		FText Refusal;
		if (Replacing ? !WoRLoadoutV2::ReplaceEntry(OutPreview, Class, *Replacing, Draft, Refusal) : !WoRLoadoutV2::ApplyDraft(OutPreview, Class, Draft, Refusal))
		{
			return Refusal;
		}
		const ELoadoutScreenRowKind Kind = bAdapter ? ELoadoutScreenRowKind::Adapter : ELoadoutScreenRowKind::Weapon;
		const FLoadoutScreenPage Preview = WoRLoadoutScreen::BuildGearPage(OutPreview, Class);
		const FLoadoutScreenRow *Found = Preview.Rows.FindByPredicate([Kind, &PieceID](const FLoadoutScreenRow &Row) { return Row.Kind == Kind && Row.GearID == PieceID; });
		if (!Found)
		{
			return LOCTEXT("SocketPickPieceFirst", "Pick the piece first.");
		}
		OutRow = *Found;
		return FText::GetEmpty();
	}

	// Q-476c
	void RereadPiece(const UInventoryComponent &Inventory, FLoadoutV2Draft &Draft)
	{
		if (Draft.Kind == ELoadoutV2DraftKind::Adapter)
		{
			if (const FRingInventoryEntry *Owned = Inventory.FindOwnedRing(Draft.Adapter.PersistentID))
			{
				Draft.Adapter = *Owned;
				Draft.Socket1 = Owned->AttachedItem;
				Draft.Socket2 = Owned->StoneSocket;
			}
		}
		else if (Draft.Kind == ELoadoutV2DraftKind::Weapon)
		{
			if (const FWeaponInventoryEntry *Owned = Inventory.FindOwnedWeapon(Draft.MainHand.PersistentID))
			{
				Draft.MainHand = *Owned;
				Draft.Socket1 = Owned->AttachedItem;
				Draft.Socket2 = Owned->StoneSocket;
			}
		}
	}
}

bool ULoadoutV2ScreenWidget::FindScreenRow(FLoadoutScreenRow &OutRow) const
{
	if (!bEditing || IsReplacingKind() || !Members.IsValidIndex(MemberIndex))
	{
		return false;
	}
	const FLoadoutScreenPage GearPage = WoRLoadoutScreen::BuildGearPage(GetWorld(), Members[MemberIndex]);
	const ELoadoutScreenRowKind Kind = EditEntry.Kind == ELoadoutV2EntryKind::Adapter ? ELoadoutScreenRowKind::Adapter : ELoadoutScreenRowKind::Weapon;
	const ELoadoutScreenPlace Place = EditEntry.Place == ELoadoutV2Place::Secondary	 ? ELoadoutScreenPlace::Secondary
									  : EditEntry.Place == ELoadoutV2Place::Adapter ? ELoadoutScreenPlace::Adapter
																					 : ELoadoutScreenPlace::Primary;
	const FLoadoutScreenRow *Found = GearPage.Rows.FindByPredicate([this, Kind, Place](const FLoadoutScreenRow &Row)
																	{ return Row.Kind == Kind && Row.Place == Place && (Place != ELoadoutScreenPlace::Adapter || Row.AdapterIndex == EditEntry.AdapterIndex); });
	if (!Found)
	{
		return false;
	}
	OutRow = *Found;
	return true;
}

void ULoadoutV2ScreenWidget::BuildItems()
{
	using namespace LoadoutV2ScreenStyle;
	const bool bHadPick = Items.IsValidIndex(PickedSocket);
	const FLoadoutScreenChoice PickedBefore = bHadPick ? Items[PickedSocket].Socket : FLoadoutScreenChoice();
	ON_SCOPE_EXIT
	{
		PickedSocket = bHadPick ? Items.IndexOfByPredicate([&PickedBefore](const FLoadoutV2WindowItem &Item)
														  { return !Item.bEquipped && Item.Socket.Crystal == PickedBefore.Crystal && Item.Socket.EvolutionID == PickedBefore.EvolutionID; })
								: INDEX_NONE;
	};
	ON_SCOPE_EXIT
	{
		// D-248
		if (Slots.IsValidIndex(SlotIndex) && HasSlotGrid(Slots[SlotIndex]))
		{
			ApplyGridFilter();
		}
	};
	Items.Reset();
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!Slots.IsValidIndex(SlotIndex) || !FindActive(Loadout, Inventory, Active))
	{
		return;
	}
	const ECharacterClass Class = Members[MemberIndex].Class;
	const FLoadoutV2Draft Current = bEditing ? WoRLoadoutV2::DraftFromEntry(*Active, EditEntry) : FLoadoutV2Draft();
	const auto Check = [this, Active, Class, Loadout](const FLoadoutV2Draft &Changed)
	{
		int32 Cells = 0;
		const FText Refusal = bEditing ? WoRLoadoutV2::CheckEntryEdit(*Active, Class, EditEntry, Changed, Cells) : WoRLoadoutV2::CheckDraft(*Active, Class, Changed, Cells);
		return TPair<FText, int32>(Refusal.IsEmpty() ? CheckPickRules(*Loadout, *Active, Changed) : Refusal, Cells);
	};
	const auto CellsLine = [this](int32 Cells)
	{ return FText::Format(LOCTEXT("ItemCellsAfter", "Cells after: {0} of {1}"), FText::AsNumber(Cells), FText::AsNumber(Page.CellsBudget)); };
	const auto IsElsewhere = [Active, &Current](const FGuid &ID)
	{
		if (!ID.IsValid() || ID == Current.MainHand.PersistentID || ID == Current.OffHand.PersistentID || ID == Current.Adapter.PersistentID)
		{
			return false;
		}
		FCombatLoadout Probe = *Active;
		return UInventoryComponent::StripFromLoadout(Probe, ID);
	};

	switch (Slots[SlotIndex])
	{
	case ELoadoutV2Slot::MainHand:
	case ELoadoutV2Slot::OffHand:
	{
		const bool bMain = Slots[SlotIndex] == ELoadoutV2Slot::MainHand;
		const FWeaponInventoryEntry &InSlot = bMain ? Current.MainHand : Current.OffHand;
		if (InSlot.IsValid())
		{
			FLoadoutV2WindowItem &Equipped = Items.AddDefaulted_GetRef();
			Equipped.bEquipped = true;
			Equipped.bWorn = true;
			Equipped.Weapon = InSlot;
			Equipped.Name = WeaponName(InSlot);
			Equipped.Line = bMain && Current.OffHand.IsValid() ? WoRGameNames::GetHeldWeaponTypeName(InSlot.Weapon, Current.OffHand.Weapon) : FText::GetEmpty();
		}
		const TArray<FLoadoutV2OffHandChoice> OffHands = bMain ? TArray<FLoadoutV2OffHandChoice>() : WoRLoadoutV2::BuildOffHandChoices(Draft.MainHand, Inventory->Weapons, Class);
		const int32 FirstPiece = Items.Num();
		ON_SCOPE_EXIT { StackPieceLines(Items, FirstPiece); };  // D-230
		// Q-655
		const UPoolSubsystem *Pool = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPoolSubsystem>() : nullptr;
		const auto FindOwned = [Inventory](const FGuid &ID) { return Inventory->Weapons.FindByPredicate([&ID](const FWeaponInventoryEntry &Each) { return Each.PersistentID == ID; }); };
		for (const FWeaponInventoryEntry &Owned : Inventory->Weapons)
		{
			const FWeaponInventoryEntry *SetOffHand = Pool && Pool->IsSetMainHand(Owned.PersistentID) ? FindOwned(Pool->GetSetPartner(Owned.PersistentID)) : nullptr;
			if (!bMain || !SetOffHand || !Owned.Weapon || IsElsewhere(Owned.PersistentID) || IsElsewhere(SetOffHand->PersistentID))
			{
				continue;
			}
			FLoadoutV2WindowItem &Item = Items.AddDefaulted_GetRef();
			Item.Weapon = Owned;
			Item.SetOffHand = *SetOffHand;
			Item.Name = FText::Format(LOCTEXT("SetTileName", "{0} + {1}"), WeaponName(Owned), WeaponName(*SetOffHand));
			FLoadoutV2Draft Changed = Draft;
			WoRLoadoutV2::SetMainHand(Changed, Owned);
			Changed.OffHand = *SetOffHand;
			const TPair<FText, int32> Result = Check(Changed);
			Item.Line = CellsLine(Result.Value);
			Item.Refusal = Result.Key;
		}
		for (const FWeaponInventoryEntry &Owned : Inventory->Weapons)
		{
			if (!Owned.Weapon || (InSlot.IsValid() && Owned.PersistentID == InSlot.PersistentID) || Owned.PersistentID == (bMain ? Draft.OffHand : Draft.MainHand).PersistentID)
			{
				continue;
			}
			if (const FGuid Partner = Pool ? Pool->GetSetPartner(Owned.PersistentID) : FGuid();
				Partner.IsValid() && FindOwned(Partner) && !IsElsewhere(Owned.PersistentID) && !IsElsewhere(Partner))
			{
				continue;
			}
			FLoadoutV2WindowItem &Item = Items.AddDefaulted_GetRef();
			Item.Weapon = Owned;
			Item.Name = WeaponName(Owned);
			FLoadoutV2Draft Changed = Draft;
			bool bOffHandComesOff = false;
			if (bMain)
			{
				bOffHandComesOff = WoRLoadoutV2::SetMainHand(Changed, Owned);
			}
			else
			{
				Changed.OffHand = Owned;
			}
			const TPair<FText, int32> Result = Check(Changed);
			Item.Line = bOffHandComesOff ? FText::Format(LOCTEXT("WeaponItemLineOffHand", "{0} · the off hand comes off"), CellsLine(Result.Value)) : CellsLine(Result.Value);
			const FLoadoutV2OffHandChoice *Pair = OffHands.FindByPredicate([&Owned](const FLoadoutV2OffHandChoice &Each) { return Each.Weapon.PersistentID == Owned.PersistentID; });
			Item.bWorn = IsElsewhere(Owned.PersistentID);  // D-248
			Item.Refusal = Item.bWorn ? LOCTEXT("RefuseInOtherEntry", "In another entry.")
						   : Pair && !Pair->Refusal.IsEmpty() ? Pair->Refusal
															  : Result.Key;
		}
		return;
	}
	case ELoadoutV2Slot::Adapter:
	{
		if (Current.Adapter.IsValid())
		{
			FLoadoutV2WindowItem &Equipped = Items.AddDefaulted_GetRef();
			Equipped.bEquipped = true;
			Equipped.Adapter = Current.Adapter;
			Equipped.Name = WoRGameNames::GetAdapterName(Current.Adapter.Ring, Current.Socket1);
		}
		const int32 FirstPiece = Items.Num();
		ON_SCOPE_EXIT { StackPieceLines(Items, FirstPiece); };  // D-230
		if (!bEditing)
		{
			for (const FLoadoutV2PieceChoice &Choice : WoRLoadoutV2::BuildAdapterChoices(*Active, Class, Inventory->Rings))
			{
				FLoadoutV2WindowItem &Item = Items.AddDefaulted_GetRef();
				Item.Adapter = Choice.Adapter;
				Item.Name = Choice.Name;
				Item.Line = FText::Format(LOCTEXT("PieceItemLine", "{0} · {1}"), Choice.Line, CellsLine(Choice.CellsAfter));
				FLoadoutV2Draft Changed = Draft;
				Changed.Adapter = Choice.Adapter;
				Changed.Socket1 = Choice.Adapter.AttachedItem;
				Changed.Socket2 = Choice.Adapter.StoneSocket;
				Item.Refusal = Choice.Refusal.IsEmpty() ? CheckPickRules(*Loadout, *Active, Changed) : Choice.Refusal;
			}
			return;
		}
		for (const FRingInventoryEntry &Owned : Inventory->Rings)
		{
			if (!Owned.Ring || Owned.PersistentID == Current.Adapter.PersistentID)
			{
				continue;
			}
			FLoadoutV2WindowItem &Item = Items.AddDefaulted_GetRef();
			Item.Adapter = Owned;
			Item.Name = WoRGameNames::GetAdapterName(Owned.Ring, Owned.AttachedItem);
			FLoadoutV2Draft Changed = Draft;
			Changed.Adapter = Owned;
			Changed.Socket1 = Owned.AttachedItem;
			Changed.Socket2 = Owned.StoneSocket;
			const TPair<FText, int32> Result = Check(Changed);
			Item.Line = FText::Format(LOCTEXT("PieceItemLine", "{0} · {1}"), WoRGameNames::GetAdapterFormName(Owned.Ring->Form), CellsLine(Result.Value));
			Item.Refusal = IsElsewhere(Owned.PersistentID) ? LOCTEXT("RefuseInOtherEntry", "In another entry.") : Result.Key;
		}
		return;
	}
	case ELoadoutV2Slot::Evolution:
	{
		const UEvolutionInventoryComponent *Evolutions = Inventory->GetOwner() ? Inventory->GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
		if (!Evolutions)
		{
			return;
		}
		TSet<FGuid> InUse;
		for (const FEvolutionInventoryEntry &Owned : Evolutions->Entries)
		{
			if (Inventory->IsEvolutionInUse(Owned.InstanceID))
			{
				InUse.Add(Owned.InstanceID);
			}
		}
		// Q-640
		FLoadoutV2Entry Swapped = EditEntry;
		const bool bSwaps = (bEditing && EditEntry.Kind == ELoadoutV2EntryKind::Evolution) || FindWornEvolutionEntry(*Active, Swapped) || bEditing;
		const FGuid WornID = bSwaps ? WoRLoadoutV2::DraftFromEntry(*Active, Swapped).EvolutionInstance : FGuid();
		for (const FLoadoutV2PieceChoice &Choice : WoRLoadoutV2::BuildEvolutionChoices(*Active, Class, Evolutions->Entries, InUse))
		{
			FLoadoutV2WindowItem &Item = Items.AddDefaulted_GetRef();
			Item.Evolution = Choice.Evolution;
			Item.Name = Choice.Name;
			Item.Line = FText::Format(LOCTEXT("EvolutionTileCells", "{0} · {1} of {2} used"), Choice.Line, FText::AsNumber(Page.CellsUsed), FText::AsNumber(Page.CellsBudget));
			Item.bEquipped = bSwaps && Choice.Evolution.InstanceID == WornID;
			Item.bWorn = InUse.Contains(Choice.Evolution.InstanceID);
			if (Item.bEquipped)
			{
				continue;
			}
			if (bSwaps && Choice.Refusal.IsEmpty() == false && !InUse.Contains(Choice.Evolution.InstanceID))
			{
				FLoadoutV2Draft Changed = Draft;
				Changed.Socket1 = WoRLoadoutV2::MakeEvolutionAttachment(Choice.Evolution);
				Changed.EvolutionInstance = Choice.Evolution.InstanceID;
				int32 Cells = 0;
				Item.Refusal = WoRLoadoutV2::CheckEntryEdit(*Active, Class, Swapped, Changed, Cells);
				continue;
			}
			Item.Refusal = Choice.Refusal;
		}
		Items.StableSort([](const FLoadoutV2WindowItem &A, const FLoadoutV2WindowItem &B) { return A.bEquipped && !B.bEquipped; });
		return;
	}
	case ELoadoutV2Slot::Socket1:
	case ELoadoutV2Slot::Socket2:
	default:
	{
		const int32 Socket = Slots[SlotIndex] == ELoadoutV2Slot::Socket1 ? LoadoutScreenSockets::CRYSTAL : LoadoutScreenSockets::STONE;
		FLoadoutScreenRow Row;
		FCombatLoadout Preview;
		const bool bNewEntry = !FindScreenRow(Row);
		const FText NotYet = bNewEntry ? LoadoutV2DraftSocket::FindDraftRow(*Active, Class, Draft, bEditing ? &EditEntry : nullptr, Preview, Row) : FText::GetEmpty();
		if (!NotYet.IsEmpty())
		{
			// Q-640
			Message = Message.IsEmpty() ? NotYet : Message;
			return;
		}
		if (Row.Sockets.IsValidIndex(Socket) && !Row.Sockets[Socket].bEmpty)
		{
			FLoadoutV2WindowItem &Equipped = Items.AddDefaulted_GetRef();
			Equipped.bEquipped = true;
			Equipped.Name = Row.Sockets[Socket].Name;
			Equipped.Line = Row.Sockets[Socket].Label;
			const FLoadoutV2Draft &Piece = bNewEntry ? Draft : Current;
			Equipped.Socket.Attachment = Socket == LoadoutScreenSockets::CRYSTAL ? Piece.Socket1 : Piece.Socket2;
		}
		const bool bRestoreLine = WoRLoadoutScreen::IsRestoreOffered(Row, Socket);
		if (bRestoreLine)
		{
			FLoadoutV2WindowItem &Restore = Items.AddDefaulted_GetRef();
			Restore.bRestore = true;
			Restore.Name = LOCTEXT("RestoreLineName", "Restore");
			Restore.Line = WoRLoadoutScreen::DescribeRestore(GetWorld(), Members[MemberIndex], Row, Restore.Refusal);
			Restore.Line = Restore.Line.IsEmpty() ? Restore.Refusal : Restore.Line;
		}
		for (const FLoadoutScreenChoice &Choice : WoRLoadoutScreen::BuildSocketChoices(GetWorld(), Members[MemberIndex], Row, Socket, bNewEntry ? &Preview : nullptr))
		{
			FLoadoutV2WindowItem &Item = Items.AddDefaulted_GetRef();
			Item.Socket = Choice;
			Item.Name = Choice.Row.Name;
			Item.TierText = Choice.Row.Tier;
			Item.Line = FText::Format(LOCTEXT("SocketItemLine", "{0} · Cells after: {1} of {2}"), Choice.Row.KindLine, FText::AsNumber(Choice.NewSpent),
									  FText::AsNumber(Page.CellsBudget));
			Item.Refusal = Choice.Refusal;
		}
		if (Items.Num() == (bRestoreLine ? 2 : 1) && Items[0].bEquipped)
		{
			// CL-28b
			FFormatNamedArguments What;
			What.Add(TEXT("What"), Items[0].Line);
			Items[0].Line = bRemoveArmed ? Items[0].Line
										 : WoRKeyHints::Format(LOCTEXT("SocketFullLine", "{What} · {Confirm} Remove"), WoRKeyHints::IsGamepad(this), What);
		}
		return;
	}
	}
}

TArray<ELoadoutV2PieceOption> ULoadoutV2ScreenWidget::GetPieceOptions() const
{
	using namespace LoadoutV2PieceOptions;
	TArray<ELoadoutV2PieceOption> Options;
	const int32 Line = PieceOptionsLine != INDEX_NONE ? PieceOptionsLine : Selected;
	if (Mode != ELoadoutV2Mode::WindowItems || IsOnGridKinds() || !Items.IsValidIndex(Line))
	{
		return Options;
	}
	const FLoadoutV2WindowItem &Item = Items[Line];
	if (Item.IsSlotted() || Item.bRestore || (!Item.Weapon.IsValid() && !Item.Adapter.IsValid()))
	{
		return Options;
	}
	Options.Add(ELoadoutV2PieceOption::Swap);
	if (Item.IsSet())
	{
		Options.Add(ELoadoutV2PieceOption::BreakDown);
	}
	else if (Item.Adapter.IsValid() ? HasStrippable(Item.Adapter) : HasStrippable(Item.Weapon))
	{
		Options.Add(ELoadoutV2PieceOption::StripSockets);
	}
	return Options;
}

void ULoadoutV2ScreenWidget::OpenPieceOptions()
{
	PieceOptionsLine = Selected;
	if (GetPieceOptions().IsEmpty())
	{
		PieceOptionsLine = INDEX_NONE;
		return;
	}
	PieceOption = 0;
	bPieceOptionAsked = false;
	SwapArmedLine = INDEX_NONE;
	Message = FText::GetEmpty();
	RefreshView();
}

void ULoadoutV2ScreenWidget::ClosePieceOptions()
{
	PieceOptionsLine = INDEX_NONE;
	bPieceOptionAsked = false;
	RefreshView();
}

void ULoadoutV2ScreenWidget::TurnPieceOption(int32 Delta)
{
	PieceOption = FMath::Clamp(PieceOption + Delta, 0, FMath::Max(0, GetPieceOptions().Num() - 1));
	bPieceOptionAsked = false;
	RefreshView();
}

FText ULoadoutV2ScreenWidget::GetPieceOptionsLine() const
{
	const bool bGamepad = WoRKeyHints::IsGamepad(this);
	FFormatNamedArguments Arguments;
	const TArray<ELoadoutV2PieceOption> Options = GetPieceOptions();
	TArray<FText> Names;
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		const FText Name = LoadoutV2PieceOptions::GetName(Options[Index]);
		Names.Add(Index == PieceOption ? FText::Format(LOCTEXT("PieceOptionLit", "[{0}]"), Name) : Name);
	}
	Arguments.Add(TEXT("Options"), FText::Join(INVTEXT("   "), Names));
	return WoRKeyHints::Format(LOCTEXT("PieceOptionsLineText", "{Options}    {Confirm} Choose   {Back} Close"), bGamepad, Arguments);
}

void ULoadoutV2ScreenWidget::PickPieceOption()
{
	const TArray<ELoadoutV2PieceOption> Options = GetPieceOptions();
	if (!Options.IsValidIndex(PieceOption) || !Members.IsValidIndex(MemberIndex) || !Items.IsValidIndex(Selected))
	{
		ClosePieceOptions();
		return;
	}
	const ELoadoutV2PieceOption Option = Options[PieceOption];
	if (Option == ELoadoutV2PieceOption::Swap)
	{
		PieceOptionsLine = INDEX_NONE;
		PickItem();
		return;
	}
	if (!bPieceOptionAsked)
	{
		bPieceOptionAsked = true;  // D-231
		RefreshView();
		return;
	}
	const FLoadoutV2WindowItem &Item = Items[Selected];
	const FGuid GearID = Item.Adapter.IsValid() ? Item.Adapter.PersistentID : Item.Weapon.PersistentID;
	const bool bBreakDown = Option == ELoadoutV2PieceOption::BreakDown;
	FText Note;
	const FText Refusal = bBreakDown ? WoRLoadoutScreen::BreakDownSet(GetWorld(), Members[MemberIndex], GearID, Note)
									 : WoRLoadoutScreen::StripSockets(GetWorld(), Members[MemberIndex], GearID, Note);
	PieceOptionsLine = INDEX_NONE;
	bPieceOptionAsked = false;
	Message = !Refusal.IsEmpty() ? Refusal
			  : !Note.IsEmpty()	 ? Note
			  : bBreakDown		 ? LOCTEXT("PieceBrokenDown", "Broken down: both pieces are back, their sockets empty.")
								 : LOCTEXT("PieceStripped", "Its sockets are emptied.");
	RefreshData();
}

void ULoadoutV2ScreenWidget::PickItem()
{
	if (!Items.IsValidIndex(Selected) || !Slots.IsValidIndex(SlotIndex))
	{
		return;
	}
	const FLoadoutV2WindowItem &Item = Items[Selected];
	if (!Item.Refusal.IsEmpty())
	{
		Message = Item.Refusal;
		RefreshView();
		return;
	}
	if (SwapArmedLine != Selected)
	{
		// Q-648, D-231
		const FText Swap = GetSocketSwapWarning(Item);
		const FText Bond = GetBondAsk(Item);  // D-285
		if (!Swap.IsEmpty() || !Bond.IsEmpty())
		{
			SwapArmedLine = Selected;
			Message = FText::GetEmpty();
			RefreshView();
			return;
		}
	}
	SwapArmedLine = INDEX_NONE;
	Message = FText::GetEmpty();
	if (!PutPieceInDraft(Slots[SlotIndex], Item))
	{
		// CL-28b
		PickedSocket = Selected;
		ConfirmWindow();
		if (Mode == ELoadoutV2Mode::WindowItems)
		{
			PickedSocket = INDEX_NONE;
			RefreshView();
			return;
		}
		SetHovered(INDEX_NONE, INDEX_NONE, INDEX_NONE);
		HoveredGridTab = INDEX_NONE;
		bComparing = false;
		RefreshView();
		return;
	}
	SetHovered(INDEX_NONE, INDEX_NONE, INDEX_NONE);  // D-248
	HoveredGridTab = INDEX_NONE;
	bComparing = false;
	CommitPick();
}

void ULoadoutV2ScreenWidget::CommitPick()
{
	const FText PickNote = Message;
	Message = FText::GetEmpty();
	bPushOutNote = false;
	const FLoadoutV2WindowItem Picked = Items.IsValidIndex(Selected) ? Items[Selected] : FLoadoutV2WindowItem();
	const FGuid PickedEvolution = Draft.Kind == ELoadoutV2DraftKind::Evolution ? Draft.EvolutionInstance : FGuid();
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	FLoadoutV2Entry Worn;
	const bool bWasEditing = bEditing;
	const FLoadoutV2Entry WasEditing = EditEntry;
	const bool bRetarget = PickedEvolution.IsValid() && !(bEditing && EditEntry.Kind == ELoadoutV2EntryKind::Evolution) && FindActive(Loadout, Inventory, Active) &&
						   FindWornEvolutionEntry(*Active, Worn);
	if (bRetarget)
	{
		// Q-640
		bEditing = true;
		EditEntry = Worn;
	}
	Mode = ELoadoutV2Mode::WindowSlots;
	Selected = FMath::Min(SlotIndex + 1, Slots.Num() - 1);
	ConfirmWindow();
	if (Mode != ELoadoutV2Mode::WindowSlots)
	{
		return;
	}
	if (bRetarget && !Inventory->IsEvolutionInUse(PickedEvolution))
	{
		bEditing = bWasEditing;
		EditEntry = WasEditing;
	}
	ResetDraftToLoadout();
	if (!Message.IsEmpty() && !bPushOutNote)
	{
		// Q-640b
		const FText Reason = Message;
		OpenSlot(SlotIndex);
		const int32 Again = Items.IndexOfByPredicate([&Picked](const FLoadoutV2WindowItem &Item)
													 { return (Picked.Weapon.PersistentID.IsValid() && Item.Weapon.PersistentID == Picked.Weapon.PersistentID) ||
															  (Picked.Adapter.PersistentID.IsValid() && Item.Adapter.PersistentID == Picked.Adapter.PersistentID) ||
															  (Picked.Evolution.InstanceID.IsValid() && Item.Evolution.InstanceID == Picked.Evolution.InstanceID); });
		Selected = Again == INDEX_NONE ? 0 : Again;
		Message = Reason;
		RefreshView();
		return;
	}
	if (Message.IsEmpty() && !PickNote.IsEmpty())
	{
		Message = PickNote;
	}
	if (PickedEvolution.IsValid() && Slots.Num() == 1 && Slots[0] == ELoadoutV2Slot::Evolution)
	{
		// Q-640
		const FText Note = Message;
		OpenSlot(0);
		Selected = FMath::Max(0, Items.IndexOfByPredicate([&PickedEvolution](const FLoadoutV2WindowItem &Item) { return Item.Evolution.InstanceID == PickedEvolution; }));
		Message = Note.IsEmpty() ? Message : Note;
	}
	RefreshView();
}

FText ULoadoutV2ScreenWidget::CheckPickRules(const ULoadoutComponent &Loadout, const FCombatLoadout &Active, const FLoadoutV2Draft &Changed) const
{
	FCombatLoadout After = Active;
	FText Refusal;
	const ECharacterClass Class = Members[MemberIndex].Class;
	if (!(bEditing ? WoRLoadoutV2::ReplaceEntry(After, Class, EditEntry, Changed, Refusal) : WoRLoadoutV2::ApplyDraft(After, Class, Changed, Refusal)))
	{
		return Refusal;
	}
	return Loadout.FindNewFinding(Active, After);
}

bool ULoadoutV2ScreenWidget::FindWornEvolutionEntry(const FCombatLoadout &Active, FLoadoutV2Entry &OutEntry) const
{
	if (!Members.IsValidIndex(MemberIndex))
	{
		return false;
	}
	const FLoadoutV2WeaponsPage Now = WoRLoadoutV2::BuildWeaponsPage(Active, Members[MemberIndex].Class);
	const FLoadoutV2Entry *Found = Now.Entries.FindByPredicate([](const FLoadoutV2Entry &Entry) { return Entry.Kind == ELoadoutV2EntryKind::Evolution; });
	if (Found)
	{
		OutEntry = *Found;
	}
	return Found != nullptr;
}

void ULoadoutV2ScreenWidget::ResetDraftToLoadout()
{
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (bEditing && !IsReplacingKind() && FindActive(Loadout, Inventory, Active))
	{
		Draft = WoRLoadoutV2::DraftFromEntry(*Active, EditEntry);
		return;
	}
	const ELoadoutV2DraftKind Kind = Draft.Kind;
	Draft = FLoadoutV2Draft();
	Draft.Kind = Kind;
}

void ULoadoutV2ScreenWidget::StayOnAppliedEntry(const FLoadoutV2Draft &Applied)
{
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!FindActive(Loadout, Inventory, Active))
	{
		CloseWindow();
		return;
	}
	const auto SamePiece = [&Applied](const FLoadoutV2Draft &Each)
	{
		if (Each.Kind != Applied.Kind)
		{
			return false;
		}
		switch (Applied.Kind)
		{
		case ELoadoutV2DraftKind::Weapon:
			return Each.MainHand.PersistentID == Applied.MainHand.PersistentID;
		case ELoadoutV2DraftKind::Adapter:
			return Each.Adapter.PersistentID == Applied.Adapter.PersistentID;
		case ELoadoutV2DraftKind::Evolution:
		default:
			return Each.EvolutionInstance == Applied.EvolutionInstance;
		}
	};
	const FLoadoutV2WeaponsPage Now = WoRLoadoutV2::BuildWeaponsPage(*Active, Members[MemberIndex].Class);
	const FLoadoutV2Entry *Found = Now.Entries.FindByPredicate([Active, &SamePiece](const FLoadoutV2Entry &Entry) { return SamePiece(WoRLoadoutV2::DraftFromEntry(*Active, Entry)); });
	if (!Found)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV2] the applied entry wasn't found in the loadout: the window closes"));
		CloseWindow();
		return;
	}
	bEditing = true;
	EditEntry = *Found;
	Draft = WoRLoadoutV2::DraftFromEntry(*Active, *Found);
	KindDrafts.Reset();
	Slots = LoadoutV2ScreenStyle::GetDraftSlots(Draft);
	Mode = ELoadoutV2Mode::WindowSlots;
	Selected = FMath::Clamp(SlotIndex + 1, 0, FMath::Max(0, Slots.Num() - 1));
	Items.Reset();
	PickedSocket = INDEX_NONE;
	RefreshData();
}

namespace LoadoutV2PutPiece
{
	bool PutPiece(FLoadoutV2Draft &Into, ELoadoutV2Slot GearSlot, const FLoadoutV2WindowItem &Item, bool &bOutOffHandOff)
	{
		bOutOffHandOff = false;
		switch (GearSlot)
		{
		case ELoadoutV2Slot::MainHand:
			bOutOffHandOff = WoRLoadoutV2::SetMainHand(Into, Item.Weapon);
			if (Item.IsSet())
			{
				Into.OffHand = Item.SetOffHand;  // D-210
				bOutOffHandOff = false;
			}
			return true;
		case ELoadoutV2Slot::OffHand:
			Into.OffHand = Item.Weapon;
			return true;
		case ELoadoutV2Slot::Adapter:
			Into.Adapter = Item.Adapter;
			Into.Socket1 = Item.Adapter.AttachedItem;
			Into.Socket2 = Item.Adapter.StoneSocket;
			return true;
		case ELoadoutV2Slot::Evolution:
			Into.Socket1 = WoRLoadoutV2::MakeEvolutionAttachment(Item.Evolution);
			Into.EvolutionInstance = Item.Evolution.InstanceID;
			return true;
		case ELoadoutV2Slot::Socket1:
		case ELoadoutV2Slot::Socket2:
		default:
			return false;
		}
	}
}

bool ULoadoutV2ScreenWidget::PutPieceInDraft(ELoadoutV2Slot GearSlot, const FLoadoutV2WindowItem &Item)
{
	const FText OffHandName = LoadoutV2ScreenStyle::WeaponName(Draft.OffHand);
	bool bOffHandOff = false;
	const bool bPiece = LoadoutV2PutPiece::PutPiece(Draft, GearSlot, Item, bOffHandOff);
	if (bOffHandOff)
	{
		Message = FText::Format(LOCTEXT("OffHandCameOff", "{0} came off the off hand: it doesn't pair with {1}."), OffHandName, LoadoutV2ScreenStyle::WeaponName(Item.Weapon));
	}
	return bPiece;
}

TArray<FCharacterSheetChange> ULoadoutV2ScreenWidget::GetLitStatChanges() const
{
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!Members.IsValidIndex(MemberIndex) || !FindActive(Loadout, Inventory, Active) || !Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
	{
		return {};
	}
	AActor *Owner = Inventory->GetOwner();
	const UCharacterDataComponent *Character = Owner ? Owner->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!Character)
	{
		return {};
	}
	if (const FLoadoutV2ListRow *Row = GetListRow(GetBoxLine()); Row && Row->Kind == ELoadoutV2ListRowKind::Innate)
	{
		return Character->CharacterData ? WoRCharacterSheet::BuildInnateChanges(*Character->CharacterData) : TArray<FCharacterSheetChange>();
	}
	if (!IsGridOpen() || IsOnGridKinds() || !Items.IsValidIndex(Selected) || !Slots.IsValidIndex(SlotIndex) || Items[Selected].bEquipped || Items[Selected].bRestore)
	{
		return {};
	}
	FCombatLoadout After;
	if (!BuildLoadoutWithPick(Items[Selected], *Active, After))
	{
		return {};
	}
	int32 ScopeLines = 0;
	const TArray<FCharacterSheetPillar> BeforePillars = WoRCharacterSheet::BuildPillars(*Character);
	const TArray<FCharacterSheetResistance> BeforeLines = WoRCharacterSheet::BuildResistances(Owner, ScopeLines);
	// shortcut: the stats read the active loadout live, so the changed one sits in its place for the read and goes back at once, with no broadcast.
	FCombatLoadout &Live = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
	Swap(Live, After);
	const TArray<FCharacterSheetPillar> AfterPillars = WoRCharacterSheet::BuildPillars(*Character);
	const TArray<FCharacterSheetResistance> AfterLines = WoRCharacterSheet::BuildResistances(Owner, ScopeLines);
	Swap(Live, After);
	return WoRCharacterSheet::CompareSheets(BeforePillars, AfterPillars, BeforeLines, AfterLines);
}

// D-230

void ULoadoutV2ScreenWidget::RefreshInventory(const UInventoryComponent &Inventory, const FCombatLoadout &Active)
{
	const UEvolutionInventoryComponent *EvolutionInventory = Inventory.GetOwner() ? Inventory.GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
	const TArray<FEvolutionInventoryEntry> NoEvolutions;
	const TArray<FEvolutionInventoryEntry> &Evolutions = EvolutionInventory ? EvolutionInventory->Entries : NoEvolutions;
	TSet<FGuid> InUse{Active.PrimaryEvolutionInstance};
	const auto AddSocketed = [&InUse](const FRuntimeAttachedItem &Socket)
	{
		if (Socket.IsEvolution())
		{
			InUse.Add(Socket.Evolution.InstanceID);
		}
	};
	for (const FWeaponInventoryEntry &Owned : Inventory.Weapons)
	{
		AddSocketed(Owned.AttachedItem);
	}
	for (const FRingInventoryEntry &Owned : Inventory.Rings)
	{
		AddSocketed(Owned.AttachedItem);
	}
	const UGameInstance *GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
	const TMap<FCrystalId, int32> NoPouch;
	const TMap<FCrystalId, int32> &Pouch = Pool ? Pool->GetCarriedItems(WoRGive::GetPouchKey(GetWorld(), Members[MemberIndex].Key)) : NoPouch;
	InventoryPage = WoRLoadoutV2::BuildInventoryPage(Active, Inventory.Weapons, Inventory.Rings, Evolutions, InUse, Pouch);
}

void ULoadoutV2ScreenWidget::WearFromInventory()
{
	const FLoadoutV2InventoryRow *Row = GetInventoryRow(Selected);
	if (!Row || !Row->IsPiece())
	{
		return;
	}
	if (Row->Kind == ELoadoutV2InventoryRowKind::Crystal)
	{
		Message = LOCTEXT("InventoryCrystal", "A crystal goes in a socket: open a piece's socket to put it in.");
		RefreshView();
		return;
	}
	const ELoadoutV2DraftKind Kind = Row->Kind == ELoadoutV2InventoryRowKind::Weapon	? ELoadoutV2DraftKind::Weapon
								   : Row->Kind == ELoadoutV2InventoryRowKind::Adapter ? ELoadoutV2DraftKind::Adapter
																					  : ELoadoutV2DraftKind::Evolution;
	FLoadoutV2WindowItem Piece;
	Piece.Weapon = Row->Weapon;
	Piece.Adapter = Row->Adapter;
	Piece.Evolution = Row->Evolution;
	const FText PieceName = Row->Name;
	const bool bOpened = PrepareWindow(nullptr);
	const FLoadoutV2KindChoice *Choice = Kinds.FindByPredicate([Kind](const FLoadoutV2KindChoice &Each) { return Each.Kind == Kind; });
	if (!bOpened || !Choice || !Choice->Refusal.IsEmpty())
	{
		const FText Refusal = Choice ? Choice->Refusal : LOCTEXT("InventoryNoPlace", "There's no place for it.");
		CloseWindow();
		Message = Refusal;
		RefreshView();
		return;
	}
	StartDraft(Kind);
	if (Slots.IsValidIndex(0) && PutPieceInDraft(Slots[0], Piece))
	{
		UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: Inventory tab, %s picked in Add equipment"), *Members[MemberIndex].Name.ToString(), *PieceName.ToString());
		CommitPick();
		return;
	}
	Message = FText::Format(LOCTEXT("InventoryPickIt", "Pick {0} in the first slot."), PieceName);
	UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV2] Inventory tab: %s couldn't be put in the window's first slot"), *PieceName.ToString());
	RefreshView();
}

void ULoadoutV2ScreenWidget::RemoveEquipped()
{
	if (!Slots.IsValidIndex(SlotIndex) || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	const ELoadoutV2Slot GearSlot = Slots[SlotIndex];
	if (GearSlot == ELoadoutV2Slot::OffHand)
	{
		Draft.OffHand = FWeaponInventoryEntry();
		Items.Reset();
		CommitPick();
		return;
	}
	if (GearSlot == ELoadoutV2Slot::Socket1 || GearSlot == ELoadoutV2Slot::Socket2)
	{
		const int32 Socket = GearSlot == ELoadoutV2Slot::Socket1 ? LoadoutScreenSockets::CRYSTAL : LoadoutScreenSockets::STONE;
		ULoadoutComponent *Loadout = nullptr;
		UInventoryComponent *Inventory = nullptr;
		const FCombatLoadout *Active = nullptr;
		FLoadoutScreenRow Row;
		FCombatLoadout Preview;
		const bool bNewEntry = !FindScreenRow(Row);
		if (!FindActive(Loadout, Inventory, Active) ||
			(bNewEntry && !LoadoutV2DraftSocket::FindDraftRow(*Active, Members[MemberIndex].Class, Draft, bEditing ? &EditEntry : nullptr, Preview, Row).IsEmpty()))
		{
			return;
		}
		const bool bRestore = Items.IsValidIndex(Selected) && Items[Selected].bRestore;
		if (!bRestore && !bRemoveArmed)
		{
			// Q-440c
			FText Refusal;
			RemoveAskText = LoadoutV2ScreenStyle::SocketRemoveWarning(Row, Socket, Refusal);
			bRemoveArmed = !RemoveAskText.IsEmpty();
			Message = bRemoveArmed ? FText::GetEmpty() : Refusal;
			RefreshData();
			return;
		}
		bRemoveArmed = false;
		SwapArmedLine = INDEX_NONE;
		Message = bRestore ? WoRLoadoutScreen::RestoreSocket(GetWorld(), Members[MemberIndex], Row)
						   : WoRLoadoutScreen::TakeOffSocket(GetWorld(), Members[MemberIndex], Row, Socket);
		if (Message.IsEmpty())
		{
			UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: socket %d of %s %s"), *Members[MemberIndex].Name.ToString(), Socket + 1,
				   bNewEntry ? *Row.Name.ToString() : *EditEntry.Name.ToString(), bRestore ? TEXT("restored") : TEXT("emptied"));
			if (bNewEntry)
			{
				LoadoutV2DraftSocket::RereadPiece(*Inventory, Draft);
			}
			else
			{
				Draft = WoRLoadoutV2::DraftFromEntry(Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex], EditEntry);
			}
			Selected = bRestore ? 0 : Selected;
		}
		RefreshData();
		return;
	}
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!FindActive(Loadout, Inventory, Active))
	{
		return;
	}
	const ECharacterClass Class = Members[MemberIndex].Class;
	const FLoadoutV2Entry Entry = EditEntry;
	FText Refusal;
	FCombatLoadout Probe = *Active;
	if (!WoRLoadoutV2::RemoveEntry(Probe, Class, Entry, Refusal))
	{
		Message = Refusal;
		RefreshView();
		return;
	}
	bool bRemoved = false;
	if (!Loadout->TryChangeGear(Inventory->ActiveLoadoutIndex, [Class, &Entry, &bRemoved](FCombatLoadout &Changed)
								{
									FText Ignored;
									bRemoved = WoRLoadoutV2::RemoveEntry(Changed, Class, Entry, Ignored);
								},
								Refusal))
	{
		Message = Refusal;
		RefreshView();
		return;
	}
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: %s taken out (%s)"), *Members[MemberIndex].Name.ToString(), *Entry.Name.ToString(), bRemoved ? TEXT("done") : TEXT("nothing"));
	Message = FText::Format(LOCTEXT("EntryRemoved", "{0} came out."), Entry.Name);
	CloseWindow();
}

FText ULoadoutV2ScreenWidget::GetBondAsk(const FLoadoutV2WindowItem &Item) const
{
	const bool bSeat = Slots.IsValidIndex(SlotIndex) && Slots[SlotIndex] == ELoadoutV2Slot::Evolution;
	if (!bSeat || Item.bEquipped || !Item.Evolution.InstanceID.IsValid() || !Members.IsValidIndex(MemberIndex) ||
		WoRLoadoutScreen::FindBondedEvolution(GetWorld(), Members[MemberIndex]).IsValid())
	{
		return FText::GetEmpty();
	}
	const FText Evolution = Item.Evolution.Item ? FText::FromString(Item.Evolution.Item->ItemName) : Item.Name;
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	FCombatLoadout After;
	const FText Left = FindActive(Loadout, Inventory, Active) && BuildLoadoutWithPick(Item, *Active, After)
						   ? WoRLoadoutV2::GetLeftEntryNames(*Active, After, Members[MemberIndex].Class)
						   : FText::GetEmpty();
	return Left.IsEmpty() ? FText::Format(LOCTEXT("BondAsk", "Bond {0} to {1}? Only a Spiritualist can undo this."), Evolution, Members[MemberIndex].Name)
						  : FText::Format(LOCTEXT("BondAskPushOut", "Bond {0}? {1} goes back to the inventory. Only a Spiritualist can undo this."), Evolution, Left);
}

bool ULoadoutV2ScreenWidget::BuildLoadoutWithPick(const FLoadoutV2WindowItem &Item, const FCombatLoadout &Active, FCombatLoadout &OutAfter) const
{
	const ELoadoutV2Slot GearSlot = Slots[SlotIndex];
	FLoadoutV2Draft Changed = Draft;
	bool bOffHandOff = false;
	if (GearSlot == ELoadoutV2Slot::Socket1)
	{
		Changed.Socket1 = Item.Socket.Attachment;
	}
	else if (GearSlot == ELoadoutV2Slot::Socket2)
	{
		Changed.Socket2 = Item.Socket.Attachment;
	}
	else
	{
		LoadoutV2PutPiece::PutPiece(Changed, GearSlot, Item, bOffHandOff);
	}
	FLoadoutV2Entry Target = EditEntry;
	bool bReplace = bEditing;
	FLoadoutV2Entry Worn;
	if (GearSlot == ELoadoutV2Slot::Evolution && !(bEditing && EditEntry.Kind == ELoadoutV2EntryKind::Evolution) && FindWornEvolutionEntry(Active, Worn))
	{
		Target = Worn;
		bReplace = true;
	}
	OutAfter = Active;
	FText Refusal;
	const ECharacterClass Class = Members[MemberIndex].Class;
	return bReplace ? WoRLoadoutV2::ReplaceEntry(OutAfter, Class, Target, Changed, Refusal) : WoRLoadoutV2::ApplyDraft(OutAfter, Class, Changed, Refusal);
}

UWoRYesNoBox *ULoadoutV2ScreenWidget::GetOrMakeYesNoBox()
{
	if (!YesNoBox)
	{
		YesNoBox = CreateWidget<UWoRYesNoBox>(this, UWoRYesNoBox::StaticClass());
	}
	return YesNoBox;
}

void ULoadoutV2ScreenWidget::SyncYesNoBox()
{
	const bool bSwapAsked = Mode == ELoadoutV2Mode::WindowItems && Items.IsValidIndex(SwapArmedLine);
	const bool bPieceAsked = IsInventoryPieceAsked() || (bPieceOptionAsked && IsPieceOptionsOpen());
	const bool bRemoveAsked = Mode == ELoadoutV2Mode::WindowItems && bRemoveArmed && !RemoveAskText.IsEmpty();
	const bool bAsking = bSwapAsked || bPieceAsked || bRemoveAsked;
	if (!GetOrMakeYesNoBox() || bAsking == YesNoBox->IsOpen())
	{
		return;
	}
	if (!bAsking)
	{
		YesNoBox->Close();
		return;
	}
	FText Question = bRemoveAsked ? RemoveAskText : WoRLoadoutScreen::GetStripWarning();
	if (!bPieceAsked && !bRemoveAsked)
	{
		const FText Swap = GetSocketSwapWarning(Items[SwapArmedLine]);
		Question = Swap.IsEmpty() ? GetBondAsk(Items[SwapArmedLine]) : Swap;
	}
	if (Question.IsEmpty())
	{
		SwapArmedLine = INDEX_NONE;
		return;
	}
	YesNoBox->Ask(Question, [WeakThis = TWeakObjectPtr<ULoadoutV2ScreenWidget>(this)](bool bYes)
	{
		if (ULoadoutV2ScreenWidget *Screen = WeakThis.Get())
		{
			Screen->AnswerAsk(bYes);
		}
	});
}

void ULoadoutV2ScreenWidget::AnswerAsk(bool bYes)
{
	const bool bInventoryPiece = IsInventoryPieceAsked();
	const bool bPieceOption = bPieceOptionAsked && IsPieceOptionsOpen();
	const bool bRemove = bRemoveArmed;
	if (!bYes)
	{
		InvAskedGear.Invalidate();
		SwapArmedLine = INDEX_NONE;
		bRemoveArmed = false;
		Message = FText::GetEmpty();
		bPieceOption ? ClosePieceOptions() : bRemove ? RefreshData() : RefreshView();
		return;
	}
	if (bRemove)
	{
		RemoveEquipped();
	}
	else if (bInventoryPiece)
	{
		PressInventoryPieceOption();
	}
	else if (bPieceOption)
	{
		PickPieceOption();
	}
	else if (SwapArmedLine != INDEX_NONE)
	{
		Selected = SwapArmedLine;
		PickItem();
	}
}

FText ULoadoutV2ScreenWidget::GetSocketSwapWarning(const FLoadoutV2WindowItem &Item) const
{
	if (!IsSocketSlot() || Item.bEquipped || Item.bRestore || !Members.IsValidIndex(MemberIndex) || !Slots.IsValidIndex(SlotIndex))
	{
		return FText::GetEmpty();
	}
	const int32 Socket = Slots[SlotIndex] == ELoadoutV2Slot::Socket1 ? LoadoutScreenSockets::CRYSTAL : LoadoutScreenSockets::STONE;
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	FLoadoutScreenRow Row;
	FCombatLoadout Preview;
	const bool bNewEntry = !FindScreenRow(Row);
	if (!FindActive(Loadout, Inventory, Active) ||
		(bNewEntry && !LoadoutV2DraftSocket::FindDraftRow(*Active, Members[MemberIndex].Class, Draft, bEditing ? &EditEntry : nullptr, Preview, Row).IsEmpty()))
	{
		return FText::GetEmpty();
	}
	return WoRLoadoutScreen::GetSwapSocketWarning(Row, Socket, Item.Socket);
}

void ULoadoutV2ScreenWidget::ConfirmWindow()
{
	if (!Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	if (Mode == ELoadoutV2Mode::WindowItems && Items.IsValidIndex(PickedSocket) && Slots.IsValidIndex(SlotIndex))
	{
		const int32 Socket = Slots[SlotIndex] == ELoadoutV2Slot::Socket1 ? LoadoutScreenSockets::CRYSTAL : LoadoutScreenSockets::STONE;
		ULoadoutComponent *Loadout = nullptr;
		UInventoryComponent *Inventory = nullptr;
		const FCombatLoadout *Active = nullptr;
		FLoadoutScreenRow Row;
		FCombatLoadout Preview;
		const bool bNewEntry = !FindScreenRow(Row);
		if (!FindActive(Loadout, Inventory, Active) ||
			(bNewEntry && !LoadoutV2DraftSocket::FindDraftRow(*Active, Members[MemberIndex].Class, Draft, bEditing ? &EditEntry : nullptr, Preview, Row).IsEmpty()))
		{
			return;
		}
		Message = WoRLoadoutScreen::ApplySocketChoice(GetWorld(), Members[MemberIndex], Row, Socket, Items[PickedSocket].Socket);
		if (Message.IsEmpty())
		{
			UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: %s socketed into %s"), *Members[MemberIndex].Name.ToString(), *Items[PickedSocket].Name.ToString(),
				   bNewEntry ? *Row.Name.ToString() : *EditEntry.Name.ToString());
			Active = &Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
			if (bNewEntry)
			{
				LoadoutV2DraftSocket::RereadPiece(*Inventory, Draft);
			}
			else
			{
				Draft = WoRLoadoutV2::DraftFromEntry(*Active, EditEntry);
			}
			Mode = ELoadoutV2Mode::WindowSlots;
			Selected = SlotIndex;
			Items.Reset();
			PickedSocket = INDEX_NONE;
		}
		RefreshData();
		return;
	}
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!FindActive(Loadout, Inventory, Active))
	{
		return;
	}
	const ECharacterClass Class = Members[MemberIndex].Class;
	int32 CellsAfter = 0;
	const FText Refusal = bEditing ? WoRLoadoutV2::CheckEntryEdit(*Active, Class, EditEntry, Draft, CellsAfter) : WoRLoadoutV2::CheckDraft(*Active, Class, Draft, CellsAfter);
	if (!Refusal.IsEmpty())
	{
		Message = Refusal;
		RefreshView();
		return;
	}
	// Q-640
	ApplyWindowDraft();
}

void ULoadoutV2ScreenWidget::ApplyWindowDraft()
{
	ULoadoutComponent *Loadout = nullptr;
	UInventoryComponent *Inventory = nullptr;
	const FCombatLoadout *Active = nullptr;
	if (!FindActive(Loadout, Inventory, Active))
	{
		Message = LOCTEXT("MemberNotHere", "This character isn't here.");
		Mode = ELoadoutV2Mode::List;
		RefreshData();
		return;
	}
	const ECharacterClass Class = Members[MemberIndex].Class;
	const FLoadoutV2Draft Applied = Draft;
	const FLoadoutV2Entry Entry = EditEntry;
	const bool bEdit = bEditing;
	const FCombatLoadout Before = *Active;
	bool bApplied = false;
	FText ApplyRefusal;
	FText Refusal;
	const bool bDone = Loadout->TryChangeGear(Inventory->ActiveLoadoutIndex, [&Applied, &Entry, bEdit, Class, &bApplied, &ApplyRefusal](FCombatLoadout &Changed)
											  {
												  bApplied = bEdit ? WoRLoadoutV2::ReplaceEntry(Changed, Class, Entry, Applied, ApplyRefusal)
																   : WoRLoadoutV2::ApplyDraft(Changed, Class, Applied, ApplyRefusal);
											  },
											  Refusal);
	if (bDone && !bApplied)
	{
		Message = ApplyRefusal;
		Mode = ELoadoutV2Mode::WindowSlots;
		Selected = SlotIndex;
		ResetDraftToLoadout();
		RefreshData();
		return;
	}
	if (!bDone)
	{
		Message = Refusal;
		Mode = ELoadoutV2Mode::WindowSlots;
		Selected = SlotIndex;
		ResetDraftToLoadout();
		RefreshView();
		return;
	}
	const UObject *Piece = Applied.Socket1.Evolution.Item;
	if (Applied.Kind == ELoadoutV2DraftKind::Weapon)
	{
		Piece = Applied.MainHand.Weapon;
	}
	else if (Applied.Kind == ELoadoutV2DraftKind::Adapter)
	{
		Piece = Applied.Adapter.Ring;
	}
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s: entry %s (%s)"), *Members[MemberIndex].Name.ToString(), bEdit ? TEXT("changed") : TEXT("added"), *GetNameSafe(Piece));
	Message = FText::GetEmpty();
	// D-284, D-287
	const bool bPushesOut = Applied.Kind == ELoadoutV2DraftKind::Evolution || (Class == ECharacterClass::Caster && !bEdit);
	if (bPushesOut && FindActive(Loadout, Inventory, Active))
	{
		if (const FText Left = WoRLoadoutV2::GetLeftEntryNames(Before, *Active, Class); !Left.IsEmpty())
		{
			Message = FText::Format(LOCTEXT("EvolutionPushedOut", "{0} moved to your inventory."), Left);
			bPushOutNote = true;
			UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV2] %s"), *Message.ToString());
		}
	}
	StayOnAppliedEntry(Applied);
}

void ULoadoutV2ScreenWidget::CloseWindow()
{
	PendingEquipGear.Invalidate();
	Mode = ELoadoutV2Mode::List;
	bEditing = false;
	Kinds.Reset();
	Slots.Reset();
	Items.Reset();
	PickedSocket = INDEX_NONE;
	bComparing = false;
	bRemoveArmed = false;
	SwapArmedLine = INDEX_NONE;
	Selected = ListSelected;
	RefreshData();
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GLoadoutV2OpenCommand(
	TEXT("wor.UI.LoadoutV2"),
	TEXT("B-476b/c: open the loadout screen, as the game menu's Loadout page does: A Edit / Equip, X Simple / Full, L3 / 6 Set active, Y Options; "
		 "in the Add equipment window A Equip (at once) / Remove, X Compare."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		if (!ULoadoutV2ScreenWidget::Open(World ? World->GetFirstPlayerController() : nullptr))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV2] wor.UI.LoadoutV2: not opened (no hub controller with a root layout)"));
		}
	}));

static FAutoConsoleCommandWithWorld GLoadoutApparelPrintCommand(
	TEXT("wor.UI.LoadoutApparel.Print"),
	TEXT("B-440f: print each party member's owned apparel and what the active loadout wears (the v2 loadout screen's Apparel tab)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		for (const FLoadoutScreenMember &Member : WoRLoadoutScreen::BuildMembers(World))
		{
			UE_LOG(LogWoRUI, Display, TEXT("[LoadoutApparel] %s"), *WoRLoadoutApparel::GetMemberApparelString(World, Member));
		}
	}));

static FAutoConsoleCommandWithWorld GLoadoutSavedPrintCommand(
	TEXT("wor.UI.LoadoutSaved.Print"),
	TEXT("B-440e: print each party member's saved loadouts as the v2 loadout screen's Options > Saved loadouts list shows them."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		for (const FLoadoutScreenMember &Member : WoRLoadoutScreen::BuildMembers(World))
		{
			ULoadoutComponent *Loadout = nullptr;
			UInventoryComponent *Inventory = nullptr;
			if (WoRLoadoutSaved::FindComponents(World, Member, Loadout, Inventory))
			{
				UE_LOG(LogWoRUI, Display, TEXT("[LoadoutSaved] %s"), *WoRLoadoutSaved::GetSavedListString(*Inventory));
			}
		}
	}));
#endif

#undef LOCTEXT_NAMESPACE

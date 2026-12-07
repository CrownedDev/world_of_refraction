
#include "UI/Combat/Battle/BattleHUDView.h"

#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/CombatConstants.h"
#include "Combat/CombatPlayerController.h"
#include "Combat/TurnManager.h"
#include "Combat/WoRFightSubsystem.h"
#include "Engine/Texture.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "GameFramework/Actor.h"
#include "Infusion/ElementColors.h"
#include "Infusion/HybridSpellColors.h"
#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutComponent.h"
#include "Player/TurnStateComponent.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "UI/Combat/Battle/BattleHUDCard.h"
#include "UI/WoRIconTable.h"
#include "Character/PlayerBuild.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "BattleHUD"

namespace
{
	constexpr int32 MIN_STACKS_SHOWN = 2;

	const FLinearColor OVERLOAD_NONE_COLOUR = FLinearColor::White;
	const FLinearColor OVERLOAD_YELLOW_COLOUR = FLinearColor::Yellow;
	const FLinearColor OVERLOAD_ORANGE_COLOUR(1.0f, 0.5f, 0.0f);
	const FLinearColor OVERLOAD_RED_COLOUR = FLinearColor::Red;
}

TArray<FBattleTurnSlot> BattleHUDView::MakeTurnStrip(AActor *Current, bool bCurrentBonus, int32 TurnNumber,
													  const TArray<FBattleUpcomingTurn> &Upcoming, int32 MaxUpcoming)
{
	TArray<FBattleTurnSlot> Strip;
	FBattleTurnSlot &Now = Strip.AddDefaulted_GetRef();
	Now.Actor = Current;
	Now.TurnNumber = TurnNumber;
	Now.bCurrent = true;
	Now.bBonus = bCurrentBonus;

	const int32 Shown = FMath::Min(Upcoming.Num(), FMath::Max(0, MaxUpcoming));
	for (int32 Index = 0; Index < Shown; ++Index)
	{
		FBattleTurnSlot &Next = Strip.AddDefaulted_GetRef();
		Next.Actor = Upcoming[Index].Actor;
		Next.TurnNumber = TurnNumber + Index + 1;
		Next.bBonus = Upcoming[Index].bBonus;
		Next.bExecution = Upcoming[Index].bExecution;
	}
	return Strip;
}

TArray<FBattleTurnSlot> BattleHUDView::ReadTurnStrip(const UObject *Context, int32 TurnNumber, int32 MaxUpcoming)
{
	TArray<FBattleUpcomingTurn> Upcoming;
	if (const UTurnStateComponent *TurnState = UTurnStateComponent::Find(Context))
	{
		for (const FTurnStateSlot &Slot : TurnState->GetUpcoming())
		{
			Upcoming.Add({Slot.Actor.Get(), Slot.bIsBonusTurn, Slot.bIsExecutionTurn});
		}
		return MakeTurnStrip(TurnState->GetCurrentActor(), TurnState->GetCurrentTurnIsBonus(), TurnNumber, Upcoming, MaxUpcoming);
	}
	if (const UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(Context))
	{
		for (const FPreviewTurnEntry &Entry : TurnManager->PreviewTurnOrder(MaxUpcoming))
		{
			Upcoming.Add({Entry.Actor, Entry.bIsBonusTurn, Entry.Type == ETurnType::Execution});
		}
		return MakeTurnStrip(TurnManager->GetCurrentActor(), TurnManager->GetCurrentTurnIsBonus(), TurnNumber, Upcoming, MaxUpcoming);
	}
	return {};
}

int32 BattleHUDView::ReadTurnsShown(int32 Saved)
{
	return Saved == 0 ? DEFAULT_TURNS_SHOWN : FMath::Clamp(Saved, MIN_TURNS_SHOWN, MAX_TURNS_SHOWN);
}

TArray<FBattleTurnHex> BattleHUDView::MakeTurnHexes(const TArray<FBattleTurnSlot> &Strip, int32 TurnsShown,
													TFunctionRef<bool(const AActor *)> IsParty,
													TFunctionRef<UTexture *(const AActor *)> FindPortrait)
{
	TArray<FBattleTurnHex> Hexes;
	for (int32 Index = 0; Index < Strip.Num() && Index < TurnsShown; ++Index)
	{
		const FBattleTurnSlot &TurnSlot = Strip[Index];
		const AActor *Actor = TurnSlot.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		FBattleTurnHex &Hex = Hexes.AddDefaulted_GetRef();
		Hex.Actor = TurnSlot.Actor;
		Hex.Portrait = FindPortrait(Actor);
		Hex.bCurrent = TurnSlot.bCurrent;
		Hex.bParty = IsParty(Actor);
		Hex.Size = Hex.bCurrent ? CURRENT_TURN_HEX_SIZE : NEXT_TURN_HEX_SIZE;
		Hex.Border = Hex.bCurrent			 ? CURRENT_TURN_HEX_COLOUR
					 : TurnSlot.bExecution ? EXECUTION_TURN_HEX_COLOUR
					 : Hex.bParty		   ? PARTY_TURN_HEX_COLOUR
										   : ENEMY_TURN_HEX_COLOUR;
	}
	return Hexes;
}

TArray<FVector2f> BattleHUDView::GetTurnHexCorners(float Size)
{
	const float Quarter = Size * 0.25f;
	const float Half = Size * 0.5f;
	return {{0.0f, Half}, {Quarter, 0.0f}, {Size - Quarter, 0.0f}, {Size, Half}, {Size - Quarter, Size}, {Quarter, Size}};
}

int32 BattleHUDView::ReadTurnNumber(const UObject *Context)
{
	if (const UTurnStateComponent *TurnState = UTurnStateComponent::Find(Context))
	{
		return FMath::Max(1, TurnState->GetTurnNumber());
	}
	if (const UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(Context))
	{
		return FMath::Max(1, TurnManager->GetTurnCount());
	}
	return 1;
}

FText BattleHUDView::FormatPool(const FText &Label, int32 Current, int32 Max)
{
	return FText::Format(LOCTEXT("Pool", "{0} {1} / {2}"), Label, FText::AsNumber(Current), FText::AsNumber(Max));
}

float BattleHUDView::PoolFraction(int32 Current, int32 Max)
{
	return Max > 0 ? FMath::Clamp(static_cast<float>(Current) / static_cast<float>(Max), 0.0f, 1.0f) : 0.0f;
}

FText BattleHUDView::GetHPLabel()
{
	return LOCTEXT("HP", "HP");
}

FText BattleHUDView::GetEPLabel()
{
	return LOCTEXT("EP", "EP");
}

bool BattleHUDView::IsOverloaded(int32 Current, int32 Max)
{
	return Max > 0 && Current > Max;
}

FText BattleHUDView::FormatAbsorbLine(int32 Current, int32 Max)
{
	// S-17: EP like everyone's; "Barrier" is the damage shield's name (Crown, 2026-12-01).
	const FText Pool = FormatPool(GetEPLabel(), Current, Max);
	if (!IsOverloaded(Current, Max))
	{
		return Pool;
	}
	const double Ratio = static_cast<double>(Current) / static_cast<double>(Max);
	return FText::Format(LOCTEXT("AbsorbOverload", "{0} (+{1})"), Pool, FText::AsPercent(Ratio));
}

FLinearColor BattleHUDView::GetOverloadColour(int32 Current, int32 Max)
{
	if (!IsOverloaded(Current, Max))
	{
		return OVERLOAD_NONE_COLOUR;
	}
	const float Ratio = static_cast<float>(Current) / static_cast<float>(Max);
	if (Ratio > CombatConstants::OVERLOAD_RED_THRESHOLD)
	{
		return OVERLOAD_RED_COLOUR;
	}
	if (Ratio > CombatConstants::OVERLOAD_ORANGE_THRESHOLD)
	{
		return OVERLOAD_ORANGE_COLOUR;
	}
	return Ratio > CombatConstants::OVERLOAD_YELLOW_THRESHOLD ? OVERLOAD_YELLOW_COLOUR : OVERLOAD_NONE_COLOUR;
}

FText BattleHUDView::GetCombatantName(const AActor *Actor)
{
	if (!Actor)
	{
		return FText::GetEmpty();
	}
	const UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (CharComp && CharComp->CharacterData && !CharComp->CharacterData->Name.IsEmpty())
	{
		// D-229
		return WoRPlayerBuild::GetCardName(CharComp->CharacterData, CharComp->PartyMemberId, Actor->GetWorld());
	}
	return FText::FromString(Actor->GetName());
}

bool BattleHUDView::IsLowHP(bool bAlive, float HPFraction)
{
	return bAlive && HPFraction < LOW_HP_FRACTION;
}

float BattleHUDView::GetLowHPPulseOpacity(double Seconds)
{
	const double Phase = FMath::Fmod(Seconds, LOW_HP_PULSE_PERIOD_SECONDS) / LOW_HP_PULSE_PERIOD_SECONDS;
	const float Brightness = 0.5f + 0.5f * FMath::Cos(static_cast<float>(Phase) * UE_TWO_PI);
	return FMath::Lerp(LOW_HP_PULSE_MIN_OPACITY, 1.0f, Brightness);
}

FText BattleHUDView::MakeStatusChip(const FActiveSkillEffect &Effect)
{
	const FText Name = WoRGameNames::GetSkillEffectTypeName(Effect.EffectType);
	const bool bShowTurns = !Effect.bPermanent && Effect.RemainingTurns > 0;
	const bool bShowStacks = Effect.bCanStack && Effect.CurrentStacks >= MIN_STACKS_SHOWN;
	if (bShowTurns && bShowStacks)
	{
		return FText::Format(LOCTEXT("ChipTurnsStacks", "{0} {1} x{2}"), Name, FText::AsNumber(Effect.RemainingTurns),
							 FText::AsNumber(Effect.CurrentStacks));
	}
	if (bShowTurns)
	{
		return FText::Format(LOCTEXT("ChipTurns", "{0} {1}"), Name, FText::AsNumber(Effect.RemainingTurns));
	}
	if (bShowStacks)
	{
		return FText::Format(LOCTEXT("ChipStacks", "{0} x{1}"), Name, FText::AsNumber(Effect.CurrentStacks));
	}
	return Name;
}

FText BattleHUDView::JoinStatusChips(const TArray<FActiveSkillEffect> &Effects)
{
	TArray<FText> Chips;
	for (const FActiveSkillEffect &Effect : Effects)
	{
		Chips.Add(MakeStatusChip(Effect));
	}
	return FText::Join(LOCTEXT("ChipSeparator", " · "), Chips);
}

FText BattleHUDView::GetEffectShortLabel(ESkillEffectType Type)
{
	constexpr int32 MAX_SHORT_LETTERS = 3;
	TArray<FString> Words;
	WoRGameNames::GetSkillEffectTypeName(Type).ToString().ParseIntoArrayWS(Words);
	FString Short;
	for (const FString &Word : Words)
	{
		if (Short.Len() < MAX_SHORT_LETTERS && !Word.IsEmpty())
		{
			Short.AppendChar(FChar::ToUpper(Word[0]));
		}
	}
	// shortcut: letters cut from the localised name; only shown while a kind has no icon (the editor's icon to-do).
	return FText::AsCultureInvariant(Short);
}

TArray<FBattleEffectBadge> BattleHUDView::MakeEffectBadges(const TArray<FActiveSkillEffect> &Effects)
{
	TArray<FBattleEffectBadge> Badges;
	for (const FActiveSkillEffect &Effect : Effects)
	{
		if (Badges.Num() >= BattleCardStyle::MaxEffectBadges)
		{
			break;  // shortcut: a ninth effect isn't drawn (Intel lists them all); add a "+N" badge if fights reach it.
		}
		FBattleEffectBadge &Badge = Badges.AddDefaulted_GetRef();
		Badge.Type = Effect.EffectType;
		Badge.Element = Effect.Element;
		Badge.bBuff = !Effect.IsDebuff();
		if (Effect.bCanStack && Effect.CurrentStacks >= MIN_STACKS_SHOWN)
		{
			Badge.Count = FText::Format(LOCTEXT("BadgeStacks", "x{0}"), FText::AsNumber(Effect.CurrentStacks));
		}
		else if (!Effect.bPermanent && Effect.RemainingTurns > 0)
		{
			Badge.Count = FText::AsNumber(Effect.RemainingTurns);
		}
		Badge.ShortLabel = GetEffectShortLabel(Effect.EffectType);
	}
	return Badges;
}

TArray<FString> BattleHUDView::GetEffectKindsWithoutIcon()
{
	TArray<FString> Missing;
	const UEnum *Kinds = StaticEnum<ESkillEffectType>();
	for (int32 Index = 0; Kinds && Index < Kinds->NumEnums() - 1; ++Index)
	{
		const ESkillEffectType Kind = static_cast<ESkillEffectType>(Kinds->GetValueByIndex(Index));
		if (Kind != ESkillEffectType::None && !WoRIcons::GetEffectKind(Kind))
		{
			Missing.Add(Kinds->GetNameStringByIndex(Index));
		}
	}
	return Missing;
}

FText BattleHUDView::DescribeStatus(const FActiveSkillEffect &Effect)
{
	const FText Name = WoRGameNames::GetSkillEffectTypeName(Effect.EffectType);
	const FText Element = Effect.Element == ESpellElement::None ? FText::GetEmpty()
																: FText::Format(LOCTEXT("StatusElement", " ({0})"), WoRGameNames::GetElementName(Effect.Element));
	const FText Turns = Effect.bPermanent ? LOCTEXT("StatusPermanent", "until removed")
										  : FText::Format(LOCTEXT("StatusTurns", "{0} {0}|plural(one=turn,other=turns) left"),
														  FText::AsNumber(Effect.RemainingTurns));
	const FText Stacks = Effect.bCanStack && Effect.CurrentStacks >= MIN_STACKS_SHOWN
							 ? FText::Format(LOCTEXT("StatusStacks", ", x{0}"), FText::AsNumber(Effect.CurrentStacks))
							 : FText::GetEmpty();
	const FText Description = Effect.Description.IsEmpty()
								  ? FText::GetEmpty()
								  : FText::Format(LOCTEXT("StatusDescription", ": {0}"), FText::FromString(Effect.Description));
	return FText::Format(LOCTEXT("StatusLine", "{0}{1}, {2}{3}{4}"), Name, Element, Turns, Stacks, Description);
}

FText BattleHUDView::WithKeyHint(const FText &Label, const FKey &Keyboard, const FKey &Gamepad)
{
	if (!Keyboard.IsValid())
	{
		return Label;
	}
	if (!Gamepad.IsValid())
	{
		return FText::Format(LOCTEXT("KeyHintKeyboard", "[{0}] {1}"), Keyboard.GetDisplayName(/*bLongDisplayName=*/false), Label);
	}
	return FText::Format(LOCTEXT("KeyHint", "[{0} / {1}] {2}"), Keyboard.GetDisplayName(/*bLongDisplayName=*/false),
						 Gamepad.GetDisplayName(/*bLongDisplayName=*/false), Label);
}

TArray<int32> BattleHUDView::AssignMenuKeys(const TArray<EPieMenuCategory> &Categories, const TArray<bool> &Enabled,
											 bool bAtMainMenu, bool bPositionPicker)
{
	TArray<int32> KeyForRow;
	KeyForRow.Init(INDEX_NONE, Categories.Num());
	TArray<int32> PickerRows;
	for (int32 Row = 0; bPositionPicker && Row < Categories.Num(); ++Row)
	{
		if (Categories[Row] == EPieMenuCategory::MoveRow)
		{
			PickerRows.Add(Row);
		}
	}
	const TArray<FCombatMenuKey> &Keys = ACombatPlayerController::GetMenuKeys();
	for (int32 KeyIndex = 0; KeyIndex < Keys.Num(); ++KeyIndex)
	{
		const EPieMenuCategory KeyCategory = Keys[KeyIndex].Category;
		const int32 Slot = CommandMenuRules::PositionPickerRowForKey(KeyCategory);
		if (PickerRows.IsValidIndex(Slot))
		{
			const int32 Row = PickerRows[Slot];
			if (Enabled.IsValidIndex(Row) && Enabled[Row] && KeyForRow[Row] == INDEX_NONE)
			{
				KeyForRow[Row] = KeyIndex;
			}
			continue;
		}
		// D-268
		const EPieMenuCategory PanelButton = bAtMainMenu ? EPieMenuCategory::None : CommandMenuRules::TargetPanelButtonForKey(KeyCategory);
		if (CommandMenuRules::IsMainMenuKey(KeyCategory) && !bAtMainMenu && PanelButton == EPieMenuCategory::None)
		{
			continue;
		}
		const EPieMenuCategory Presses = PanelButton == EPieMenuCategory::None ? KeyCategory : PanelButton;
		for (int32 Row = 0; Row < Categories.Num(); ++Row)
		{
			const bool bRowEnabled = Enabled.IsValidIndex(Row) && Enabled[Row];
			if (bRowEnabled && CommandMenuRules::KeyPressesButton(Presses, Categories[Row]))
			{
				if (KeyForRow[Row] == INDEX_NONE)
				{
					KeyForRow[Row] = KeyIndex;
				}
				break;
			}
		}
	}
	return KeyForRow;
}

float BattleHUDView::BuildupFraction(float Current, float Max)
{
	return Max > 0.0f ? FMath::Clamp(Current / Max, 0.0f, 1.0f) : 0.0f;
}

TArray<float> BattleHUDView::GetCrackPositions()
{
	TArray<float> Positions;
	const float Spacing = (1.0f - CRACK_START_FRACTION) / static_cast<float>(CRACK_COUNT);
	for (int32 Index = 0; Index < CRACK_COUNT; ++Index)
	{
		Positions.Add(CRACK_START_FRACTION + Spacing * static_cast<float>(Index));
	}
	return Positions;
}

int32 BattleHUDView::CountCracksShown(float Fraction)
{
	int32 Shown = 0;
	for (const float Position : GetCrackPositions())
	{
		Shown += Fraction >= Position ? 1 : 0;
	}
	return Shown;
}

FText BattleHUDView::GetStatusLabel()
{
	return LOCTEXT("Status", "Status");
}

FText BattleHUDView::FormatBuildupLine(float Current, float Max)
{
	return FText::Format(LOCTEXT("BuildupValue", "{0}/{1}"), FText::AsNumber(FMath::TruncToInt(Current)), FText::AsNumber(FMath::TruncToInt(Max)));
}

FLinearColor BattleHUDView::GetBuildupColour(ESpellElement PendingElement, bool bSourceInBrokenDarkness)
{
	if (PendingElement == ESpellElement::None || PendingElement == ESpellElement::Generic || !bSourceInBrokenDarkness)
	{
		return ElementColors::GetColorForElement(PendingElement);
	}
	return UHybridSpellColors::GetHybridSpellColors(PendingElement).BlendedColor;
}

FBattleGearNames BattleHUDView::ReadGearNames(const AActor *Actor)
{
	FBattleGearNames Gear;
	const ULoadoutComponent *Loadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr;
	if (!Loadout)
	{
		return Gear;
	}
	Gear.LoadoutName = Loadout->GetActiveLoadout().LoadoutName;
	if (const UWeaponData *Weapon = Loadout->GetActiveWeapon())
	{
		Gear.WeaponName = Weapon->Name;
	}
	const URingData *Ring = Loadout->GetActiveRing();
	if (!Ring)
	{
		Ring = Loadout->GetPrimaryRing();
	}
	if (Ring)
	{
		Gear.RingName = Ring->Name;
	}
	return Gear;
}

FText BattleHUDView::FormatGearLine(const FBattleGearNames &Gear)
{
	if (!Gear.WeaponName.IsEmpty() && !Gear.RingName.IsEmpty())
	{
		return FText::Format(LOCTEXT("GearBoth", "{0} · {1}"), FText::FromString(Gear.WeaponName), FText::FromString(Gear.RingName));
	}
	if (!Gear.WeaponName.IsEmpty())
	{
		return FText::FromString(Gear.WeaponName);
	}
	return Gear.RingName.IsEmpty() ? FText::GetEmpty() : FText::FromString(Gear.RingName);
}

namespace
{
	bool BattleHUDIsUsableRing(const FRingLoadoutEntry &Entry)
	{
		return Entry.IsValid() && !Entry.RingEntry.AttachedItem.IsEmpty() && !Entry.RingEntry.AttachedItem.IsBroken();
	}
}

FBattleDurability BattleHUDView::ReadDurability(const AActor *Actor)
{
	FBattleDurability Durability;
	const ULoadoutComponent *Loadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr;
	if (!Loadout)
	{
		return Durability;
	}
	const FCombatLoadout &Active = Loadout->GetActiveLoadout();
	Durability.bHasRing = Active.RingLoadout.ContainsByPredicate(BattleHUDIsUsableRing) ||
						  (Active.HasPrimaryRing() && BattleHUDIsUsableRing(Active.PrimaryRing));
	if (Durability.bHasRing)
	{
		URingData *Ring = Loadout->GetActiveRing();
		if (!Ring)
		{
			Ring = Loadout->GetPrimaryRing();
		}
		const FRuntimeAttachedItem Attachment = Ring ? Loadout->GetCrystalEntryByHolder(Ring) : FRuntimeAttachedItem();
		if (!Attachment.IsEmpty())
		{
			Durability.RingCurrent = Attachment.GetCurrentDurability();
			Durability.RingMax = Attachment.GetMaxDurability();
		}
	}
	if (UWeaponData *Weapon = Loadout->GetActiveWeapon())
	{
		const FRuntimeAttachedItem Attachment = Loadout->GetCrystalEntryByHolder(Weapon);
		Durability.bHasWeapon = !Attachment.IsEmpty() && !Attachment.IsBroken();
		if (Durability.bHasWeapon)
		{
			Durability.WeaponCurrent = Attachment.GetCurrentDurability();
			Durability.WeaponMax = Attachment.GetMaxDurability();
		}
	}
	return Durability;
}

TArray<FText> BattleHUDView::MakeDurabilityLines(const FBattleDurability &Durability)
{
	TArray<FText> Lines;
	if (Durability.bHasRing)
	{
		Lines.Add(FText::Format(LOCTEXT("RingDurabilityNow", "AD {0}"), FText::AsNumber(Durability.RingCurrent)));
	}
	if (Durability.bHasWeapon)
	{
		Lines.Add(FText::Format(LOCTEXT("WeaponDurabilityNow", "WD {0}"), FText::AsNumber(Durability.WeaponCurrent)));
	}
	return Lines;
}

#undef LOCTEXT_NAMESPACE

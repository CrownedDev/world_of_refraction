
#include "UI/Hub/HubHUDModel.h"

#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Transition/BattleTransitionSubsystem.h"
#include "Currency/CurrencyTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Field/FieldMovementComponent.h"
#include "Field/FieldSkillTypes.h"
#include "Infusion/ElementColors.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Trial/LevelDropPlacement.h"
#include "Hub/HubInteract.h"
#include "Trial/TrialKitSight.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Combat/Battle/BattleHUDView.h"
#include "UI/Hub/RestSpotWidget.h"
#include "UI/Menus/PauseMenuModel.h"
#include "UI/WoRIconTable.h"
#include "UI/WoRKeyHintText.h"
#include "Character/PlayerBuild.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRHubHUD"

FHubHUDPrompt WoRHubHUD::BuildPrompt(APawn *Pawn)
{
	FHubHUDPrompt Prompt;
	// S-14: no "E Challenge" over the battle transition's shatter
	const UBattleTransitionSubsystem *Transition = UBattleTransitionSubsystem::Get(Pawn);
	if (Transition && Transition->GetClock().State != BattleTransition::EState::Idle)
	{
		return Prompt;
	}
	// S-52b: no "E Rest" showing through between the rest menu's panels; it comes back when the menu closes
	if (URestSpotWidget::IsOpenFor(Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr))
	{
		return Prompt;
	}
	const TArray<HubInteract::FInteractCandidate> Candidates = HubInteract::GatherCandidates(Pawn);
	const HubInteract::FInteractCandidate *Nearest = Candidates.Num() > 0 ? &Candidates[0] : nullptr;
	Prompt.bNearVendor = Nearest && Nearest->bVendor;
	if (!Nearest || Nearest->Prompt.IsEmpty())
	{
		// S-49: with nothing to interact with, the Appraise key's hint over an enemy in range
		if (const AActor *Enemy = TrialKitSight::FindAppraiseHintTarget(Pawn))
		{
			Prompt.bShown = true;
			Prompt.bAppraise = true;
			Prompt.Verb = LOCTEXT("AppraiseVerb", "Appraise");
			Prompt.WorldLocation = Enemy->GetActorLocation() + FVector(0.0f, 0.0f, PROMPT_HEIGHT_CM);
		}
		return Prompt;
	}
	Prompt.bShown = true;
	Prompt.Verb = WoRGameNames::GetInteractVerbName(Nearest->Prompt.Verb);
	Prompt.What = Nearest->Prompt.What;
	Prompt.WorldLocation = Nearest->Location + FVector(0.0f, 0.0f, PROMPT_HEIGHT_CM);
	return Prompt;
}

FText WoRHubHUD::GetInteractKeyLabel(bool bGamepad)
{
	return WoRKeyHints::Format(FText::AsCultureInvariant(TEXT("{Interact}")), bGamepad);
}

FText WoRHubHUD::GetPromptKeyLabel(const FHubHUDPrompt &Prompt, bool bGamepad)
{
	return Prompt.bAppraise ? WoRKeyHints::Format(FText::AsCultureInvariant(TEXT("{Appraise}")), bGamepad) : GetInteractKeyLabel(bGamepad);
}

FText WoRHubHUD::FormatPromptLine(const FInteractPrompt &Prompt, bool bGamepad)
{
	if (Prompt.IsEmpty())
	{
		return FText::GetEmpty();
	}
	FFormatNamedArguments Arguments;
	Arguments.Add(TEXT("Verb"), WoRGameNames::GetInteractVerbName(Prompt.Verb));
	Arguments.Add(TEXT("What"), Prompt.What);
	return WoRKeyHints::Format(Prompt.What.IsEmpty() ? LOCTEXT("PromptLineVerb", "{Interact}  {Verb}") : LOCTEXT("PromptLine", "{Interact}  {Verb} · {What}"),
							   bGamepad, Arguments);
}

FHubHUDMoney WoRHubHUD::BuildMoney(const UWorld *World)
{
	const FPauseMenuHeader Header = WoRPauseMenu::BuildHeader(World);
	FHubHUDMoney Money;
	Money.Currency = Header.bInRun ? ECurrencyType::Gold : ECurrencyType::Prisms;  // D-159
	if (Header.Chips.Num() > 0)
	{
		Money.Value = Header.Chips[0].Value;
		Money.Label = Header.Chips[0].Label;
	}
	return Money;
}

bool WoRHubHUD::ShouldShowMoney(bool bNearVendor, float SecondsSinceChange)
{
	return bNearVendor || (SecondsSinceChange >= 0.0f && SecondsSinceChange < MONEY_SHOWN_SECONDS);
}

FText WoRHubHUD::BuildQuestLine(const UWorld *World)
{
	return WoRPauseMenu::IsInRun(World) ? WoRPauseMenu::GetTrackedLine(World) : FText::GetEmpty();
}

TArray<FBattleHUDCard> WoRHubHUD::BuildPartyStrip(const UParty *Party, int32 PlayedSlot, const UWorld *World)
{
	TArray<FBattleHUDCard> Cards;
	if (!Party)
	{
		return Cards;
	}
	TArray<const FPartyMember *> Order;
	if (Party->Members.IsValidIndex(PlayedSlot))
	{
		Order.Add(&Party->Members[PlayedSlot]);  // D-217
	}
	for (int32 Slot = 0; Slot < Party->Members.Num(); ++Slot)
	{
		if (Slot != PlayedSlot)
		{
			Order.Add(&Party->Members[Slot]);
		}
	}
	for (const FPartyMember *MemberPtr : Order)
	{
		const FPartyMember &Member = *MemberPtr;
		const UCharacterData *Data = Member.CharacterData;
		if (!Data)
		{
			continue;
		}
		FBattleHUDCard &Card = Cards.AddDefaulted_GetRef();
		Card.bParty = true;
		Card.Name = WoRPlayerBuild::GetCardName(Data, Member.MemberId, World);  // D-229
		// D-254
		Card.bAlive = !Member.IsFallen();
		const WoRLevelDrops::FShownPools Pools = WoRLevelDrops::GetShownPools(World, Member);  // S-24
		Card.HPFraction = BattleHUDView::PoolFraction(Pools.HP, Pools.MaxHP);
		Card.HPLine = BattleHUDView::FormatPool(BattleHUDView::GetHPLabel(), Pools.HP, Pools.MaxHP);
		Card.EPFraction = BattleHUDView::PoolFraction(Pools.EP, Pools.MaxEP);
		Card.EPLine = BattleHUDView::FormatPool(BattleHUDView::GetEPLabel(), Pools.EP, Pools.MaxEP);
		// SB-18, D-013
		Card.BuildupColour = BattleHUDView::GetBuildupColour(ESpellElement::None, /*bSourceInBrokenDarkness=*/false);
	}
	return Cards;
}

EBattleCardLevel WoRHubHUD::GetCardLevel(const UWorld *World)
{
	const UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *TrialRun = GameInstance ? GameInstance->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	return TrialRun && !TrialRun->IsHubWorld(World) ? EBattleCardLevel::Trial : EBattleCardLevel::Hub;
}

int32 WoRHubHUD::GetFieldAttackCardIndex(const UParty *Party, int32 MemberSlot)
{
	// D-217
	return Party && Party->Members.IsValidIndex(MemberSlot) && Party->Members[MemberSlot].CharacterData ? 0 : INDEX_NONE;
}

int32 WoRHubHUD::FindPlayedMemberSlot(const APawn *Pawn)
{
	const UCharacterDataComponent *CharComp = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	const UGameInstance *GameInstance = Pawn && Pawn->GetWorld() ? Pawn->GetWorld()->GetGameInstance() : nullptr;
	const UPartySessionSubsystem *PartySession = GameInstance ? GameInstance->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	return PartySession && CharComp ? PartySession->GetMemberSlotOf(CharComp) : INDEX_NONE;
}

int32 WoRHubHUD::FindFieldAttackCard(const APawn *Pawn)
{
	const UGameInstance *GameInstance = Pawn && Pawn->GetWorld() ? Pawn->GetWorld()->GetGameInstance() : nullptr;
	const UPartySessionSubsystem *PartySession = GameInstance ? GameInstance->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	return PartySession ? GetFieldAttackCardIndex(PartySession->GetLocalParty(), FindPlayedMemberSlot(Pawn)) : INDEX_NONE;
}

float WoRHubHUD::GetPartyStripMaxWidth(int32 Cards)
{
	return Cards * (BattleCardStyle::CardWidth + PARTY_STRIP_GAP) + FIELD_ATTACK_CHIP_MAX_WIDTH;
}

FHubHUDFieldAttackChip WoRHubHUD::BuildFieldAttackChip(const FFieldAttackEntry &Entry)
{
	FHubHUDFieldAttackChip Chip;
	Chip.Name = Entry.Name.IsEmpty() ? LOCTEXT("FieldAttackUnarmed", "Unarmed") : Entry.Name;
	Chip.OwnIcon = Entry.Icon;
	Chip.bElemental = FieldSkillRules::IsElemental(Entry.Element);
	if (Chip.bElemental)
	{
		Chip.ElementName = WoRGameNames::GetElementName(Entry.Element);
		Chip.ElementColor = ElementColors::GetColorForElement(Entry.Element);
	}
	switch (Entry.Kind)
	{
	case EFieldAttackKind::Weapon:
		if (Entry.Name.IsEmpty())
		{
			return Chip;
		}
		Chip.Icon.Kind = EWoRIconKind::WeaponType;
		Chip.Icon.WeaponType = Entry.WeaponType;
		Chip.Icon.Name = WoRGameNames::GetWeaponTypeName(Entry.WeaponType);
		Chip.IconText = Chip.Icon.Name;
		return Chip;
	case EFieldAttackKind::Ring:
		Chip.IconText = LOCTEXT("FieldAttackRing", "Ring");
		break;
	case EFieldAttackKind::Evolution:
		Chip.IconText = LOCTEXT("FieldAttackEvolution", "Evolution");
		break;
	case EFieldAttackKind::Innate:
	default:
		break;
	}
	if (Chip.bElemental)
	{
		Chip.Icon.Kind = EWoRIconKind::Element;
		Chip.Icon.Element = Entry.Element;
		Chip.Icon.Name = Chip.ElementName;
	}
	return Chip;
}

FString WoRHubHUD::GetHubHUDString(const UWorld *World)
{
	const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
	const FHubHUDPrompt Prompt = BuildPrompt(PC ? PC->GetPawn() : nullptr);
	const FHubHUDMoney Money = BuildMoney(World);
	const FText Quest = BuildQuestLine(World);
	const UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	const UPartySessionSubsystem *PartySession = GameInstance ? GameInstance->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	FString Party;
	for (const FBattleHUDCard &Card : BuildPartyStrip(PartySession ? PartySession->GetLocalParty() : nullptr, FindPlayedMemberSlot(PC ? PC->GetPawn() : nullptr), World))
	{
		Party += FString::Printf(TEXT("%s%s %s %s"), Party.IsEmpty() ? TEXT("") : TEXT(", "), *Card.Name.ToString(), *Card.HPLine.ToString(), *Card.EPLine.ToString());
	}
	if (!Party.IsEmpty())
	{
		Party += GetCardLevel(World) == EBattleCardLevel::Trial ? TEXT(" (trial cards: HP, EP)") : TEXT(" (hub cards: names only)");
	}
	const APawn *Pawn = PC ? PC->GetPawn() : nullptr;
	const UFieldMovementComponent *FieldMovement = Pawn ? Pawn->FindComponentByClass<UFieldMovementComponent>() : nullptr;
	FString FieldAttack = TEXT("none");
	if (FieldMovement)
	{
		const FFieldAttackEntry Entry = FieldMovement->GetFieldAttackEntry();
		FieldAttack = FString::Printf(TEXT("'%s' (%s) above card %d%s"), *Entry.Name.ToString(), Entry.IsSwing() ? TEXT("swing") : TEXT("pulse"),
									  FindFieldAttackCard(Pawn), ShowsFieldAttackStrip(GetCardLevel(World)) ? TEXT("") : TEXT(", hidden in the hub"));
	}
	return FString::Printf(TEXT("[HubHUD] prompt: %s; near a vendor: %s; money: %s %s; quest: %s; party: %s; field attack: %s"),
						   Prompt.bShown ? *FString::Printf(TEXT("%s %s"), *Prompt.Verb.ToString(), *Prompt.What.ToString()) : TEXT("none"),
						   Prompt.bNearVendor ? TEXT("yes") : TEXT("no"), *Money.Value.ToString(), *Money.Label.ToString(),
						   Quest.IsEmpty() ? TEXT("none") : *Quest.ToString(), Party.IsEmpty() ? TEXT("none") : *Party, *FieldAttack);
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GHubHUDPrintCommand(
	TEXT("wor.UI.PrintHubHUD"),
	TEXT("DEBUG (B-443): the interact prompt for what the player faces now, and the money chip's text."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		UE_LOG(LogWoRUI, Display, TEXT("%s"), *WoRHubHUD::GetHubHUDString(World));
	}));
#endif

#undef LOCTEXT_NAMESPACE

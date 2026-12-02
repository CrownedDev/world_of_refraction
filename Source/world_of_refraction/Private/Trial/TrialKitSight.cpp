
#include "Trial/TrialKitSight.h"

#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Encounter/EncounterComponent.h"
#include "Combat/Encounter/EncounterData.h"
#include "Combat/Encounter/EnemyZone.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/EquipmentDataBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/EnemyKitRoll.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Trial/AppraiseTagWidget.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Trial/TrialDrops.h"
#include "Trial/TrialLoot.h"
#include "UI/WoRIconTable.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "TrialKitSight"

namespace
{
	constexpr int32 KIT_SIGHT_FROM_SKILLS = -1;

	int32 GForcedKitSight = KIT_SIGHT_FROM_SKILLS;
#if !UE_BUILD_SHIPPING
	FAutoConsoleVariableRef CVarForcedKitSight(
		TEXT("wor.Trial.KitSight"), GForcedKitSight,
		TEXT("DEBUG (B-572): -1 (default) reads the variation from the character's known skills; 0 none, 1 the field variation, "
			 "2 always on. For PIE while no skill asset carries KitSight."));
#endif

	template <class TSubsystem>
	TSubsystem *KitSightSubsystem(const UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<TSubsystem>() : nullptr;
	}

	EKitSight GetSightOf(const UWorld *World, const UCharacterDataComponent *CharComp)
	{
		if (GForcedKitSight != KIT_SIGHT_FROM_SKILLS)
		{
			return static_cast<EKitSight>(FMath::Clamp(GForcedKitSight, 0, static_cast<int32>(EKitSight::AlwaysOn)));
		}
		const UPoolSubsystem *Pool = KitSightSubsystem<UPoolSubsystem>(World);
		return Pool && CharComp ? TrialKitSight::GetKnownSight(*Pool, UPoolSubsystem::GetCharacterKey(CharComp)) : EKitSight::None;
	}

	const UEncounterComponent *FindNearestEncounter(UWorld *World, const UTrialRunSubsystem &TrialRun, const APawn &Pawn, float &OutDistance)
	{
		const UEncounterComponent *Nearest = nullptr;
		OutDistance = TNumericLimits<float>::Max();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			const UEncounterComponent *Encounter = It->FindComponentByClass<UEncounterComponent>();
			if (!Encounter || TrialRun.IsEncounterBeaten(Encounter->GetEncounterId()))
			{
				continue;
			}
			const float Distance = static_cast<float>(FVector::Dist(It->GetActorLocation(), Pawn.GetActorLocation()));
			if (Distance < OutDistance)
			{
				Nearest = Encounter;
				OutDistance = Distance;
			}
		}
		return Nearest;
	}

	const TCHAR *KitSightName(EKitSight Sight)
	{
		switch (Sight)
		{
		case EKitSight::Field: return TEXT("the field variation");
		case EKitSight::AlwaysOn: return TEXT("always on");
		default: return TEXT("none");
		}
	}
}

EKitSight TrialKitSight::Strongest(EKitSight A, EKitSight B)
{
	return static_cast<uint8>(A) >= static_cast<uint8>(B) ? A : B;
}

EKitSight TrialKitSight::GetKnownSight(const UPoolSubsystem &Pool, FName CharacterKey)
{
	EKitSight Sight = EKitSight::None;
	if (const FPoolSkills *Skills = Pool.FindSkills(CharacterKey))
	{
		for (const FSpellInstance &Known : Skills->Spells)
		{
			Sight = Known.Spell ? Strongest(Sight, Known.Spell->KitSight) : Sight;
		}
		for (const FAbilityInstance &Known : Skills->Abilities)
		{
			Sight = Known.Ability ? Strongest(Sight, Known.Ability->KitSight) : Sight;
		}
	}
	return Sight;
}

FEnemyKitCard TrialKitSight::MakeCard(const UCharacterData &Enemy, const FRolledEnemyKit &Kit, bool bFull)
{
	FEnemyKitCard Card;
	// TODO: character, gear and skill names are FString assets; FText with B-127 (D-061).
	Card.Name = FText::FromString(Enemy.Name);
	Card.ClassLine = FText::Format(LOCTEXT("ClassLine", "{0}  ·  Mind {1}  ·  Body {2}  ·  Spirit {3}"), WoRGameNames::GetCharacterClassName(Enemy.CharacterClass),
								   FText::AsNumber(Enemy.WorldMindLevel), FText::AsNumber(Enemy.WorldBodyLevel), FText::AsNumber(Enemy.WorldSpiritLevel));
	for (const FRolledKitPiece &Piece : Kit.Pieces)
	{
		if (Piece.Piece && (bFull || Piece.bAlwaysHas))
		{
			Card.Pieces.Add(FText::Format(LOCTEXT("PieceLine", "{0}  ·  {1}  ·  {2} slots"), FText::FromString(Piece.Piece->Name),
										  WoRGameNames::GetTierLetter(Piece.Tier), FText::AsNumber(EnemyKitRoll::GetPieceSlots(Piece))));
		}
	}
	if (bFull)
	{
		for (const UAbilityData *Ability : Kit.Abilities)
		{
			if (Ability)
			{
				Card.Skills.Add(FText::FromString(Ability->Name));
			}
		}
		for (const USpellData *Spell : Kit.Spells)
		{
			if (Spell)
			{
				Card.Skills.Add(FText::FromString(Spell->Name));
			}
		}
	}
	return Card;
}

FAppraiseTag TrialKitSight::MakeAppraiseTag(const UCharacterData &Enemy, TConstArrayView<FRolledEnemyKit> TeamKits, const FEnemyKitRollInput &Input)
{
	FAppraiseTag Tag;
	// TODO: character and gear names are FString assets; FText with B-127 (D-061).
	Tag.Name = FText::FromString(Enemy.Name);
	Tag.ClassName = WoRGameNames::GetCharacterClassName(Enemy.CharacterClass);
	Tag.PillarLine = FText::Format(LOCTEXT("PillarLine", "Mind {0}  ·  Body {1}  ·  Spirit {2}"), FText::AsNumber(Enemy.WorldMindLevel),
								   FText::AsNumber(Enemy.WorldBodyLevel), FText::AsNumber(Enemy.WorldSpiritLevel));
	const FTrialTierRange &Range = Input.ZoneRange;
	const bool bHasTiers = Range.Min <= Range.Max;
	const FText RangeText = Range.Min == Range.Max ? WoRGameNames::GetTierLetter(Range.Min)
												   : FText::Format(LOCTEXT("TierRange", "{0}–{1}"), WoRGameNames::GetTierLetter(Range.Min), WoRGameNames::GetTierLetter(Range.Max));
	TSet<const UObject *> Listed;
	bool bCrystalListed = false;
	for (const FTrialDropUse &Use : TrialDrops::GatherUsed(TeamKits))
	{
		FAppraiseTile Tile;
		FText Kind;
		FText TierText = WoRGameNames::GetTierLetter(Use.Tier);
		Tile.Tier = Use.Tier;
		if (!Use.Item)
		{
			// TrialDrops::Pick: a used crystal raises the chance of a crystal of the trial's element and the zone's tiers, not that crystal.
			if (!bHasTiers || bCrystalListed)
			{
				continue;
			}
			bCrystalListed = true;
			Tile.Name = LOCTEXT("ACrystal", "A crystal");
			Kind = LOCTEXT("KindCrystal", "Crystal");
			TierText = RangeText;
			Tile.Tier = Range.Max;
			Tile.Icon.Kind = EWoRIconKind::LooseGem;
			Tile.Icon.Element = Input.TrialElement;
		}
		else
		{
			if (Listed.Contains(Use.Item) || !Input.Pool.Contains(const_cast<UObject *>(Use.Item)) || !TrialLoot::CanGrant(Use.Item))
			{
				continue;
			}
			Listed.Add(Use.Item);
			Tile.Name = TrialLoot::GetItemName(Use.Item);
			if (const UWeaponData *Weapon = Cast<UWeaponData>(Use.Item))
			{
				Kind = WoRGameNames::GetWeaponTypeName(Weapon->WeaponType);
				Tile.Icon.Kind = EWoRIconKind::WeaponType;
				Tile.Icon.WeaponType = Weapon->WeaponType;
			}
			else if (Cast<URingData>(Use.Item))
			{
				Kind = LOCTEXT("KindAdapter", "Adapter");
				Tile.Icon = WoRIcons::MakeAdapterIcon(ESpellElement::None, Tile.Name);
			}
			else if (const USpellData *Spell = Cast<USpellData>(Use.Item))
			{
				Kind = LOCTEXT("KindSpell", "Spell");
				Tile.Icon.Kind = EWoRIconKind::Element;
				Tile.Icon.Element = Spell->Element;
			}
			else if (const UAbilityData *Ability = Cast<UAbilityData>(Use.Item))
			{
				// S-52: an ability has no icon of its own; it shows the gear it sits in (D-224), like those tiles.
				Kind = LOCTEXT("KindAbility", "Ability");
				const FSkillGearRequirement Gear = Ability->GetGearRequirement();
				if (Gear.Kind == ESkillGearKind::Adapter)
				{
					Tile.Icon = WoRIcons::MakeAdapterIcon(ESpellElement::None, Tile.Name);
				}
				else
				{
					Tile.Icon.Kind = EWoRIconKind::WeaponType;
					Tile.Icon.WeaponType = Gear.bNeedsWeaponType ? Gear.WeaponType : Ability->RequiredWeaponType;
				}
			}
			else
			{
				Kind = LOCTEXT("KindItem", "Item");
			}
		}
		Tile.Icon.Name = Tile.Name;
		Tile.Line = FText::Format(LOCTEXT("TileLine", "{0}  ·  {1} tier"), Kind, TierText);
		Tag.Tiles.Add(MoveTemp(Tile));
	}
	return Tag;
}

FString TrialKitSight::GetAppraiseTagString(const FAppraiseTag &Tag)
{
	TArray<FString> Tiles;
	for (const FAppraiseTile &Tile : Tag.Tiles)
	{
		Tiles.Add(FString::Printf(TEXT("%s (%s)"), *Tile.Name.ToString(), *Tile.Line.ToString()));
	}
	return FString::Printf(TEXT("%s, %s, %s: %s"), *Tag.Name.ToString(), *Tag.ClassName.ToString(), *Tag.PillarLine.ToString(),
						   Tiles.IsEmpty() ? TEXT("nothing it uses can drop") : *FString::Join(Tiles, TEXT(", ")));
}

FText TrialKitSight::GetFieldRefusal(EKitSight Sight, int32 CurrentEP, float Distance)
{
	if (Sight == EKitSight::None)
	{
		return LOCTEXT("NoSight", "You don't know Appraise.");
	}
	if (Distance > FIELD_RANGE)
	{
		return LOCTEXT("TooFar", "No enemy close enough to read.");
	}
	if (CurrentEP < FIELD_EP_COST)
	{
		return FText::Format(LOCTEXT("NoEP", "Not enough EP ({0} needed)."), FText::AsNumber(FIELD_EP_COST));
	}
	return FText::GetEmpty();
}

bool TrialKitSight::ShouldHintAppraise(EKitSight Sight, float Distance)
{
	return Sight != EKitSight::None && Distance <= FIELD_RANGE;
}

const AActor *TrialKitSight::FindAppraiseHintTarget(const APawn *Pawn)
{
	UWorld *World = Pawn ? Pawn->GetWorld() : nullptr;
	const UCharacterDataComponent *CharComp = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	const UTrialRunSubsystem *TrialRun = KitSightSubsystem<UTrialRunSubsystem>(World);
	const EKitSight Sight = GetSightOf(World, CharComp);
	// Checked first so a character without Appraise never walks the actors; no hint under an open tag, nor for a co-op guest (host only, UseOnNearestEnemy).
	if (!CharComp || !TrialRun || !TrialRun->GetActiveTrial() || Sight == EKitSight::None || UAppraiseTagWidget::GetOpen() || !Pawn->HasAuthority())
	{
		return nullptr;
	}
	// shortcut: walks every actor on each HUD refresh (10 a second) for a character with Appraise; keep a list of the map's encounters if that shows in a profile.
	float Distance = 0.0f;
	const UEncounterComponent *Nearest = FindNearestEncounter(World, *TrialRun, *Pawn, Distance);
	return Nearest && ShouldHintAppraise(Sight, Distance) ? Nearest->GetOwner() : nullptr;
}

FText TrialKitSight::UseOnNearestEnemy(APlayerController *PC)
{
	UWorld *World = PC ? PC->GetWorld() : nullptr;
	const APawn *Pawn = PC ? PC->GetPawn() : nullptr;
	UCharacterDataComponent *CharComp = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	UTrialRunSubsystem *TrialRun = KitSightSubsystem<UTrialRunSubsystem>(World);
	if (!CharComp || !TrialRun || !TrialRun->GetActiveTrial())
	{
		return LOCTEXT("NotInTrial", "There is no enemy to read here.");
	}
	float NearestDistance = 0.0f;
	const UEncounterComponent *Nearest = FindNearestEncounter(World, *TrialRun, *Pawn, NearestDistance);
	const TArray<UCharacterData *> Team = Nearest ? Nearest->GetOwnTeam() : TArray<UCharacterData *>();
	const FText Refusal = GetFieldRefusal(GetSightOf(World, CharComp), CharComp->CurrentEP, NearestDistance);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	if (Team.IsEmpty() || !Team[0])
	{
		return LOCTEXT("NoKit", "There is nothing to read on that enemy.");
	}
	if (!Pawn->HasAuthority())
	{
		// TODO: co-op (D-103): a guest's use needs a server call to pay its EP; host only for now.
		return LOCTEXT("HostOnly", "Only the host can appraise for now.");
	}
	// shortcut: a fight that catches a neighbouring encounter too, or starts across a zone border, rolls another key or zone and so another kit (Q-572); roll with the fight's caught set when the map can know it.
	const FEncounterZoneInfo Zone = AEnemyZone::FindZoneAt(World, Nearest->GetOwner()->GetActorLocation());
	const FEnemyKitRollInput Input = EnemyKitRoll::MakeInput(TrialRun->GetActiveTrial(), Zone);
	const TArray<FRolledEnemyKit> Kits = EnemyKitRoll::RollTeam(Team, Input, TrialRun->GetRunSeed(), EnemyKitRoll::MakeEncounterKey({Nearest->GetEncounterId()}));
	if (!Kits.IsValidIndex(0))
	{
		return LOCTEXT("NoKitRolled", "There is nothing to read on that enemy.");
	}
	CharComp->ServerSpendEnergy(FIELD_EP_COST);
	if (UPartySessionSubsystem *PartySession = KitSightSubsystem<UPartySessionSubsystem>(World))
	{
		PartySession->SetMemberVitals(PartySession->GetMemberSlotOf(CharComp), CharComp->CurrentHP, CharComp->CurrentEP);
	}
	TrialRun->MarkKitTypeSeen(UPoolSubsystem::GetCharacterKey(Team[0]));
	// shortcut: the card shows the encounter's first enemy; a team's others are in the log until the card can page.
	const FEnemyKitCard Card = MakeCard(*Team[0], Kits[0], /*bFull=*/true);
	UE_LOG(LogWoR, Log, TEXT("[KitSight] %s read (%d EP): %s"), *GetNameSafe(Nearest->GetOwner()), FIELD_EP_COST, *WoRTrialPoolLook::GetKitCardString(Card));
	for (int32 Index = 1; Index < Team.Num() && Index < Kits.Num(); ++Index)
	{
		if (Team[Index])
		{
			UE_LOG(LogWoR, Log, TEXT("[KitSight]   also there: %s"), *WoRTrialPoolLook::GetKitCardString(MakeCard(*Team[Index], Kits[Index], /*bFull=*/true)));
		}
	}
	// S-48: the Appraise tag over the enemy (replaces the kit card); the whole team's kits, as the fight's drop roll (BattleGameMode FightUsed).
	const FAppraiseTag Tag = MakeAppraiseTag(*Team[0], Kits, Input);
	UE_LOG(LogWoR, Log, TEXT("[Appraise] %s"), *GetAppraiseTagString(Tag));
	UAppraiseTagWidget::Open(PC, Tag, Nearest->GetOwner());
	return FText::GetEmpty();
}

FString TrialKitSight::GetKitSightString(const UWorld *World)
{
	const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn *Pawn = PC ? PC->GetPawn() : nullptr;
	const UCharacterDataComponent *CharComp = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	const UTrialRunSubsystem *TrialRun = KitSightSubsystem<UTrialRunSubsystem>(World);
	return FString::Printf(TEXT("[KitSight] %s: %s%s; field use %d EP within %.0f cm; always on within %.0f cm; %d enemy type(s) seen this run"),
						   *GetNameSafe(Pawn), KitSightName(GetSightOf(World, CharComp)), GForcedKitSight != KIT_SIGHT_FROM_SKILLS ? TEXT(" (forced by wor.Trial.KitSight)") : TEXT(""),
						   TrialKitSight::FIELD_EP_COST, TrialKitSight::FIELD_RANGE, TrialKitSight::ALWAYS_ON_RANGE, TrialRun ? TrialRun->GetSeenKitTypeCount() : 0);
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GInspectEnemyCommand(
	TEXT("wor.Trial.InspectEnemy"),
	TEXT("PLACEHOLDER (B-572): use the kit-sight field variation on the nearest enemy on the trial map (the field key F / D-pad Down does the same, S-49)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		const FText Refusal = TrialKitSight::UseOnNearestEnemy(World ? World->GetFirstPlayerController() : nullptr);
		UE_CLOG(!Refusal.IsEmpty(), LogWoR, Display, TEXT("[KitSight] %s"), *Refusal.ToString());
	}));

static FAutoConsoleCommandWithWorld GPrintKitSightCommand(
	TEXT("wor.Trial.PrintKitSight"),
	TEXT("DEBUG (B-572): the kit-sight variation the player's character has, its cost and ranges, and how many enemy types were seen this run."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		UE_LOG(LogWoR, Display, TEXT("%s"), *TrialKitSight::GetKitSightString(World));
	}));
#endif

#undef LOCTEXT_NAMESPACE


#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/ScaleBox.h"
#include "Components/ProgressBar.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Infusion/InfusionVFXComponent.h"
#include "Skills/Definitions/AbilityData.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Combat/CombatConstants.h"
#include "HAL/IConsoleManager.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/PlayerBuild.h"
#include "Combat/Actions/ActionPipsText.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/TurnManager.h"
#include "Combat/CombatPlayerController.h"
#include "Combat/Tier/CombatTier.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/FCrystalAttachment.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Infusion/ElementColors.h"
#include "Inventory/InventoryComponent.h"
#include "Infusion/HybridSpellColors.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "UI/Combat/Battle/BattleCommandMenuWidget.h"
#include "UI/Combat/Battle/BattleHUDView.h"
#include "UI/Combat/Battle/BattleHUDWidget.h"
#include "UI/Combat/Battle/TurnHexWidget.h"
#include "Engine/Texture2D.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "WoRGameNames.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Save/SaveSubsystem.h"
#include "Misc/ScopeExit.h"

namespace
{
	constexpr int32 BATTLE_HUD_SETTLE_FRAMES = 3;
	constexpr int32 BATTLE_HUD_NUMBER_STEP_FRAMES = 5;  // test frames are 0.01 s; one damage-number step is 1/30 s
	constexpr float BATTLE_HUD_TEST_EFFECT_PERCENT = 20.0f;
	constexpr int32 BATTLE_HUD_TEST_EFFECT_TURNS = 2;
	constexpr int32 BATTLE_HUD_SPRING_HEAL = 6;          // S-149b
	constexpr int32 BATTLE_HUD_SPRING_EFFECT_ID = 149002;
	constexpr int32 BATTLE_HUD_TEST_EFFECT_STACKS = 3;
	constexpr int32 BATTLE_HUD_TEST_SHORT_LETTERS = 3;
	constexpr int32 BATTLE_HUD_HIT = 1;
	constexpr int32 BATTLE_HUD_NUMBER = 45;
	constexpr float BATTLE_HUD_WEAK = 1.5f;
	constexpr float BATTLE_HUD_BUILDUP = 20.0f;
	constexpr float BATTLE_HUD_CRACKED = 80.0f;
	constexpr int32 BATTLE_HUD_RING_NOW = 3;
	constexpr int32 BATTLE_HUD_RING_MAX = 5;
	constexpr int32 BATTLE_HUD_WEAPON_NOW = 2;
	constexpr int32 BATTLE_HUD_WEAPON_MAX = 4;
	constexpr int32 BATTLE_HUD_GEM_DURABILITY = 7;
	const FCrystalId BATTLE_HUD_GEM(ECrystalType::Garnet, EItemTier::F_Tier);
	constexpr int32 BATTLE_HUD_ONE_ACTION = 1;
	constexpr int32 BATTLE_HUD_GHOST_POOL = 200;
	constexpr int32 BATTLE_HUD_GHOST_ABILITY_EP = 40;
	constexpr int32 BATTLE_HUD_GHOST_LEVEL = 2;
	constexpr int32 BATTLE_HUD_MAX_SOURCE_PRESSES = 8;

	void BattleHUDAddLoadout(AActor *Actor)
	{
		ULoadoutComponent *Loadout = NewObject<ULoadoutComponent>(Actor);
		Actor->AddInstanceComponent(Loadout);
		Loadout->RegisterComponent();
	}

	int32 FindLabel(const TArray<FText> &Labels, const FString &Part)
	{
		return Labels.IndexOfByPredicate([&Part](const FText &Label) { return Label.ToString().Contains(Part); });
	}
}

BEGIN_DEFINE_SPEC(FBattleHUDSpec, "WoR.UI.BattleHUD",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	ACombatOrchestrator *Orchestrator = nullptr;
	UCombatCommandMenuSubsystem *Menu = nullptr;
	AActor *Hero = nullptr;
	AActor *Foe = nullptr;

	bool CreateTestWorld()
	{
		if (TestWorld)
		{
			return true;
		}
		TestWorld = MakeUnique<FWoRTestWorld>();
		return TestTrue(TEXT("Test world created"), TestWorld->Create());
	}

	bool StartDuel()
	{
		if (!CreateTestWorld())
		{
			return false;
		}
		Orchestrator = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
		Menu = TestWorld->GetSubsystem<UCombatCommandMenuSubsystem>();
		Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("Orchestrator, menu and combatants"), Orchestrator && Menu && Hero && Foe))
		{
			return false;
		}
		BattleHUDAddLoadout(Hero);
		BattleHUDAddLoadout(Foe);
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(BATTLE_HUD_SETTLE_FRAMES);
		return TestTrue(TEXT("Hero's menu is open on turn 1"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero);
	}
END_DEFINE_SPEC(FBattleHUDSpec)

void FBattleHUDSpec::Define()
{
	AfterEach([this]()
	{
		if (Menu)
		{
			Menu->ClearCombatOrchestrator();
			Menu->Close();
		}
		if (Orchestrator && Orchestrator->GetCombatState() != ECombatState::Idle)
		{
			Orchestrator->ForceEndCombat();
		}
		Orchestrator = nullptr;
		Menu = nullptr;
		Hero = Foe = nullptr;
		TestWorld.Reset();
	});

	Describe("the party card's show levels (B-503j, D-216)", [this]()
	{
		It("shows the name only in the hub", [this]()
		{
			const FBattleCardParts Parts = BattleHUDCard::GetParts(EBattleCardLevel::Hub, /*bParty=*/true);
			TestFalse(TEXT("no HP"), Parts.bHPBar || Parts.bHPLine);
			TestFalse(TEXT("no EP"), Parts.bEPLine);
			TestFalse(TEXT("no build-up"), Parts.bBuildupBar || Parts.bBuildupLine);
			TestFalse(TEXT("no fight parts"), Parts.bActions || Parts.bStatus);
			TestFalse(TEXT("fits the name (B-503k)"), Parts.bFixedWidth);
		});

		It("shows HP and EP in a trial, no build-up bar (D-216)", [this]()
		{
			const FBattleCardParts Parts = BattleHUDCard::GetParts(EBattleCardLevel::Trial, /*bParty=*/true);
			TestTrue(TEXT("HP bar and line"), Parts.bHPBar && Parts.bHPLine);
			TestTrue(TEXT("EP line"), Parts.bEPLine);
			TestFalse(TEXT("no build-up bar: battle only (it is always empty after a fight)"), Parts.bBuildupBar);
			TestFalse(TEXT("no fight parts"), Parts.bBuildupLine || Parts.bActions || Parts.bStatus);
			TestTrue(TEXT("the battle card's width"), Parts.bFixedWidth);
		});

		It("S-24: keeps every card's name on one line, shrinking a long one to fit, never wrapping or cutting it", [this]()
		{
			UWidgetTree *Tree = NewObject<UWidgetTree>(GetTransientPackage());
			for (const EBattleCardLevel Level : {EBattleCardLevel::Hub, EBattleCardLevel::Trial, EBattleCardLevel::Battle})
			{
				FBattleHUDCard Card;
				Card.bParty = true;
				BattleHUDCard::Build(Tree, Card, Level);
				const UScaleBox *Fit = Card.NameText ? Cast<UScaleBox>(Card.NameText->GetParent()) : nullptr;
				TestTrue(TEXT("the name sits in a shrink-only fit"), Fit && Fit->GetStretch() == EStretch::ScaleToFit &&
							 Fit->GetStretchDirection() == EStretchDirection::DownOnly);
				TestFalse(TEXT("and never wraps"), Card.NameText && Card.NameText->GetAutoWrapText());
			}
		});

		It("S-24: draws each effect as a badge, tinted buff or debuff, with its stacks or turns", [this]()
		{
			FActiveSkillEffect Debuff;
			Debuff.EffectType = ESkillEffectType::DefenseDebuff;
			Debuff.EffectValue = BATTLE_HUD_TEST_EFFECT_PERCENT;
			Debuff.RemainingTurns = BATTLE_HUD_TEST_EFFECT_TURNS;
			FActiveSkillEffect Buff;
			Buff.EffectType = ESkillEffectType::BodyBuff;
			Buff.EffectValue = BATTLE_HUD_TEST_EFFECT_PERCENT;
			Buff.bPermanent = true;
			Buff.bCanStack = true;
			Buff.CurrentStacks = BATTLE_HUD_TEST_EFFECT_STACKS;
			const TArray<FBattleEffectBadge> Badges = BattleHUDView::MakeEffectBadges({Debuff, Buff});
			if (!TestEqual(TEXT("one badge per effect"), Badges.Num(), 2)) return;
			TestTrue(TEXT("a debuff: its kind, the debuff tint, its turns"), Badges[0].Type == ESkillEffectType::DefenseDebuff && !Badges[0].bBuff &&
						 Badges[0].Count.ToString() == FString::FromInt(BATTLE_HUD_TEST_EFFECT_TURNS));
			TestTrue(TEXT("a stacking buff: the buff tint, its stacks"), Badges[1].bBuff &&
						 Badges[1].Count.ToString() == FString::Printf(TEXT("x%d"), BATTLE_HUD_TEST_EFFECT_STACKS));
			TestFalse(TEXT("a fallback chip for a kind with no icon"), Badges[0].ShortLabel.IsEmpty());
			TestTrue(TEXT("at most three letters"), Badges[0].ShortLabel.ToString().Len() <= BATTLE_HUD_TEST_SHORT_LETTERS);

			TArray<FActiveSkillEffect> Many;
			Many.Init(Debuff, BattleCardStyle::MaxEffectBadges + 1);
			TestEqual(TEXT("no more badges than the card has room for"), BattleHUDView::MakeEffectBadges(Many).Num(), BattleCardStyle::MaxEffectBadges);
		});

		It("shows everything in a battle, and an enemy its bars and statuses (Q-391)", [this]()
		{
			const FBattleCardParts Party = BattleHUDCard::GetParts(EBattleCardLevel::Battle, /*bParty=*/true);
			TestTrue(TEXT("a party card has every part"), Party.bHPBar && Party.bHPLine && Party.bEPLine && Party.bBuildupBar &&
															  Party.bBuildupLine);
			TestFalse(TEXT("but no action pips: they are on the command menu's tab (D-260)"), Party.bActions);
			TestTrue(TEXT("and its effect badges (S-24, Crown 2026-12-01; the names stay in Intel)"), Party.bStatus);
			const FBattleCardParts Enemy = BattleHUDCard::GetParts(EBattleCardLevel::Battle, /*bParty=*/false);
			TestTrue(TEXT("an enemy: the bars and statuses"), Enemy.bHPBar && Enemy.bBuildupBar && Enemy.bStatus);
			TestFalse(TEXT("an enemy: no numbers or actions"), Enemy.bHPLine || Enemy.bEPLine || Enemy.bBuildupLine || Enemy.bActions);
		});

		It("builds only its level's parts", [this]()
		{
			UWidgetTree *Tree = NewObject<UWidgetTree>(GetTransientPackage());
			for (const EBattleCardLevel Level : {EBattleCardLevel::Hub, EBattleCardLevel::Trial, EBattleCardLevel::Battle})
			{
				FBattleHUDCard Card;
				Card.bParty = true;
				TestNotNull(TEXT("a frame"), BattleHUDCard::Build(Tree, Card, Level));
				const FBattleCardParts Parts = BattleHUDCard::GetParts(Level, Card.bParty);
				TestNotNull(TEXT("the name"), Card.NameText.Get());
				TestEqual(TEXT("HP bar"), Card.HPBar != nullptr, Parts.bHPBar);
				TestEqual(TEXT("HP number (on the HP bar, B-503m)"), Card.HPText != nullptr, Parts.bHPLine);
				TestEqual(TEXT("EP bar (B-503m)"), Card.EPBar != nullptr, Parts.bEPLine);
				TestEqual(TEXT("EP number (on the EP bar)"), Card.EPText != nullptr, Parts.bEPLine);
				TestEqual(TEXT("build-up bar"), Card.BuildupBar != nullptr, Parts.bBuildupBar);
				TestEqual(TEXT("build-up line"), Card.BuildupText != nullptr, Parts.bBuildupLine);
				TestTrue(TEXT("no gear tooltip; the card lets the mouse through (B-598b)"),
						 Card.Frame->GetVisibility() == ESlateVisibility::HitTestInvisible && Card.Frame->GetToolTipText().IsEmpty() &&
							 !Card.Frame->GetToolTip());
				TestEqual(TEXT("actions"), Card.ActionsText != nullptr, Parts.bActions);
				TestEqual(TEXT("effect badges (S-24)"), Card.BadgeRow != nullptr && Card.BadgePlates.Num() == BattleCardStyle::MaxEffectBadges, Parts.bStatus);
				TestNull(TEXT("no effects text line (S-24)"), Card.StatusText.Get());
				BattleHUDCard::Push(Card);
			}
		});

		It("shows a fight's card compact or full, and leaves the hub and trial cards as built (B-436a)", [this]()
		{
			UWidgetTree *Tree = NewObject<UWidgetTree>(GetTransientPackage());
			FBattleHUDCard Card;
			Card.bParty = true;
			Card.DetailLine = FText::FromString(TEXT("Fire Refractor"));
			BattleHUDCard::Build(Tree, Card, EBattleCardLevel::Battle);
			if (!TestTrue(TEXT("a battle card keeps its width box and its EP row"), Card.WidthBox && Card.EPRow && Card.BuildupBar))
			{
				return;
			}
			TestTrue(TEXT("a party card shows effect badges, not a status line (S-24)"), Card.BadgeRow && !Card.StatusText);
			BattleHUDCard::Push(Card);
			BattleHUDCard::SetCompact(Card, true);
			TestEqual(TEXT("compact: the narrow width"), Card.WidthBox->GetWidthOverride(), BattleCardStyle::CompactCardWidth);
			TestTrue(TEXT("compact: the name, the HP bar and the build-up bar stay"),
					 Card.NameText->GetVisibility() != ESlateVisibility::Collapsed && Card.HPBar->GetVisibility() != ESlateVisibility::Collapsed &&
						 Card.BuildupBar->GetVisibility() != ESlateVisibility::Collapsed);
			TestTrue(TEXT("compact: the build-up number stays on its bar (D-257)"),
					 Card.BuildupText && Card.BuildupText->GetVisibility() != ESlateVisibility::Collapsed &&
						 Card.BuildupText->GetParent() && Card.BuildupText->GetParent() == Card.BuildupBar->GetParent());
			const UWidget *HiddenWhenCompact[] = {Card.DetailText.Get(), Card.EPRow.Get()};
			for (const UWidget *Hidden : HiddenWhenCompact)
			{
				TestTrue(TEXT("compact: the kind and EP are collapsed"),
						 Hidden && Hidden->GetVisibility() == ESlateVisibility::Collapsed);
			}
			TestNull(TEXT("no actions line on a fight card at all: the pips are on the menu's tab (D-260)"), Card.ActionsText.Get());

			BattleHUDCard::SetCompact(Card, false);
			TestEqual(TEXT("full: the card's width"), Card.WidthBox->GetWidthOverride(), BattleCardStyle::CardWidth);
			TestTrue(TEXT("full: the kind and EP are back"),
					 Card.DetailText->GetVisibility() == ESlateVisibility::HitTestInvisible && Card.EPRow->GetVisibility() == ESlateVisibility::HitTestInvisible);

			FBattleHUDCard NoEP;
			NoEP.bParty = true;
			NoEP.bShowEP = false;
			BattleHUDCard::Build(Tree, NoEP, EBattleCardLevel::Battle);
			BattleHUDCard::SetCompact(NoEP, false);
			TestTrue(TEXT("full: a card with no EP keeps its EP row collapsed"), NoEP.EPRow && NoEP.EPRow->GetVisibility() == ESlateVisibility::Collapsed);

			FBattleHUDCard HubCard;
			HubCard.bParty = true;
			BattleHUDCard::Build(Tree, HubCard, EBattleCardLevel::Hub);
			BattleHUDCard::Push(HubCard);
			TestTrue(TEXT("the hub's name-only card has no EP row and no fixed width"),
					 !HubCard.EPRow && HubCard.WidthBox && HubCard.WidthBox->GetWidthOverride() == 0.0f);
		});
	});

	Describe("the text helpers", [this]()
	{
		It("leads the turn strip with the current actor and numbers the rest on", [this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			if (!TestTrue(TEXT("Test world created"), TestWorld->Create()))
			{
				return;
			}
			AActor *Current = TestWorld->GetWorld()->SpawnActor<AActor>();
			AActor *Next = TestWorld->GetWorld()->SpawnActor<AActor>();
			const TArray<FBattleUpcomingTurn> Upcoming = {{Next, false}, {Current, true}, {Next, false}};
			const TArray<FBattleTurnSlot> Strip = BattleHUDView::MakeTurnStrip(Current, false, 4, Upcoming, 2);
			if (!TestEqual(TEXT("current + two upcoming"), Strip.Num(), 3))
			{
				return;
			}
			TestTrue(TEXT("slot 0 is the current actor"), Strip[0].bCurrent && Strip[0].Actor.Get() == Current);
			TestEqual(TEXT("slot 0 is turn 4"), Strip[0].TurnNumber, 4);
			TestTrue(TEXT("slot 1 is next, turn 5"), Strip[1].Actor.Get() == Next && Strip[1].TurnNumber == 5 && !Strip[1].bCurrent);
			TestTrue(TEXT("slot 2 keeps its bonus flag"), Strip[2].bBonus && Strip[2].TurnNumber == 6);
		});

		It("marks the turn an armed attack lands in amber, and words it over its user (S-88)", [this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			if (!TestTrue(TEXT("Test world created"), TestWorld->Create()))
			{
				return;
			}
			AActor *Ally = TestWorld->GetWorld()->SpawnActor<AActor>();
			AActor *Boss = TestWorld->GetWorld()->SpawnActor<AActor>();
			const TArray<FBattleUpcomingTurn> Upcoming = {{Boss, false}, {Boss, false, true}};
			const TArray<FBattleTurnSlot> Strip = BattleHUDView::MakeTurnStrip(Ally, false, 1, Upcoming, Upcoming.Num());
			if (!TestEqual(TEXT("current + two upcoming"), Strip.Num(), 3))
			{
				return;
			}
			TestTrue(TEXT("the Execution flag is kept"), !Strip[1].bExecution && Strip[2].bExecution);
			const TArray<FBattleTurnHex> Hexes = BattleHUDView::MakeTurnHexes(
				Strip, BattleHUDView::MAX_TURNS_SHOWN, [Ally](const AActor *Actor) { return Actor == Ally; }, [](const AActor *) { return nullptr; });
			if (!TestEqual(TEXT("three hexagons"), Hexes.Num(), 3))
			{
				return;
			}
			TestTrue(TEXT("a normal boss turn stays rose"), Hexes[1].Border.Equals(BattleHUDView::ENEMY_TURN_HEX_COLOUR));
			TestTrue(TEXT("the landing turn is amber"), Hexes[2].Border.Equals(BattleHUDView::EXECUTION_TURN_HEX_COLOUR));
			const FDamageNumberStyle Gathering = DamageNumberView::MakeGatheringStyle(FText::FromString(TEXT("Immolation")));
			TestEqual(TEXT("the word"), Gathering.Text.ToString(), FString(TEXT("Gathering Immolation")));
			TestTrue(TEXT("in the landing turn's colour"), Gathering.Colour.Equals(BattleHUDView::EXECUTION_TURN_HEX_COLOUR));
		});

		It("makes the turn order's hexagons: the current one large and violet, party cyan, enemies rose (B-590)", [this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			if (!TestTrue(TEXT("Test world created"), TestWorld->Create()))
			{
				return;
			}
			AActor *Ally = TestWorld->GetWorld()->SpawnActor<AActor>();
			AActor *Enemy = TestWorld->GetWorld()->SpawnActor<AActor>();
			const TArray<FBattleUpcomingTurn> Upcoming = {{Enemy, false}, {Ally, false}, {nullptr, false}, {Enemy, false}};
			const TArray<FBattleTurnSlot> Strip = BattleHUDView::MakeTurnStrip(Ally, false, 1, Upcoming, Upcoming.Num());
			const auto IsParty = [Ally](const AActor *Actor) { return Actor == Ally; };
			UTexture *EnemyFace = NewObject<UTexture2D>(GetTransientPackage());
			const auto FindFace = [Enemy, EnemyFace](const AActor *Actor) { return Actor == Enemy ? EnemyFace : nullptr; };

			const TArray<FBattleTurnHex> All = BattleHUDView::MakeTurnHexes(Strip, BattleHUDView::MAX_TURNS_SHOWN, IsParty, FindFace);
			if (!TestEqual(TEXT("the empty slot is skipped"), All.Num(), Strip.Num() - 1))
			{
				return;
			}
			TestTrue(TEXT("the current turn first"), All[0].bCurrent && All[0].Actor.Get() == Ally);
			TestEqual(TEXT("the current one is large"), All[0].Size, BattleHUDView::CURRENT_TURN_HEX_SIZE);
			TestTrue(TEXT("with the violet edge, even for the party"), All[0].Border.Equals(BattleHUDView::CURRENT_TURN_HEX_COLOUR));
			TestTrue(TEXT("an enemy next: small and rose"), !All[1].bCurrent && !All[1].bParty && All[1].Size == BattleHUDView::NEXT_TURN_HEX_SIZE &&
															   All[1].Border.Equals(BattleHUDView::ENEMY_TURN_HEX_COLOUR));
			TestTrue(TEXT("then the ally: cyan"), All[2].bParty && All[2].Border.Equals(BattleHUDView::PARTY_TURN_HEX_COLOUR));
			TestTrue(TEXT("a captured face fills its hexagon"), All[1].Portrait.Get() == EnemyFace);
			TestNull(TEXT("no capture: the placeholder"), All[2].Portrait.Get());
			TestEqual(TEXT("Turns shown cuts the strip, the current turn included"), BattleHUDView::MakeTurnHexes(Strip, 2, IsParty, FindFace).Num(), 2);
			TestEqual(TEXT("1: only the current turn"), BattleHUDView::MakeTurnHexes(Strip, BattleHUDView::MIN_TURNS_SHOWN, IsParty, FindFace).Num(), 1);
			TestNull(TEXT("no 3D model: no capture, so the placeholder"), TurnHexFace::Capture(Ally, GetTransientPackage(), FVector::ZeroVector, {Enemy}));
		});

		It("reads a saved Turns shown and draws a flat-topped hexagon in its box (B-590)", [this]()
		{
			TestEqual(TEXT("never saved: 6"), BattleHUDView::ReadTurnsShown(0), BattleHUDView::DEFAULT_TURNS_SHOWN);
			TestEqual(TEXT("3 stays"), BattleHUDView::ReadTurnsShown(3), 3);
			TestEqual(TEXT("above 6: 6"), BattleHUDView::ReadTurnsShown(BattleHUDView::MAX_TURNS_SHOWN + 1), BattleHUDView::MAX_TURNS_SHOWN);
			const float Size = BattleHUDView::NEXT_TURN_HEX_SIZE;
			const TArray<FVector2f> Corners = BattleHUDView::GetTurnHexCorners(Size);
			if (!TestEqual(TEXT("six corners"), Corners.Num(), 6))
			{
				return;
			}
			FBox2f Bounds(ForceInit);
			for (const FVector2f &Corner : Corners)
			{
				Bounds += Corner;
			}
			TestTrue(TEXT("it fills its box"), Bounds.Min.Equals(FVector2f::ZeroVector) && Bounds.Max.Equals(FVector2f(Size, Size)));
			TestTrue(TEXT("flat top: two corners on the top edge"), Corners[1].Y == 0.0f && Corners[2].Y == 0.0f);
			TestTrue(TEXT("points left and right at mid-height"), Corners[0].Equals(FVector2f(0.0f, Size * 0.5f)) && Corners[3].Equals(FVector2f(Size, Size * 0.5f)));
		});

		It("formats a pool and clamps its fraction", [this]()
		{
			TestEqual(TEXT("HP line"), BattleHUDView::FormatPool(BattleHUDView::GetHPLabel(), 12, 40).ToString(), FString(TEXT("HP 12 / 40")));
			TestEqual(TEXT("fraction"), BattleHUDView::PoolFraction(10, 40), 0.25f);
			TestEqual(TEXT("no max"), BattleHUDView::PoolFraction(10, 0), 0.0f);
			TestEqual(TEXT("over max"), BattleHUDView::PoolFraction(50, 40), 1.0f);
		});

		It("pulses only a living card under 30% HP (B-436b)", [this]()
		{
			TestTrue(TEXT("under 30%: low"), BattleHUDView::IsLowHP(true, BattleHUDView::LOW_HP_FRACTION - KINDA_SMALL_NUMBER));
			TestFalse(TEXT("at 30%: not low"), BattleHUDView::IsLowHP(true, BattleHUDView::LOW_HP_FRACTION));
			TestFalse(TEXT("downed: never low"), BattleHUDView::IsLowHP(false, 0.0f));

			const double Period = BattleHUDView::LOW_HP_PULSE_PERIOD_SECONDS;
			TestEqual(TEXT("full at the start"), BattleHUDView::GetLowHPPulseOpacity(0.0), 1.0f, KINDA_SMALL_NUMBER);
			TestEqual(TEXT("dimmest half-way"), BattleHUDView::GetLowHPPulseOpacity(Period * 0.5), BattleHUDView::LOW_HP_PULSE_MIN_OPACITY, KINDA_SMALL_NUMBER);
			TestEqual(TEXT("full again each period"), BattleHUDView::GetLowHPPulseOpacity(Period * 3.0), 1.0f, KINDA_SMALL_NUMBER);
			const float Between = BattleHUDView::GetLowHPPulseOpacity(Period * 0.25);
			TestTrue(TEXT("in between, between"), Between > BattleHUDView::LOW_HP_PULSE_MIN_OPACITY && Between < 1.0f);
		});

		It("shows a Broken Darkness absorb line and its overload (B-391b)", [this]()
		{
			TestEqual(TEXT("absorb line reads EP, not Barrier (S-17)"), BattleHUDView::FormatAbsorbLine(80, 100).ToString(), FString(TEXT("EP 80 / 100")));
			TestFalse(TEXT("at max: not overloaded"), BattleHUDView::IsOverloaded(100, 100));
			TestTrue(TEXT("past max: overloaded"), BattleHUDView::IsOverloaded(115, 100));
			const FString Over = BattleHUDView::FormatAbsorbLine(130, 100).ToString();
			TestTrue(TEXT("overload line"), Over.StartsWith(TEXT("EP 130 / 100 (+")) && Over.Contains(TEXT("130")));
			TestTrue(TEXT("white below"), BattleHUDView::GetOverloadColour(80, 100).Equals(FLinearColor::White));
			TestTrue(TEXT("yellow just past"), BattleHUDView::GetOverloadColour(105, 100).Equals(FLinearColor::Yellow));
			TestTrue(TEXT("red near the cap"), BattleHUDView::GetOverloadColour(125, 100).Equals(FLinearColor::Red));
			TestFalse(TEXT("no max: never overloaded"), BattleHUDView::IsOverloaded(5, 0));
		});

		It("shows a status chip's turns and stacks, and none for a permanent single", [this]()
		{
			FActiveSkillEffect Timed;
			Timed.EffectType = ESkillEffectType::Stun;
			Timed.RemainingTurns = 2;
			const FString Name = WoRGameNames::GetSkillEffectTypeName(ESkillEffectType::Stun).ToString();
			TestEqual(TEXT("turns"), BattleHUDView::MakeStatusChip(Timed).ToString(), Name + TEXT(" 2"));

			FActiveSkillEffect Stacked = Timed;
			Stacked.bPermanent = true;
			Stacked.bCanStack = true;
			Stacked.CurrentStacks = 3;
			TestEqual(TEXT("stacks"), BattleHUDView::MakeStatusChip(Stacked).ToString(), Name + TEXT(" x3"));

			FActiveSkillEffect Plain = Stacked;
			Plain.CurrentStacks = 1;
			TestEqual(TEXT("name only"), BattleHUDView::MakeStatusChip(Plain).ToString(), Name);
			TestTrue(TEXT("no statuses, no chips"), BattleHUDView::JoinStatusChips({}).IsEmpty());
		});

		It("fills the buildup bar, cracks it past half and tints it as the old panel (B-391c)", [this]()
		{
			TestEqual(TEXT("fraction"), BattleHUDView::BuildupFraction(40.0f, 100.0f), 0.4f);
			TestEqual(TEXT("over the cap"), BattleHUDView::BuildupFraction(150.0f, 100.0f), 1.0f);
			TestEqual(TEXT("no cap"), BattleHUDView::BuildupFraction(5.0f, 0.0f), 0.0f);

			const TArray<float> Cracks = BattleHUDView::GetCrackPositions();
			if (!TestEqual(TEXT("one position per crack"), Cracks.Num(), BattleHUDView::CRACK_COUNT))
			{
				return;
			}
			TestEqual(TEXT("the first crack at the start"), Cracks[0], BattleHUDView::CRACK_START_FRACTION);
			for (int32 Index = 1; Index < Cracks.Num(); ++Index)
			{
				TestTrue(TEXT("cracks run toward the cap"), Cracks[Index] > Cracks[Index - 1] && Cracks[Index] < 1.0f);
			}
			TestEqual(TEXT("clean below half"), BattleHUDView::CountCracksShown(0.49f), 0);
			TestEqual(TEXT("the first at half"), BattleHUDView::CountCracksShown(0.5f), 1);
			TestEqual(TEXT("three at 80%"), BattleHUDView::CountCracksShown(0.8f), 3);
			TestEqual(TEXT("all at the cap"), BattleHUDView::CountCracksShown(1.0f), BattleHUDView::CRACK_COUNT);

			TestEqual(TEXT("line"), BattleHUDView::FormatBuildupLine(40.7f, 100.0f).ToString(), FString(TEXT("40/100")));
			TestTrue(TEXT("element colour"), BattleHUDView::GetBuildupColour(ESpellElement::Fire, false)
												 .Equals(ElementColors::GetColorForElement(ESpellElement::Fire)));
			TestTrue(TEXT("a Broken Darkness attacker darkens it"), BattleHUDView::GetBuildupColour(ESpellElement::Fire, true)
																		.Equals(UHybridSpellColors::GetHybridSpellColors(ESpellElement::Fire).BlendedColor));
			TestTrue(TEXT("physical stays neutral, even from Broken Darkness"), BattleHUDView::GetBuildupColour(ESpellElement::None, true)
																					.Equals(ElementColors::GetColorForElement(ESpellElement::None)));
		});

		It("names a party card's gear (B-391c)", [this]()
		{
			FBattleGearNames Gear;
			Gear.LoadoutName = TEXT("Main");
			Gear.WeaponName = TEXT("Iron Sword");
			Gear.RingName = TEXT("Ember Ring");
			TestEqual(TEXT("weapon and ring"), BattleHUDView::FormatGearLine(Gear).ToString(), FString(TEXT("Iron Sword · Ember Ring")));
			Gear.RingName.Reset();
			TestEqual(TEXT("weapon alone"), BattleHUDView::FormatGearLine(Gear).ToString(), FString(TEXT("Iron Sword")));
			TestTrue(TEXT("no gear, no line"), BattleHUDView::FormatGearLine(FBattleGearNames()).IsEmpty());
			TestTrue(TEXT("no actor, no gear"), BattleHUDView::ReadGearNames(nullptr).WeaponName.IsEmpty());
		});

		It("writes the durability header by the old header's slot rule (B-391c)", [this]()
		{
			TestEqual(TEXT("nothing to wear: no lines"), BattleHUDView::MakeDurabilityLines(FBattleDurability()).Num(), 0);
			TestEqual(TEXT("no actor: no lines"), BattleHUDView::MakeDurabilityLines(BattleHUDView::ReadDurability(nullptr)).Num(), 0);

			FBattleDurability Both;
			Both.bHasRing = true;
			Both.RingCurrent = BATTLE_HUD_RING_NOW;
			Both.RingMax = BATTLE_HUD_RING_MAX;
			Both.bHasWeapon = true;
			Both.WeaponCurrent = BATTLE_HUD_WEAPON_NOW;
			Both.WeaponMax = BATTLE_HUD_WEAPON_MAX;
			const TArray<FText> Lines = BattleHUDView::MakeDurabilityLines(Both);
			if (TestEqual(TEXT("ring and weapon: two lines"), Lines.Num(), 2))
			{
				TestEqual(TEXT("the ring first, its current value only (B-644)"), Lines[0].ToString(), FString(TEXT("AD 3")));
				TestEqual(TEXT("then the weapon"), Lines[1].ToString(), FString(TEXT("WD 2")));
			}
			FBattleDurability WeaponOnly = Both;
			WeaponOnly.bHasRing = false;
			const TArray<FText> Weapon = BattleHUDView::MakeDurabilityLines(WeaponOnly);
			TestTrue(TEXT("weapon alone takes the first line"), Weapon.Num() == 1 && Weapon[0].ToString() == TEXT("WD 2"));
		});

		It("reads Negated only for a hit Broken Darkness took fully (B-391c, Q-391c)", [this]()
		{
			FCombatHitShown Nothing;
			Nothing.DamageType = EWoRDamageType::Fire;
			TestTrue(TEXT("0 on Broken Darkness"), DamageNumberView::IsNegatedHit(Nothing, /*bTargetBrokenDarkness=*/true));
			TestFalse(TEXT("0 on anyone else"), DamageNumberView::IsNegatedHit(Nothing, false));
			FCombatHitShown Landed = Nothing;
			Landed.Amount = BATTLE_HUD_NUMBER;
			TestFalse(TEXT("a hit that took HP"), DamageNumberView::IsNegatedHit(Landed, true));
			FCombatHitShown Heal = Nothing;
			Heal.bHeal = true;
			TestFalse(TEXT("a heal"), DamageNumberView::IsNegatedHit(Heal, true));
			FCombatHitShown Immune = Nothing;
			Immune.ElementMultiplier = DamageNumberView::IMMUNE_MULTIPLIER;
			TestFalse(TEXT("immune keeps its grey number"), DamageNumberView::IsNegatedHit(Immune, true));

			const FDamageNumberStyle Style = DamageNumberView::MakeNegatedStyle(Nothing);
			TestTrue(TEXT("the Negated tier"), Style.Tier == EDamageNumberTier::Negated);
			TestEqual(TEXT("the word"), Style.Text.ToString(), DamageNumberView::GetNegatedLabel().ToString());
			TestTrue(TEXT("in the hit's colour"), Style.Colour.Equals(DamageNumberView::GetDamageTypeColour(EWoRDamageType::Fire)));
		});

		It("gives each menu key to the row it presses, as PressMenuKey does", [this]()
		{
			// D-258
			const TArray<EPieMenuCategory> Rows = {EPieMenuCategory::Attack, EPieMenuCategory::Skills, EPieMenuCategory::Items,
												   EPieMenuCategory::Defend, EPieMenuCategory::Back};
			const TArray<FCombatMenuKey> &Keys = ACombatPlayerController::GetMenuKeys();
			const auto KeyCategory = [&Keys](int32 KeyIndex)
			{ return Keys.IsValidIndex(KeyIndex) ? Keys[KeyIndex].Category : EPieMenuCategory::None; };

			const TArray<int32> Main = BattleHUDView::AssignMenuKeys(Rows, {true, true, false, true, true}, /*bAtMainMenu=*/true);
			TestTrue(TEXT("Attack row: Attack key"), KeyCategory(Main[0]) == EPieMenuCategory::Attack);
			TestTrue(TEXT("Skills row: Skills key"), KeyCategory(Main[1]) == EPieMenuCategory::Skills);
			TestEqual(TEXT("greyed Items row: no key"), Main[2], INDEX_NONE);
			if (TestTrue(TEXT("Defend row: Defend key"), KeyCategory(Main[3]) == EPieMenuCategory::Defend))
			{
				TestTrue(TEXT("B-627: Defend is on R"), Keys[Main[3]].Keyboard == EKeys::R);
			}
			const TArray<int32> WithEndTurn = BattleHUDView::AssignMenuKeys({EPieMenuCategory::EndTurn}, {true}, /*bAtMainMenu=*/true);
			if (TestTrue(TEXT("B-627: the End Turn hint has a key"), KeyCategory(WithEndTurn[0]) == EPieMenuCategory::EndTurn))
			{
				TestTrue(TEXT("B-627: G, D-pad Left on a pad"), Keys[WithEndTurn[0]].Keyboard == EKeys::G && Keys[WithEndTurn[0]].Gamepad == EKeys::Gamepad_DPad_Left);
			}

			const TArray<int32> Sub = BattleHUDView::AssignMenuKeys(Rows, {true, true, true, true, true}, /*bAtMainMenu=*/false);
			TestEqual(TEXT("off the main menu: no Attack key"), Sub[0], INDEX_NONE);
			TestEqual(TEXT("off the main menu: no Items key"), Sub[2], INDEX_NONE);
			TestEqual(TEXT("off the main menu: no Defend key (D-258c: RB is the infusion level there)"), Sub[3], INDEX_NONE);
			if (TestTrue(TEXT("Back row: a Back key"), Keys.IsValidIndex(Sub[4]) && KeyCategory(Sub[4]) == EPieMenuCategory::Back))
			{
				TestTrue(TEXT("the first Back key shows: Backspace, not Esc"), Keys[Sub[4]].Keyboard == EKeys::BackSpace);
			}
		});
	});

	Describe("the widgets on a duel", [this]()
	{
		It("names a party card without its tier and marks it low under 30% HP (B-436b)", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
			if (!TestTrue(TEXT("battle HUD widget and the hero's data"), HUD && HeroData))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			if (!TestTrue(TEXT("two cards, the party's first"), HUD->GetCards().Num() == 2 && HUD->GetCards()[0].bParty))
			{
				HUD->Teardown();
				return;
			}
			TestFalse(TEXT("S-25: the test hero holds no weapon (a Refractor on innate spells)"), HeroData->HasUsableEPTarget());
			TestTrue(TEXT("S-25: its party card still shows EP (S-24: EP on every party card)"), HUD->GetCards()[0].bShowEP);
			TestFalse(TEXT("S-25: an enemy card shows no EP"), HUD->GetCards()[1].bShowEP);
			const FString Name = HUD->GetCards()[0].Name.ToString();
			const FString WithTier = FString::Printf(TEXT("%s (%s)"), *Name, *WoRGameNames::GetTierLetter(WoRCombatTier::GetCombatTier(Hero)).ToString());
			TestTrue(TEXT("wor.UI.Print names the hero"), HUD->GetBattleHUDString().Contains(TEXT("party ") + Name));
			TestFalse(TEXT("no tier letter beside the name"), HUD->GetBattleHUDString().Contains(WithTier));
			TestFalse(TEXT("full HP: not low"), HUD->GetCards()[0].bLowHP);

			int32 LowHP = FMath::FloorToInt(HeroData->MaxHP * BattleHUDView::LOW_HP_FRACTION);
			while (LowHP > 0 && !BattleHUDView::IsLowHP(true, BattleHUDView::PoolFraction(LowHP, HeroData->MaxHP)))
			{
				--LowHP;
			}
			if (TestTrue(TEXT("the hero has HP to be under 30% and alive"), LowHP >= 1))
			{
				HeroData->ServerSetHP(LowHP);
				TestTrue(TEXT("the card is low"), HeroData->bIsAlive && HUD->GetCards()[0].bLowHP);
				TestTrue(TEXT("wor.UI.Print says it pulses"), HUD->GetBattleHUDString().Contains(TEXT("low HP, pulsing")));
				HeroData->ServerSetHP(HeroData->MaxHP);
				TestFalse(TEXT("healed: not low"), HUD->GetCards()[0].bLowHP);
				HeroData->ServerSetHP(0);
				TestFalse(TEXT("downed: dimmed, never low"), !HeroData->bIsAlive && HUD->GetCards()[0].bLowHP);
				TestFalse(TEXT("downed: no pulse in wor.UI.Print"), HUD->GetBattleHUDString().Contains(TEXT("low HP, pulsing")));
			}
			HUD->Teardown();
		});

		It("updates a card's HP line when its character is hit", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("battle HUD widget"), HUD))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			const UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
			if (!TestTrue(TEXT("two cards, a party card first, with HP to lose"), HUD->GetCards().Num() == 2 && HUD->GetCards()[0].bParty &&
																					  HeroData && HeroData->CurrentHP > BATTLE_HUD_HIT))
			{
				HUD->Teardown();
				return;
			}
			TestEqual(TEXT("seeded HP line"), HUD->GetCards()[0].HPLine.ToString(),
					  BattleHUDView::FormatPool(BattleHUDView::GetHPLabel(), HeroData->CurrentHP, HeroData->MaxHP).ToString());
			TestEqual(TEXT("B-503m: the EP bar's fill"), HUD->GetCards()[0].EPFraction,
					  BattleHUDView::PoolFraction(HeroData->CurrentEP, HeroData->MaxEP));

			Hero->FindComponentByClass<UCharacterDataComponent>()->ServerTakeDamage(BATTLE_HUD_HIT);
			TestEqual(TEXT("HP line after the hit"), HUD->GetCards()[0].HPLine.ToString(),
					  BattleHUDView::FormatPool(BattleHUDView::GetHPLabel(), HeroData->CurrentHP, HeroData->MaxHP).ToString());

			const AActor *Acting = Orchestrator->GetCurrentActor();
			TestTrue(TEXT("the turn strip leads with the acting character"),
					 !HUD->GetTurnLines().IsEmpty() && HUD->GetTurnLines()[0].ToString().Contains(BattleHUDView::GetCombatantName(Acting).ToString()));
			TestTrue(TEXT("the acting card is marked"), HUD->GetCards()[0].bActing == (Acting == Hero));
			TestTrue(TEXT("the hexagons lead with the acting character"),
					 !HUD->GetTurnHexes().IsEmpty() && HUD->GetTurnHexes()[0].bCurrent && HUD->GetTurnHexes()[0].Actor.Get() == Acting);
			TestFalse(TEXT("a row by default"), HUD->IsTurnOrderColumn());
			if (USaveSubsystem *Save = TestWorld->GetSubsystem<USaveSubsystem>(); TestNotNull(TEXT("save"), Save))
			{
				Save->SetTurnsShown(BattleHUDView::MIN_TURNS_SHOWN);
				Save->SetTurnOrderColumn(true);
				if (UBattleHUDWidget *Set = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass()); TestNotNull(TEXT("a second HUD"), Set))
				{
					Set->Initialise({Hero}, {Foe});
					TestEqual(TEXT("Turns shown 1: the current turn alone"), Set->GetTurnHexes().Num(), 1);
					TestTrue(TEXT("the column layout"), Set->IsTurnOrderColumn());
					TestTrue(TEXT("the print names the layout"), Set->GetBattleHUDString().Contains(TEXT("turn order: column, 1 hexagons")));
					Set->Teardown();
				}
				Save->SetTurnsShown(BattleHUDView::DEFAULT_TURNS_SHOWN);
				Save->SetTurnOrderColumn(false);
			}

			HUD->SetStatusPanelOpen(true);
			TestTrue(TEXT("the status panel names every combatant"),
					 HUD->GetStatusPanelText().ToString().Contains(HUD->GetCards()[1].Name.ToString()));
			HUD->Teardown();
		});

		It("keeps Spirit and Body off a fight's card and shows them in Intel on a card click (D-254, D-261)", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UPackage *Package = GetTransientPackage();
			UCharacterData *PlayerData = NewObject<UCharacterData>(
				Package, MakeUniqueObjectName(Package, UCharacterData::StaticClass(), *(FString(WoRPlayerBuild::BUILT_NAME) + TEXT("_InspectSpec"))));
			PlayerData->CharacterClass = ECharacterClass::Caster;
			PlayerData->InnateElement = ESpellElement::Fire;
			AActor *Player = TestWorld->SpawnCombatant(PlayerData);
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			UCharacterDataComponent *PlayerComp = Player ? Player->FindComponentByClass<UCharacterDataComponent>() : nullptr;
			if (!TestNotNull(TEXT("a player character"), PlayerComp) || !TestNotNull(TEXT("battle HUD widget"), HUD))
			{
				return;
			}
			constexpr int32 PLAYER_CARD = 0;
			constexpr int32 HERO_CARD = 1;
			constexpr int32 FOE_CARD = 2;
			HUD->Initialise({Player, Hero}, {Foe});
			const FString Identity = WoRPlayerBuild::GetDetailLine(PlayerData, PlayerComp->PartyMemberId, TestWorld->GetWorld()).ToString();
			TestTrue(TEXT("the character has identity lines to show"), Identity.StartsWith(TEXT("Spirit of")));
			TestTrue(TEXT("no identity lines on the fight's card"), HUD->GetCards()[PLAYER_CARD].DetailLine.IsEmpty());
			TestFalse(TEXT("closed to start"), HUD->IsIntelOpen() || HUD->IsStatusPanelOpen());

			// D-261, D-254
			HUD->InspectCard(PLAYER_CARD);
			const auto OpenPage = [HUD]() -> const FBattleIntelPage & { return HUD->GetIntelPages()[HUD->GetIntelTab()]; };
			if (!TestTrue(TEXT("a card click opens Intel on that character"), HUD->IsIntelOpen() && !HUD->IsStatusPanelOpen() &&
																				   HUD->GetIntelPages().IsValidIndex(HUD->GetIntelTab()) &&
																				   OpenPage().Actor.Get() == Player))
			{
				return;
			}
			TestTrue(TEXT("Intel names the character and holds its Spirit / Body lines"),
					 OpenPage().Heading.EqualTo(HUD->GetCards()[PLAYER_CARD].Name) && OpenPage().Subline.ToString() == Identity);
			TestEqual(TEXT("Intel holds the full actions line: pips, Max and the action-point progress (D-259)"), OpenPage().ActionsLine.ToString(),
					  ActionPipsText::MakeActionsLine(PlayerComp->CurrentActions, PlayerComp->GetMaxActions(),
													  PlayerComp->GetActionPointProgress(), PlayerComp->SkillsUsedThisTurn).ToString());
			TestTrue(TEXT("Intel shows no effects"), OpenPage().Effects.IsEmpty());
			TestTrue(TEXT("wor.UI.Print shows the open Intel page"), HUD->GetBattleHUDString().Contains(TEXT("intel tab")));

			PlayerComp->GainActions(PlayerComp->GetMaxActions() + BATTLE_HUD_ONE_ACTION, /*bMayPassMax=*/true);
			if (TestTrue(TEXT("the bank is above Max"), PlayerComp->CurrentActions > PlayerComp->GetMaxActions()))
			{
				TestEqual(TEXT("the open Intel page follows the bank"), OpenPage().ActionsLine.ToString(),
						  ActionPipsText::MakeActionsLine(PlayerComp->CurrentActions, PlayerComp->GetMaxActions(), PlayerComp->GetActionPointProgress(),
														  PlayerComp->SkillsUsedThisTurn).ToString());
				TestTrue(TEXT("and warns that bonus actions are lost at turn end"), OpenPage().ActionsLine.ToString().Contains(TEXT("lost at turn end")));
				TestEqual(TEXT("the short line has the bonus as ◆ pips, with no warning text (D-259; drawn on the menu's tab since D-260)"), HUD->GetCards()[PLAYER_CARD].ActionsLine.ToString(),
						  ActionPipsText::MakeCardActionsLine(PlayerComp->CurrentActions, PlayerComp->GetMaxActions(), PlayerComp->SkillsUsedThisTurn).ToString());
				TestTrue(TEXT("a ◆ on the card"), HUD->GetCards()[PLAYER_CARD].ActionsLine.ToString().Contains(TEXT("◆")));
			}

			HUD->InspectCard(HERO_CARD);
			TestTrue(TEXT("another card switches to its tab"), HUD->IsIntelOpen() && OpenPage().Actor.Get() == Hero);
			HUD->InspectCard(FOE_CARD);
			TestTrue(TEXT("an enemy card opens its own tab now (D-261)"), HUD->IsIntelOpen() && OpenPage().bEnemy && OpenPage().Actor.Get() == Foe);
			HUD->InspectCard(HERO_CARD);
			HUD->InspectCard(HERO_CARD);
			TestFalse(TEXT("the same card again closes Intel"), HUD->IsIntelOpen() || HUD->IsStatusPanelOpen());
			HUD->Teardown();
		});

		It("features the party member acting, keeps it through an enemy's turn, and never an enemy card (B-436a)", [this]()
		{
			USaveSubsystem *Save = CreateTestWorld() ? TestWorld->GetSubsystem<USaveSubsystem>() : nullptr;
			if (!TestNotNull(TEXT("the save"), Save))
			{
				return;
			}
			const bool bHiddenBefore = Save->IsEndTurnButtonHidden();
			ON_SCOPE_EXIT { Save->SetEndTurnButtonHidden(bHiddenBefore); };
			Save->SetEndTurnButtonHidden(false);
			if (!StartDuel())
			{
				return;
			}
			AActor *Bystander = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("a second party member"), Bystander) || !TestNotNull(TEXT("battle HUD widget"), HUD))
			{
				return;
			}
			constexpr int32 HERO_CARD = 1;
			HUD->Initialise({Bystander, Hero}, {Foe});
			TestEqual(TEXT("Hero is acting: Hero's card is featured, not the first card"), HUD->GetFeaturedCardIndex(), HERO_CARD);
			TestTrue(TEXT("wor.UI.Print marks the featured card"), HUD->GetBattleHUDString().Contains(TEXT("featured (menu above)")));
			// S-24 (Crown): every party card full and in party order, whoever acts
			const auto CardLeft = [HUD](int32 Index)
			{
				const UBorder *Frame = HUD->GetCards()[Index].Frame;
				const UOverlaySlot *CardSlot = Frame ? Cast<UOverlaySlot>(Frame->Slot) : nullptr;
				return CardSlot ? CardSlot->GetPadding().Left : -1.0f;
			};
			const TSharedRef<SWidget> Built = HUD->TakeWidget();
			const auto IsFullWidth = [HUD](int32 Index)
			{
				const USizeBox *WidthBox = HUD->GetCards()[Index].WidthBox;
				return WidthBox && WidthBox->GetWidthOverride() == BattleCardStyle::CardWidth;
			};
			const float BystanderLeft = CardLeft(0);
			const float HeroLeft = CardLeft(HERO_CARD);
			TestTrue(TEXT("both cards full width, Bystander first, Hero after it"),
					 IsFullWidth(0) && IsFullWidth(HERO_CARD) && BystanderLeft == 0.0f && HeroLeft > BystanderLeft);

			UBattleCommandMenuWidget *MenuWidget = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
			if (TestNotNull(TEXT("command menu widget"), MenuWidget))
			{
				MenuWidget->Initialise();
				const int32 EndTurnRow = FindLabel(MenuWidget->GetRowLabels(), WoRGameNames::GetEndTurnVerb().ToString());
				if (TestTrue(TEXT("an End Turn row"), EndTurnRow != INDEX_NONE))
				{
					MenuWidget->PressRow(EndTurnRow);
					TestTrue(TEXT("it is Foe's turn"), Orchestrator->GetCurrentActor() == Foe);
					TestFalse(TEXT("Hero's card is no longer marked acting"), HUD->GetCards()[HERO_CARD].bActing);
					TestEqual(TEXT("Hero's card stays featured through the enemy's turn"), HUD->GetFeaturedCardIndex(), HERO_CARD);
					TestTrue(TEXT("no card moved on the turn change"), CardLeft(0) == BystanderLeft && CardLeft(HERO_CARD) == HeroLeft);
				}
				MenuWidget->Teardown();
			}
			HUD->Teardown();

			UBattleHUDWidget *NoActorYet = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (TestNotNull(TEXT("a HUD whose party has not acted"), NoActorYet))
			{
				NoActorYet->Initialise({Bystander}, {Foe});
				TestEqual(TEXT("no party member has acted: the first party card is featured"), NoActorYet->GetFeaturedCardIndex(), 0);
				NoActorYet->Teardown();
			}
			UBattleHUDWidget *EnemiesOnly = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (TestNotNull(TEXT("a HUD with no party"), EnemiesOnly))
			{
				EnemiesOnly->Initialise({}, {Foe});
				TestEqual(TEXT("no party card: nothing featured"), EnemiesOnly->GetFeaturedCardIndex(), static_cast<int32>(INDEX_NONE));
				EnemiesOnly->Teardown();
			}
			const FVector2D MenuOffset = UBattleHUDWidget::GetCommandMenuOffset();
			TestTrue(TEXT("the command menu sits in from the left edge and above the bottom"), MenuOffset.X > 0.0f && MenuOffset.Y < 0.0f);
		});

		It("S-121: floats Again over a fighter whose turn follows its own (first strike, a bonus turn), not over a new fighter", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("battle HUD widget"), HUD))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			const FString AgainWord = DamageNumberView::MakeAgainStyle().Text.ToString();
			const auto CountAgain = [HUD, &AgainWord](const AActor *Over)
			{
				return HUD->GetDamageNumbers().FilterByPredicate([Over, &AgainWord](const FBattleDamageNumber &Number)
																 { return Number.bLive && Number.Target.Get() == Over && Number.Style.Text.ToString() == AgainWord; })
					.Num();
			};
			TestEqual(TEXT("the word"), AgainWord, FString(TEXT("Again")));
			TestTrue(TEXT("in the current turn's violet"), DamageNumberView::MakeAgainStyle().Colour.Equals(BattleHUDView::CURRENT_TURN_HEX_COLOUR));
			HUD->NoteTurnStart(Foe);
			HUD->NoteTurnStart(Hero);
			TestEqual(TEXT("a turn after another fighter's: no word"), CountAgain(Hero), 0);
			HUD->NoteTurnStart(Hero);
			TestEqual(TEXT("the hero's turn right after its own (the opening round, then round 1): Again"), CountAgain(Hero), 1);
			{
				// S-123: the hero may still be on its way home when Again appears; the word goes with it
				if (!Hero->GetRootComponent())  // test fighters are bare actors: no root, nothing to move
				{
					USceneComponent *Root = NewObject<USceneComponent>(Hero);
					Hero->SetRootComponent(Root);
					Root->RegisterComponent();
				}
				const FVector HomeSlot(-400.0f, 250.0f, 0.0f);
				Hero->SetActorLocation(HomeSlot);
				TestWorld->Tick(BATTLE_HUD_NUMBER_STEP_FRAMES);
				const FBattleDamageNumber *Again = HUD->GetDamageNumbers().FindByPredicate([&AgainWord](const FBattleDamageNumber &Number)
																						   { return Number.bLive && Number.Style.Text.ToString() == AgainWord; });
				if (TestNotNull(TEXT("Again still showing"), Again))
				{
					TestTrue(TEXT("Again moved with the hero to its slot"), FVector::Dist2D(Again->WorldPoint, HomeSlot) < UE_KINDA_SMALL_NUMBER);
				}
			}
			HUD->NoteTurnStart(Foe);
			TestEqual(TEXT("the foe's turn after the hero's: no word over the foe"), CountAgain(Foe), 0);
			HUD->Teardown();
		});

		It("S-121: a real repeat turn (a bonus turn, as first strike's opening round) floats Again once, through the HUD's turn binding", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UTurnManager *TurnManager = TestWorld->GetSubsystem<UTurnManager>();
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("turn manager"), TurnManager) || !TestNotNull(TEXT("battle HUD widget"), HUD))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			const FString AgainWord = DamageNumberView::MakeAgainStyle().Text.ToString();
			const auto CountAgain = [HUD, &AgainWord]()
			{
				return HUD->GetDamageNumbers().FilterByPredicate([&AgainWord](const FBattleDamageNumber &Number)
																 { return Number.bLive && Number.Style.Text.ToString() == AgainWord; })
					.Num();
			};
			FAction EndTurn;
			EndTurn.ActionType = EActionType::EndTurn;
			TurnManager->GrantBonusTurn(Hero);
			Orchestrator->SubmitActionAsync(EndTurn);
			TestWorld->Tick(BATTLE_HUD_SETTLE_FRAMES);
			if (!TestTrue(TEXT("the hero's bonus turn is next"), Orchestrator->GetCurrentActor() == Hero))
			{
				HUD->Teardown();
				return;
			}
			TestEqual(TEXT("one Again for the hero's repeat turn"), CountAgain(), 1);
			Orchestrator->SubmitActionAsync(EndTurn);
			TestWorld->Tick(BATTLE_HUD_SETTLE_FRAMES);
			TestTrue(TEXT("then the foe's turn"), Orchestrator->GetCurrentActor() == Foe);
			TestEqual(TEXT("no second Again"), CountAgain(), 1);
			HUD->Teardown();
		});

		It("S-149b, S-149c: floats a fight effect's name over the fighter it lands on, again on a re-cast, not a permanent gear effect's", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
			if (!TestNotNull(TEXT("effect manager"), Effects))
			{
				return;
			}
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("battle HUD widget"), HUD))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			const FString SpringName = TEXT("Healing Spring");
			const auto NameFloats = [HUD](const FString &Name)
			{
				return HUD->GetDamageNumbers().ContainsByPredicate(
					[&Name](const FBattleDamageNumber &Number) { return Number.bLive && Number.Style.Text.ToString() == Name; });
			};
			FActiveSkillEffect Gear;
			Gear.EffectName = TEXT("Gear Body Up");
			Gear.EffectType = ESkillEffectType::BodyBuff;
			Gear.EffectValue = BATTLE_HUD_TEST_EFFECT_PERCENT;
			Gear.bPermanent = true;
			Effects->ApplyEffect(Hero, Gear, Hero);
			TestFalse(TEXT("a permanent gear effect floats no name"), NameFloats(Gear.EffectName));

			FSkillEffectPayload SpringPayload;  // Healing Spring's: a heal over time, first tick delayed, so no number at the cast
			SpringPayload.EffectType = ESkillEffectType::HealthRestore;
			SpringPayload.Value = BATTLE_HUD_SPRING_HEAL;
			SpringPayload.Duration = BATTLE_HUD_TEST_EFFECT_TURNS;
			SpringPayload.ProcessTiming = ESkillEffectTiming::Persistent;
			SpringPayload.bDelayFirstExecution = true;
			SpringPayload.Target = ETargetType::Ally;
			const FActiveSkillEffect Spring = FActiveSkillEffect::BuildRuntimeFromPayload(SpringName, BATTLE_HUD_SPRING_EFFECT_ID, SpringPayload, {}, false, 1, false,
																						  ESpellElement::None, /*bAutoDetectTimingByType=*/true);
			Effects->ApplyEffect(Hero, Spring, Hero, SpringName);
			TestTrue(TEXT("the heal over time floats its name"), NameFloats(SpringName));
			const FBattleDamageNumber *Shown = HUD->GetDamageNumbers().FindByPredicate(
				[&SpringName](const FBattleDamageNumber &Number) { return Number.bLive && Number.Style.Text.ToString() == SpringName; });
			TestTrue(TEXT("in the buff colour"), Shown && Shown->Style.Colour == DamageNumberView::EFFECT_BUFF_COLOUR);
			TestTrue(TEXT("and it has its badge"), BattleHUDView::MakeEffectBadges(Effects->GetHeldEffects(Hero)).ContainsByPredicate(
													   [](const FBattleEffectBadge &Badge) { return Badge.Type == ESkillEffectType::HealthRestore; }));

			const auto CountNames = [HUD, &SpringName]()  // S-149c: a re-cast while it runs only refreshes it, and still floats the name
			{
				return HUD->GetDamageNumbers().FilterByPredicate(
					[&SpringName](const FBattleDamageNumber &Number) { return Number.bLive && Number.Style.Text.ToString() == SpringName; }).Num();
			};
			const int32 NamesBefore = CountNames();
			const EEffectApplicationResult Reapplied = Effects->ApplyEffect(Hero, Spring, Hero, SpringName);
			TestTrue(TEXT("a plain re-apply refreshes or stacks the held effect"),
					 Reapplied == EEffectApplicationResult::DurationRefreshed || Reapplied == EEffectApplicationResult::StackAdded);
			TestEqual(TEXT("a re-apply that is not a cast (gear, an on-hit Burn) floats no name"), CountNames(), NamesBefore);
			const EEffectApplicationResult Recast = Effects->ApplyCastEffect(Hero, Spring, Hero, SpringName);
			TestTrue(TEXT("the re-cast refreshes or stacks the held effect"),
					 Recast == EEffectApplicationResult::DurationRefreshed || Recast == EEffectApplicationResult::StackAdded);
			TestEqual(TEXT("the re-cast floats the name again"), CountNames(), NamesBefore + 1);
			HUD->Teardown();
		});

		It("floats a damage number over a hit character, stacks a second, and drops a hit that took nothing (B-391b)", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("battle HUD widget"), HUD))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			FCombatHitShown Weak;
			Weak.Amount = BATTLE_HUD_NUMBER;
			Weak.ElementMultiplier = BATTLE_HUD_WEAK;
			Weak.DamageType = EWoRDamageType::Fire;
			HUD->ShowDamageNumber(Foe, Weak);
			HUD->ShowDamageNumber(Foe, Weak);
			FCombatHitShown Nothing = Weak;
			Nothing.Amount = 0;
			HUD->ShowDamageNumber(Foe, Nothing);
			TestEqual(TEXT("two live numbers, the 0 dropped"), HUD->GetLiveDamageNumberCount(), 2);
			const FBattleDamageNumber *First = HUD->GetDamageNumbers().FindByPredicate(
				[](const FBattleDamageNumber &Number) { return Number.bLive && Number.StackIndex == 1; });
			const FBattleDamageNumber *Second = HUD->GetDamageNumbers().FindByPredicate(
				[](const FBattleDamageNumber &Number) { return Number.bLive && Number.StackIndex == 0; });
			TestTrue(TEXT("S-118b: the second starts at the base and pushes the first up a row"), First && Second && First->SpawnTime <= Second->SpawnTime);
			TestTrue(TEXT("styled weak"), Second && Second->Style.Tier == EDamageNumberTier::Weak);
			const FDamageNumberStyle Word = DamageNumberView::MakeAttemptStyle(EDefenseAttemptResult::PerfectGuard);
			HUD->ShowFloatingText(Foe, FCombatHitShown(), Word);
			TestTrue(TEXT("S-118b: a third (a defence word) pushes both up: rows 2, 1, 0"), First && First->StackIndex == 2 && Second && Second->StackIndex == 1);
			const float WeakRow = Second ? DamageNumberView::GetRowHeight(Second->Style.FontSize) : 0.0f;
			const float WordRow = DamageNumberView::GetRowHeight(Word.FontSize);
			TestTrue(TEXT("S-145: each newer one pushes by its own height, so the big weak number clears the row above it"),
					 First && Second && WeakRow > DamageNumberView::STACK_SPACING && FMath::IsNearlyEqual(First->StackLift, WeakRow + WordRow) &&
						 FMath::IsNearlyEqual(Second->StackLift, WordRow));
			constexpr float NEXT_HIT_SECONDS = 0.3f;  // a multi-hit's gap (CrossCut's swings are about this far apart)
			for (float NewerAge = 0.0f; NewerAge + NEXT_HIT_SECONDS <= DamageNumberView::LIFETIME_SECONDS; NewerAge += DamageNumberView::STEP_SECONDS)
			{
				const float OlderLift = DamageNumberView::GetRiseOffset(NewerAge + NEXT_HIT_SECONDS) + DamageNumberView::STACK_SPACING;
				const float NewerLift = DamageNumberView::GetRiseOffset(NewerAge);
				if (OlderLift - NewerLift < DamageNumberView::STACK_SPACING)
				{
					AddError(FString::Printf(TEXT("S-118b: the older row closes on the newer at %.2f s"), NewerAge));
					break;
				}
			}
			TestTrue(TEXT("wor.UI.Print shows it"), HUD->GetBattleHUDString().Contains(TEXT("3 live")));
			HUD->Teardown();
			TestEqual(TEXT("teardown clears them"), HUD->GetLiveDamageNumberCount(), 0);
		});

		It("follows a hit's buildup on the card's bar and line, and cracks it (B-391c)", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UStatusBuildupManager *Buildup = TestWorld->GetSubsystem<UStatusBuildupManager>();
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestTrue(TEXT("buildup manager and battle HUD widget"), Buildup && HUD))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			if (!TestEqual(TEXT("two cards"), HUD->GetCards().Num(), 2))
			{
				HUD->Teardown();
				return;
			}
			const FBattleHUDCard &FoeCard = HUD->GetCards()[1];
			TestEqual(TEXT("seeded empty"), FoeCard.BuildupFraction, 0.0f);

			Buildup->AddStatusBuildup(Hero, Foe, BATTLE_HUD_BUILDUP, ESpellElement::Fire, EPhysicalDamageType::None);
			const float Built = Buildup->GetStatusBarBuildup(Foe);
			TestTrue(TEXT("the hit built some"), Built > 0.0f);
			TestEqual(TEXT("the line follows the bar"), FoeCard.BuildupLine.ToString(),
					  BattleHUDView::FormatBuildupLine(Built, CombatConstants::STATUS_EFFECT_THRESHOLD).ToString());
			TestEqual(TEXT("the fill follows the bar"), FoeCard.BuildupFraction,
					  BattleHUDView::BuildupFraction(Built, CombatConstants::STATUS_EFFECT_THRESHOLD));

			Buildup->OnStatusBuildupChanged.Broadcast(Foe, BATTLE_HUD_CRACKED, CombatConstants::STATUS_EFFECT_THRESHOLD, ESpellElement::Fire, nullptr);
			TestEqual(TEXT("cracked past half"), FoeCard.CracksShown,
					  BattleHUDView::CountCracksShown(BATTLE_HUD_CRACKED / CombatConstants::STATUS_EFFECT_THRESHOLD));
			TestTrue(TEXT("wor.UI.Print shows it"), HUD->GetBattleHUDString().Contains(TEXT("crack(s)")));
			HUD->Teardown();
		});

		It("names a party card's gear, and floats Negated over a Broken Darkness hit that took nothing (B-391c)", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			UCharacterDataComponent *FoeData = Foe->FindComponentByClass<UCharacterDataComponent>();
			if (!TestTrue(TEXT("battle HUD widget and the foe's data"), HUD && FoeData))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			if (!TestEqual(TEXT("two cards"), HUD->GetCards().Num(), 2))
			{
				HUD->Teardown();
				return;
			}
			const FBattleHUDCard &HeroCard = HUD->GetCards()[0];
			TestEqual(TEXT("the gear line reads the loadout"), HeroCard.GearLine.ToString(),
					  BattleHUDView::FormatGearLine(BattleHUDView::ReadGearNames(Hero)).ToString());
			TestTrue(TEXT("an enemy card has no gear"), HUD->GetCards()[1].GearLine.IsEmpty());

			FCombatHitShown Nothing;
			Nothing.DamageType = EWoRDamageType::Fire;
			HUD->ShowDamageNumber(Foe, Nothing);
			TestEqual(TEXT("a 0 on a normal foe: nothing"), HUD->GetLiveDamageNumberCount(), 0);
			FoeData->ServerSetBrokenDarkness(true);
			if (!TestTrue(TEXT("the foe is in Broken Darkness"), FoeData->IsBrokenDarkness()))
			{
				HUD->Teardown();
				return;
			}
			HUD->ShowDamageNumber(Foe, Nothing);
			const FBattleDamageNumber *Negated = HUD->GetDamageNumbers().FindByPredicate(
				[](const FBattleDamageNumber &Number) { return Number.bLive; });
			TestTrue(TEXT("Negated floats"), DamageNumberView::SHOW_NEGATED_CUE == (Negated != nullptr));
			TestTrue(TEXT("styled Negated"), !Negated || Negated->Style.Tier == EDamageNumberTier::Negated);
			HUD->Teardown();
		});

		It("floats Dodged or Guarded over an enemy that stopped a hit, never over the party (S-10)", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			UDefenseSystem *Defense = TestWorld->GetSubsystem<UDefenseSystem>();
			if (!TestTrue(TEXT("battle HUD widget and defence system"), HUD && Defense))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			Defense->OnDefenseResolved.Broadcast(Hero, Foe, EDefenseType::Dodge, false, 0, 0.0f);
			Defense->OnDefenseResolved.Broadcast(Foe, Hero, EDefenseType::None, false, 0, 0.0f);
			TestEqual(TEXT("a party dodge or no defence: nothing"), HUD->GetLiveDamageNumberCount(), 0);

			Defense->OnDefenseResolved.Broadcast(Foe, Hero, EDefenseType::Dodge, false, 0, 0.0f);
			const FBattleDamageNumber *Word = HUD->GetDamageNumbers().FindByPredicate(
				[](const FBattleDamageNumber &Number) { return Number.bLive; });
			TestTrue(TEXT("Dodged floats over the foe"), Word && Word->Target.Get() == Foe &&
														 Word->Style.Text.EqualTo(WoRGameNames::GetDefendedName(EDefenseType::Dodge, false)));
			TestEqual(TEXT("words"), WoRGameNames::GetDefendedName(EDefenseType::Dodge, false).ToString(), FString(TEXT("Dodged")));
			TestEqual(TEXT("guard"), WoRGameNames::GetDefendedName(EDefenseType::Block, false).ToString(), FString(TEXT("Guarded")));
			TestEqual(TEXT("perfect guard"), WoRGameNames::GetDefendedName(EDefenseType::Parry, true).ToString(), FString(TEXT("Perfect Guard")));
			HUD->Teardown();
			const int32 LiveAfterTeardown = HUD->GetLiveDamageNumberCount();
			Defense->OnDefenseResolved.Broadcast(Foe, Hero, EDefenseType::Block, false, 0, 0.0f);
			TestEqual(TEXT("unbound after Teardown"), HUD->GetLiveDamageNumberCount(), LiveAfterTeardown);
		});

		It("shows the acting character's durability header as the old header (B-391c)", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UBattleCommandMenuWidget *MenuWidget = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
			if (!TestNotNull(TEXT("command menu widget"), MenuWidget))
			{
				return;
			}
			UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
			ULoadoutComponent *HeroLoadout = Hero->FindComponentByClass<ULoadoutComponent>();
			UInventoryComponent *Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Hero);
			if (!TestTrue(TEXT("hero data, loadout and inventory"), HeroData && HeroLoadout && Inventory))
			{
				return;
			}
			HeroLoadout->InitializeFromCharacterData(HeroData->CharacterData, Inventory);
			if (!TestTrue(TEXT("an active saved loadout"), Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
			{
				return;
			}
			FRuntimeAttachedItem Gem;
			Gem.Kind = EAttachedItemKind::Crystal;
			Gem.Crystal = FCrystalAttachment(BATTLE_HUD_GEM, BATTLE_HUD_GEM_DURABILITY);
			FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
			Active.PrimarySlotType = EPrimarySlotType::Weapon;
			Active.PrimaryWeapon.WeaponEntry.Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Active.PrimaryWeapon.WeaponEntry.AttachedItem = Gem;
			HeroLoadout->NotifyActiveWeaponChanged();

			MenuWidget->Initialise();
			const TArray<FText> &Lines = MenuWidget->GetDurabilityLines();
			if (TestTrue(TEXT("Hero's menu, with a header line"), Menu->GetCurrentActor() == Hero && Lines.Num() > 0))
			{
				const FString Expected = FString::Printf(TEXT("WD %d"), BATTLE_HUD_GEM_DURABILITY);
				TestEqual(TEXT("the weapon gem's durability, its current value only (B-644)"), Lines.Last().ToString(), Expected);
			}
			TestTrue(TEXT("wor.UI.Print shows it"), MenuWidget->GetCommandMenuString().Contains(TEXT("WD ")));
			const TSharedRef<SWidget> Built = MenuWidget->TakeWidget();
			TestTrue(TEXT("B-627: in its own tab beside the Act tab"), MenuWidget->IsDurabilityBesideActTab());
			TestTrue(TEXT("B-627: a long title wraps inside the frame"), MenuWidget->DoesTitleWrap());
			MenuWidget->Teardown();
		});

		It("lists the menu's buttons with their keys, and a row press acts", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UBattleCommandMenuWidget *MenuWidget = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
			if (!TestNotNull(TEXT("command menu widget"), MenuWidget))
			{
				return;
			}
			MenuWidget->Initialise();
			// D-260
			TestTrue(TEXT("showing Hero's menu, with no title on the main menu"), MenuWidget->IsShowing() && MenuWidget->GetTitle().IsEmpty());
			const int32 DefendRow = FindLabel(MenuWidget->GetRowLabels(), TEXT("Defend"));
			if (!TestTrue(TEXT("a Defend row"), DefendRow != INDEX_NONE))
			{
				MenuWidget->Teardown();
				return;
			}
			TestTrue(TEXT("its key hint"), MenuWidget->GetRowLabels()[DefendRow].ToString().StartsWith(TEXT("[")));

			if (UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>())
			{
				HeroData->SpendActions(HeroData->CurrentActions - 1);
			}
			MenuWidget->PressRow(DefendRow);
			TestTrue(TEXT("the turn moved on"), Orchestrator->GetCurrentActor() == Foe);
			TestTrue(TEXT("the widget shows the menu exactly while it is open"), MenuWidget->IsShowing() == Menu->IsOpen());
			if (Menu->IsOpen() && Menu->GetCurrentActor())
			{
				TestTrue(TEXT("the header follows the menu (D-260)"), MenuWidget->GetTitle().EqualTo(Menu->GetViewTitle()));
			}
			MenuWidget->Teardown();
		});

		It("draws the menu as one frame: the Act tab, Attack / Skills / Items, the rest as corner hints (B-436g, D-258, D-260)", [this]()
		{
			if (!StartDuel())
			{
				return;
			}
			UBattleCommandMenuWidget *MenuWidget = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
			UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
			if (!TestNotNull(TEXT("command menu widget"), MenuWidget) || !TestNotNull(TEXT("Hero data"), HeroData))
			{
				return;
			}
			MenuWidget->Initialise();
			TestEqual(TEXT("the tab is Hero's Act line: have / max only (B-651)"), MenuWidget->GetActionsLine().ToString(),
					  ActionPipsText::MakeActTabLine(HeroData->CurrentActions, HeroData->GetMaxActions()).ToString());
			TestFalse(TEXT("no Skills / Utility counters on it (B-651)"), MenuWidget->GetActionsLine().ToString().Contains(TEXT("Skills")));

			const TArray<FText> &Labels = MenuWidget->GetRowLabels();
			TArray<FString> HintLabels;
			for (const FBattleMenuHint &Hint : MenuWidget->GetHints())
			{
				HintLabels.Add(Hint.Label.ToString());
				TestTrue(TEXT("a hint presses a real row"), Labels.IsValidIndex(Hint.RowIndex));
				TestEqual(TEXT("a hint with a key carries the key, drawn as the rows' cap (B-436g QA)"), Hint.KeyId.IsValid(), !Hint.Key.IsEmpty());
			}
			TestTrue(TEXT("Defend is a corner hint"), HintLabels.ContainsByPredicate([](const FString &Label) { return Label.Contains(TEXT("Defend")); }));
			TestFalse(TEXT("Attack is a frame row, not a hint"), HintLabels.ContainsByPredicate([](const FString &Label) { return Label.Contains(TEXT("Attack")); }));
			TestTrue(TEXT("main menu: the three frame rows"), !UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory::Attack, true) &&
																 !UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory::Skills, true) &&
																 !UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory::Items, true));
			TestTrue(TEXT("main menu: Flee, End Turn and the steps are hints"), UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory::Flee, true) &&
																				UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory::EndTurn, true) &&
																				UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory::MoveRow, true));
			TestTrue(TEXT("past it only Back is a hint"), UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory::Back, false) &&
															  !UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory::Target, false) &&
															  !UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory::Item, false));

			FPieMenuButtonData Attack;
			Attack.Category = EPieMenuCategory::Attack;
			Menu->HandleSelection(Attack);
			TestFalse(TEXT("the target screen has a header"), MenuWidget->GetTitle().IsEmpty());
			const int32 BackRow = FindLabel(MenuWidget->GetRowLabels(), TEXT("Back"));
			if (TestTrue(TEXT("Back is there"), BackRow != INDEX_NONE))
			{
				TestTrue(TEXT("with its key (Backspace headless, D-258)"), MenuWidget->GetRowLabels()[BackRow].ToString().StartsWith(TEXT("[")));
				TestTrue(TEXT("as the one corner hint"), MenuWidget->GetHints().Num() == 1 && MenuWidget->GetHints()[0].RowIndex == BackRow);
				MenuWidget->PressRow(BackRow);
				TestTrue(TEXT("Back goes to the main menu"), Menu->IsAtMainMenu() && MenuWidget->GetTitle().IsEmpty());
			}
			TestTrue(TEXT("wor.UI.Print shows the tab and the hints"), MenuWidget->GetCommandMenuString().Contains(TEXT("tab=")) &&
																		   MenuWidget->GetCommandMenuString().Contains(TEXT(" hint ")));
			MenuWidget->Teardown();
		});

		It("shows the party's action pips live and an End Turn row (B-170e)", [this]()
		{
			USaveSubsystem *Save = CreateTestWorld() ? TestWorld->GetSubsystem<USaveSubsystem>() : nullptr;
			if (!TestNotNull(TEXT("the save"), Save))
			{
				return;
			}
			const bool bHiddenBefore = Save->IsEndTurnButtonHidden();
			ON_SCOPE_EXIT { Save->SetEndTurnButtonHidden(bHiddenBefore); };
			Save->SetEndTurnButtonHidden(false);
			if (!StartDuel())
			{
				return;
			}
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
			if (!TestNotNull(TEXT("battle HUD widget"), HUD) || !TestNotNull(TEXT("Hero data"), HeroData))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe});
			const auto ExpectedLine = [HeroData]()
			{
				// D-254, D-259
				return ActionPipsText::MakeCardActionsLine(HeroData->CurrentActions, HeroData->GetMaxActions()).ToString();
			};
			if (TestTrue(TEXT("two cards, the party's first"), HUD->GetCards().Num() == 2 && HUD->GetCards()[0].bParty))
			{
				TestEqual(TEXT("the party card's pips line"), HUD->GetCards()[0].ActionsLine.ToString(), ExpectedLine());
				TestTrue(TEXT("no pips on the enemy card"), HUD->GetCards()[1].ActionsLine.IsEmpty());
				HeroData->GainActions(BATTLE_HUD_ONE_ACTION, /*bMayPassMax=*/true);
				TestEqual(TEXT("the line follows OnActionsChanged"), HUD->GetCards()[0].ActionsLine.ToString(), ExpectedLine());
			}
			HUD->Teardown();

			UBattleCommandMenuWidget *MenuWidget = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
			if (!TestNotNull(TEXT("command menu widget"), MenuWidget))
			{
				return;
			}
			MenuWidget->Initialise();
			const int32 EndTurnRow = FindLabel(MenuWidget->GetRowLabels(), WoRGameNames::GetEndTurnVerb().ToString());
			if (TestTrue(TEXT("an End Turn row"), EndTurnRow != INDEX_NONE))
			{
				TestTrue(TEXT("with its key hint (B-627, Crown: end turn on G)"),
						 MenuWidget->GetRowLabels()[EndTurnRow].ToString().StartsWith(TEXT("[")));
				MenuWidget->PressRow(EndTurnRow);
				TestTrue(TEXT("End Turn ended Hero's turn"), Orchestrator->GetCurrentActor() == Foe);
			}
			MenuWidget->Teardown();
		});

		It("highlights a hovered target row's enemy in the target picker (B-400b)", [this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			if (!TestTrue(TEXT("Test world created"), TestWorld->Create()))
			{
				return;
			}
			Orchestrator = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
			Menu = TestWorld->GetSubsystem<UCombatCommandMenuSubsystem>();
			Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			AActor *SecondFoe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			if (!TestTrue(TEXT("Orchestrator, menu and combatants"), Orchestrator && Menu && Hero && Foe && SecondFoe))
			{
				return;
			}
			for (AActor *Actor : {Hero, Foe, SecondFoe})
			{
				BattleHUDAddLoadout(Actor);
			}
			Menu->SetCombatOrchestrator(Orchestrator);
			Orchestrator->StartCombat({Hero}, {Foe, SecondFoe});
			TestWorld->Tick(BATTLE_HUD_SETTLE_FRAMES);
			if (!TestTrue(TEXT("Hero's menu is open on turn 1"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero))
			{
				return;
			}
			UBattleCommandMenuWidget *MenuWidget = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
			if (!TestNotNull(TEXT("command menu widget"), MenuWidget))
			{
				return;
			}
			MenuWidget->Initialise();

			const int32 DefendRow = FindLabel(MenuWidget->GetRowLabels(), TEXT("Defend"));
			if (TestTrue(TEXT("a Defend row to hover"), DefendRow != INDEX_NONE))
			{
				MenuWidget->HoverRow(DefendRow);
				TestNull(TEXT("hovering a non-target row highlights nothing"), Menu->GetHighlightedTarget());
			}

			FPieMenuButtonData Attack;
			Attack.Category = EPieMenuCategory::Attack;
			Menu->HandleSelection(Attack);
			int32 FoeRow = INDEX_NONE;
			int32 SecondFoeRow = INDEX_NONE;
			for (int32 Row = 0; Row < MenuWidget->GetRowLabels().Num(); ++Row)
			{
				FoeRow = MenuWidget->GetRowTarget(Row) == Foe ? Row : FoeRow;
				SecondFoeRow = MenuWidget->GetRowTarget(Row) == SecondFoe ? Row : SecondFoeRow;
			}
			if (TestTrue(TEXT("a target row per enemy"), FoeRow != INDEX_NONE && SecondFoeRow != INDEX_NONE))
			{
				MenuWidget->HoverRow(SecondFoeRow);
				TestTrue(TEXT("hover highlights the second enemy"), Menu->GetHighlightedTarget() == SecondFoe);
				MenuWidget->HoverRow(FoeRow);
				TestTrue(TEXT("and back to the first"), Menu->GetHighlightedTarget() == Foe);
			}
			MenuWidget->Teardown();
		});

		It("shows an enemy's card only as the marker over the highlighted target, with its tier (B-436c, D-263)", [this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			if (!TestTrue(TEXT("Test world created"), TestWorld->Create()))
			{
				return;
			}
			Orchestrator = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
			Menu = TestWorld->GetSubsystem<UCombatCommandMenuSubsystem>();
			Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			AActor *SecondFoe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			if (!TestTrue(TEXT("Orchestrator, menu and combatants"), Orchestrator && Menu && Hero && Foe && SecondFoe))
			{
				return;
			}
			for (AActor *Actor : {Hero, Foe, SecondFoe})
			{
				BattleHUDAddLoadout(Actor);
			}
			Menu->SetCombatOrchestrator(Orchestrator);
			Orchestrator->StartCombat({Hero}, {Foe, SecondFoe});
			TestWorld->Tick(BATTLE_HUD_SETTLE_FRAMES);
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestTrue(TEXT("Hero's menu is open"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero) || !TestNotNull(TEXT("battle HUD"), HUD))
			{
				return;
			}
			HUD->Initialise({Hero}, {Foe, SecondFoe});
			const TSharedRef<SWidget> Built = HUD->TakeWidget();
			const TArray<FBattleHUDCard> &Cards = HUD->GetCards();
			const auto CardOf = [&Cards](const AActor *Actor) { return Cards.IndexOfByPredicate([Actor](const FBattleHUDCard &Card) { return Card.Actor.Get() == Actor; }); };
			const int32 FoeCard = CardOf(Foe);
			const int32 SecondCard = CardOf(SecondFoe);
			if (!TestTrue(TEXT("both enemy cards built"), Cards.IsValidIndex(FoeCard) && Cards.IsValidIndex(SecondCard) && Cards[FoeCard].Frame && Cards[SecondCard].Frame))
			{
				return;
			}
			const auto Shown = [&Cards](int32 Card) { return Cards[Card].Frame->GetVisibility() == ESlateVisibility::Visible; };
			TestEqual(TEXT("the command state: no marker"), HUD->GetMarkedCardIndex(), INDEX_NONE);
			TestFalse(TEXT("and no enemy card"), Shown(FoeCard) || Shown(SecondCard));
			TestNotNull(TEXT("the marker layer"), HUD->GetWidgetFromName(TEXT("TargetMarkers")));
			TestNull(TEXT("the old column is gone"), HUD->GetWidgetFromName(TEXT("Enemies")));
			TestEqual(TEXT("an enemy card reads its tier"), Cards[FoeCard].TierLine.ToString(),
					  WoRCombatTier::GetCombatTierText(WoRCombatTier::GetCombatTier(Foe)).ToString());
			TestTrue(TEXT("the tier names no rank"), Cards[FoeCard].TierLine.ToString().StartsWith(TEXT("Tier ")));
			TestTrue(TEXT("still no HP number on it (Q-391)"), Cards[FoeCard].HPBar && !Cards[FoeCard].HPText);
			TestTrue(TEXT("no tier line drawn on any card"), !Cards[FoeCard].TierText && !Cards[CardOf(Hero)].TierText);
			TestTrue(TEXT("the enemy card keeps its HP bar"), Cards[FoeCard].HPBar != nullptr);
			TestTrue(TEXT("the fresh foe has no effects"), Cards[FoeCard].StatusLine.IsEmpty());
			TestTrue(TEXT("so its badge row takes no space (S-24)"),
					 Cards[FoeCard].BadgeRow && Cards[FoeCard].BadgeRow->GetVisibility() == ESlateVisibility::Collapsed);
			const int32 HeroCard = CardOf(Hero);
			const FByteProperty *Justify = CastField<FByteProperty>(UTextBlock::StaticClass()->FindPropertyByName(TEXT("Justification")));
			for (const int32 Card : {HeroCard, FoeCard})
			{
				const UTextBlock *Name = Cards.IsValidIndex(Card) ? Cards[Card].NameText.Get() : nullptr;
				TestTrue(TEXT("the name is centred"), Name && Justify && Justify->GetPropertyValue_InContainer(Name) == ETextJustify::Center);
				TestTrue(TEXT("with no turn marker"), Name && Name->GetText().ToString() == Cards[Card].Name.ToString());
			}
			FLinearColor Fill;
			FLinearColor Outline;
			UBattleCommandMenuWidget::GetSelectorColoursFor(Hero, Fill, Outline);
			if (TestTrue(TEXT("the acting hero's card is built"), Cards.IsValidIndex(HeroCard) && Cards[HeroCard].bActing && Cards[HeroCard].Frame))
			{
				const FSlateBrushOutlineSettings &Frame = Cards[HeroCard].Frame->Background.OutlineSettings;
				TestTrue(TEXT("it is framed"), Frame.Width > 0.0f);
				TestEqual(TEXT("in the hero's selector colour"), Frame.Color.GetSpecifiedColor(), Outline);
			}
			TestEqual(TEXT("the enemy card has no frame"), Cards[FoeCard].Frame->Background.OutlineSettings.Width, 0.0f);
			for (const int32 Card : {HeroCard, FoeCard})
			{
				const UBorder *Frame = Cards.IsValidIndex(Card) ? Cards[Card].Frame.Get() : nullptr;
				TestTrue(TEXT("the card's fill is the card colour"), Frame && Frame->Background.TintColor.GetSpecifiedColor().Equals(BattleCardStyle::CardColor));
				TestTrue(TEXT("and no multiplier on top"), Frame && Frame->GetBrushColor().Equals(FLinearColor::White));
			}

			FPieMenuButtonData Attack;
			Attack.Category = EPieMenuCategory::Attack;
			Menu->HandleSelection(Attack);
			const int32 First = CardOf(Menu->GetHighlightedTarget());
			const int32 Other = First == FoeCard ? SecondCard : FoeCard;
			TestTrue(TEXT("the picker marks its highlighted enemy"), First != INDEX_NONE && HUD->GetMarkedCardIndex() == First);
			TestTrue(TEXT("its card shows, the other's not"), First != INDEX_NONE && Shown(First) && !Shown(Other));
			Menu->CycleHighlightedTarget(1);
			TestEqual(TEXT("the marker follows the highlight"), HUD->GetMarkedCardIndex(), Other);
			TestTrue(TEXT("on the other card now"), Shown(Other) && !Shown(First));
			TestTrue(TEXT("wor.UI.Print names it"), HUD->GetBattleHUDString().Contains(TEXT("follows the picker): ") + Cards[Other].Name.ToString()));
			Menu->HandleBack();
			TestEqual(TEXT("Back to the main menu: no marker"), HUD->GetMarkedCardIndex(), INDEX_NONE);
			TestFalse(TEXT("and no enemy card"), Shown(FoeCard) || Shown(SecondCard));
			HUD->Teardown();
		});

		It("lights the ally a target pick highlights on its party card, and the keys move the light (S-57)", [this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			if (!TestTrue(TEXT("Test world created"), TestWorld->Create()))
			{
				return;
			}
			Orchestrator = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
			Menu = TestWorld->GetSubsystem<UCombatCommandMenuSubsystem>();
			Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			AActor *Ally = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			if (!TestTrue(TEXT("Orchestrator, menu and combatants"), Orchestrator && Menu && Hero && Ally && Foe))
			{
				return;
			}
			for (AActor *Actor : {Hero, Ally, Foe})
			{
				BattleHUDAddLoadout(Actor);
			}
			Menu->SetCombatOrchestrator(Orchestrator);
			Orchestrator->StartCombat({Hero, Ally}, {Foe});
			TestWorld->Tick(BATTLE_HUD_SETTLE_FRAMES);
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestTrue(TEXT("a party menu is open"), Menu->IsOpen()) || !TestNotNull(TEXT("battle HUD"), HUD))
			{
				return;
			}
			HUD->Initialise({Hero, Ally}, {Foe});
			const TSharedRef<SWidget> Built = HUD->TakeWidget();
			const TArray<FBattleHUDCard> &Cards = HUD->GetCards();
			const auto LitCount = [&Cards]() { return Cards.FilterByPredicate([](const FBattleHUDCard &Card) { return Card.bTargeted; }).Num(); };
			const auto IsLit = [&Cards](const AActor *Actor)
			{
				const FBattleHUDCard *Card = Cards.FindByPredicate([Actor](const FBattleHUDCard &Candidate) { return Candidate.Actor.Get() == Actor; });
				return Card && Card->bTargeted && Card->Frame && Card->Frame->Background.OutlineSettings.Color.GetSpecifiedColor() == BattleCardStyle::TargetedOutline;
			};

			FPieMenuButtonData Item;
			Item.Category = EPieMenuCategory::Item;
			Item.DataIndex = 0;
			Menu->HandleSelection(Item);
			TestEqual(TEXT("the item opens on the enemy: no party card lit"), LitCount(), 0);
			if (!TestTrue(TEXT("F flips to the allies"), Menu->FlipTargetSide()))
			{
				return;
			}
			AActor *First = Menu->GetHighlightedTarget();
			if (!TestTrue(TEXT("the lit ally's card is lit"), (First == Hero || First == Ally) && IsLit(First) && LitCount() == 1))
			{
				return;
			}
			const FBattleHUDCard *FirstCard = Cards.FindByPredicate([First](const FBattleHUDCard &Card) { return Card.Actor.Get() == First; });
			TestTrue(TEXT("wor.UI.Print names it"), HUD->GetBattleHUDString().Contains(TEXT("lit ally card (S-57): ") + FirstCard->Name.ToString()));
			Menu->CycleHighlightedTarget(1);
			AActor *Second = Menu->GetHighlightedTarget();
			TestTrue(TEXT("the light moves to the other ally"), Second != First && IsLit(Second) && !IsLit(First) && LitCount() == 1);
			Menu->HandleBack();
			TestEqual(TEXT("Back: no card lit"), LitCount(), 0);
			HUD->Teardown();
		});

		It("ghosts the picked infusion's HP cost on the caster's HP bar, KILL red when lethal, gone when the step closes (B-592b)", [this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			if (!TestTrue(TEXT("Test world created"), TestWorld->Create()))
			{
				return;
			}
			Orchestrator = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
			Menu = TestWorld->GetSubsystem<UCombatCommandMenuSubsystem>();
			Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			if (!TestTrue(TEXT("Orchestrator, menu and combatants"), Orchestrator && Menu && Hero && Foe))
			{
				return;
			}
			BattleHUDAddLoadout(Hero);
			BattleHUDAddLoadout(Foe);
			UInfusionVFXComponent *VFX = NewObject<UInfusionVFXComponent>(Hero);
			Hero->AddInstanceComponent(VFX);
			VFX->RegisterComponent();
			Menu->SetCombatOrchestrator(Orchestrator);
			Orchestrator->StartCombat({Hero}, {Foe});
			TestWorld->Tick(BATTLE_HUD_SETTLE_FRAMES);
			UCharacterDataComponent *Stats = Hero->FindComponentByClass<UCharacterDataComponent>();
			const UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
			UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
			if (!TestTrue(TEXT("Hero's menu is open"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero) || !TestNotNull(TEXT("battle HUD"), HUD) ||
				!TestNotNull(TEXT("Stats"), Stats) || !TestNotNull(TEXT("ActionExecutor"), Executor))
			{
				return;
			}
			Stats->MaxEP = Stats->CurrentEP = BATTLE_HUD_GHOST_POOL;
			Stats->MaxHP = Stats->CurrentHP = BATTLE_HUD_GHOST_POOL;
			HUD->Initialise({Hero}, {Foe});
			const TSharedRef<SWidget> Built = HUD->TakeWidget();
			ON_SCOPE_EXIT { HUD->Teardown(); };
			const TArray<FBattleHUDCard> &Cards = HUD->GetCards();
			const int32 HeroCard = Cards.IndexOfByPredicate([this](const FBattleHUDCard &Card) { return Card.Actor.Get() == Hero; });
			if (!TestTrue(TEXT("the hero's card with its ghost built"), Cards.IsValidIndex(HeroCard) && Cards[HeroCard].HPGhostRow && Cards[HeroCard].HPGhost))
			{
				return;
			}
			const FBattleHUDCard &Card = Cards[HeroCard];
			const auto GhostShown = [&Card]() { return Card.HPGhostRow->GetVisibility() != ESlateVisibility::Collapsed; };
			TestFalse(TEXT("the command state: no ghost"), Card.HPGhostFraction > 0.0f || GhostShown());

			UAbilityData *Ability = NewObject<UAbilityData>(GetTransientPackage());
			Ability->BaseEnergyCost = BATTLE_HUD_GHOST_ABILITY_EP;
			FPieMenuButtonData Use;
			Use.Category = EPieMenuCategory::Ability;
			Use.DataReference = Ability;
			const auto PickedRaw = [VFX]()
			{
				return VFX->GetCachedSources().IsValidIndex(VFX->GetCurrentSourceIndex()) &&
					   VFX->GetCachedSources()[VFX->GetCurrentSourceIndex()] == EInfusionSourceOption::Raw;
			};
			const auto OpenRawL2 = [this, &Use, &PickedRaw]()
			{
				Menu->HandleSelection(Use);
				for (int32 Press = 0; Press < BATTLE_HUD_MAX_SOURCE_PRESSES && !PickedRaw(); ++Press)
				{
					Menu->PressMenuKey(EPieMenuCategory::CycleSource);
				}
				for (int32 Press = 0; Press < BATTLE_HUD_GHOST_LEVEL; ++Press)
				{
					Menu->PressMenuKey(EPieMenuCategory::CycleLevel);
				}
				return TestTrue(TEXT("Raw at L2 picked"), Menu->GetPendingInfusionLevel() == BATTLE_HUD_GHOST_LEVEL && PickedRaw());
			};
			Menu->HandleSelection(Use);
			TestFalse(TEXT("the target step at L0: no ghost"), Card.HPGhostFraction > 0.0f);
			Menu->HandleBack();
			if (!OpenRawL2())
			{
				return;
			}
			const FInfusionCostPreview Cost = Menu->GetTargetStepCostPreview();
			TestTrue(TEXT("Raw L2 costs HP"), Cost.HP > 0 && !Cost.bWouldKill);
			TestNearlyEqual(TEXT("the ghost is that share of max HP"), Card.HPGhostFraction, BattleHUDView::PoolFraction(Cost.HP, BATTLE_HUD_GHOST_POOL));
			TestTrue(TEXT("shown, not KILL red"), GhostShown() && !Card.bHPGhostKills);
			TestTrue(TEXT("wor.UI.Print shows it"), HUD->GetBattleHUDString().Contains(TEXT("HP ghost")));

			Menu->PressMenuKey(EPieMenuCategory::CycleLevel);
			TestFalse(TEXT("the level wraps to L0: the ghost follows, gone"), Card.HPGhostFraction > 0.0f || GhostShown());
			Stats->CurrentHP = Cost.HP;
			Menu->PressMenuKey(EPieMenuCategory::CycleLevel);
			Menu->PressMenuKey(EPieMenuCategory::CycleLevel);
			TestTrue(TEXT("back at L2, lethal: KILL red"), Card.bHPGhostKills && GhostShown());
			TestTrue(TEXT("wor.UI.Print says so"), HUD->GetBattleHUDString().Contains(TEXT("(would kill)")));

			Menu->HandleBack();
			TestFalse(TEXT("Back closes the step: no ghost"), Card.HPGhostFraction > 0.0f || Card.bHPGhostKills || GhostShown());
			TestEqual(TEXT("and the menu previews nothing"), Menu->GetTargetStepCostPreview().HP, 0);

			Stats->CurrentHP = BATTLE_HUD_GHOST_POOL;
			if (!OpenRawL2())
			{
				return;
			}
			TestTrue(TEXT("the ghost is back"), Card.HPGhostFraction > 0.0f);
			TestTrue(TEXT("Enter commits the action"), Menu->PressMenuKey(EPieMenuCategory::Target));
			TestFalse(TEXT("committed: no ghost"), Card.HPGhostFraction > 0.0f || GhostShown());
		});
	});
}

#endif

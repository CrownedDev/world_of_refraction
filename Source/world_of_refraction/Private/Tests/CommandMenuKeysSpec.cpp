// D-258c

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/CombatPlayerController.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Infusion/InfusionVFXComponent.h"
#include "Skills/Definitions/AbilityData.h"
#include "Loadout/LoadoutComponent.h"
#include "Blueprint/UserWidget.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Components/Button.h"
#include "Components/CapsuleComponent.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Infusion/ClassColors.h"
#include "InputCoreTypes.h"
#include "Inventory/InventoryComponent.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/SupportSkillRules.h"
#include "Skills/Effects/EffectDefinition.h"
#include "UI/Combat/Battle/BattleCommandMenuWidget.h"
#include "UI/Combat/Battle/BattleHUDWidget.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "UI/Combat/PieMenuButtonData.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "Save/SaveSubsystem.h"
#include "Misc/ScopeExit.h"

namespace
{
	constexpr int32 MENU_KEYS_SETTLE_FRAMES = 3;
	constexpr int32 MENU_KEYS_MAX_BACK_STEPS = 3;
	/** S-50: main menu > kinds > school > spells > target pick is at most this many steps either way. */
	constexpr int32 MENU_KEYS_MAX_FORWARD_STEPS = 4;
	constexpr int32 MENU_KEYS_INFUSION_LEVELS = 3;
	constexpr int32 MENU_KEYS_PLENTY_EP = 100;
	constexpr int32 MENU_KEYS_STRIKE_EP = 10;
	constexpr int32 MENU_KEYS_BD_KIT_SPELLS = 3;  // S-55: the Refractor kit's Bolt, Mend, Missile
	constexpr float MENU_KEYS_BUFF_HEAL = 10.0f;
	const FCrystalId MENU_KEYS_FIRE_GEM(ECrystalType::Garnet, EItemTier::F_Tier);
	constexpr int32 MENU_KEYS_GEM_DURABILITY = 5;
	constexpr int32 MENU_KEYS_STACKED_CHIPS = 3;

	// D-282
	void MenuKeysSpendToLastAction(AActor *Actor)
	{
		if (UCharacterDataComponent *Data = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr)
		{
			Data->SpendActions(Data->CurrentActions - 1);
		}
	}

	template <typename TSkill>
	TSkill *MakeNoDamageSkill(ETargetType Target, ESkillEffectType Type = ESkillEffectType::HealthRestore)
	{
		UEffectDefinition *Def = NewObject<UEffectDefinition>(GetTransientPackage());
		FSkillEffectPayload Payload;
		Payload.EffectType = Type;
		Payload.Magnitude = MENU_KEYS_BUFF_HEAL;
		FSkillEffect Effect;
		Effect.Payloads.Add(Payload);
		Def->Effects.Add(Effect);
		TSkill *Skill = NewObject<TSkill>(GetTransientPackage());
		Skill->BaseDamage = 0;
		Skill->TargetType = Target;
		Skill->ReferencedEffects.Add(Def);
		return Skill;
	}

	UAbilityData *MakeWeaponBuff(ETargetType Target)
	{
		return MakeNoDamageSkill<UAbilityData>(Target);
	}

	void MenuKeysAddLoadout(AActor *Actor)
	{
		ULoadoutComponent *Loadout = NewObject<ULoadoutComponent>(Actor);
		Actor->AddInstanceComponent(Loadout);
		Loadout->RegisterComponent();
	}
}

BEGIN_DEFINE_SPEC(FCommandMenuKeysSpec, "WoR.UI.CommandMenu.Keys",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	ACombatOrchestrator *Orchestrator = nullptr;
	UCombatCommandMenuSubsystem *Menu = nullptr;
	AActor *Hero = nullptr;
	AActor *Foe = nullptr;

	bool StartDuel()
	{
		if (!Orchestrator || !Menu)
		{
			return false;
		}
		Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("Combatants spawned"), Hero && Foe))
		{
			return false;
		}
		MenuKeysAddLoadout(Hero);
		MenuKeysAddLoadout(Foe);
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		return TestTrue(TEXT("Hero's menu is open on turn 1"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero);
	}

	bool StartSkilledDuel(bool bTwoKinds, bool bBrokenDarkness = false)
	{
		if (!Orchestrator || !Menu)
		{
			return false;
		}
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		if (bBrokenDarkness)
		{
			// S-50: a born Broken Darkness caster, as BrokenDarknessSpec makes one
			Data->InnateElement = ESpellElement::Darkness;
			Data->bBrokenDarknessInnate = true;
		}
		UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
		Weapon->WeaponAttack = NewObject<UAbilityData>(GetTransientPackage());
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data, Weapon);
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("Combatants spawned"), Loadout && Foe))
		{
			return false;
		}
		Hero = Loadout->GetOwner();
		MenuKeysAddLoadout(Foe);
		if (bBrokenDarkness)
		{
			UBrokenDarknessManager *BD = Hero->FindComponentByClass<UBrokenDarknessManager>();
			BD = BD ? BD : FWoRTestWorld::AddComponent<UBrokenDarknessManager>(Hero);
			BD->InitializeBornBrokenDarkness();
		}
		UInventoryComponent *Inventory = Hero->FindComponentByClass<UInventoryComponent>();
		if (!TestTrue(TEXT("a saved loadout"), Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return false;
		}
		FWeaponInventoryEntry Owned;
		Owned.Weapon = Weapon;
		Inventory->Weapons.Add(Owned);
		FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		Active.PrimarySlotType = EPrimarySlotType::Weapon;
		Active.bShowPrimary = true;
		Active.PrimaryWeapon.ReplaceSkill(0, NewObject<UAbilityData>(GetTransientPackage()));
		if (bTwoKinds)
		{
			USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
			Spell->BaseEnergyCost = bBrokenDarkness ? MENU_KEYS_STRIKE_EP : Spell->BaseEnergyCost;
			Active.InnateSpells.Add(Spell);
		}
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		return TestTrue(TEXT("Hero's menu is open on turn 1"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero);
	}

	bool StartTwoWeaponDuel()
	{
		if (!Orchestrator || !Menu)
		{
			return false;
		}
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Generic;
		UWeaponData *Sword = NewObject<UWeaponData>(GetTransientPackage());
		Sword->Name = TEXT("Sword");
		UWeaponData *Hammer = NewObject<UWeaponData>(GetTransientPackage());
		Hammer->Name = TEXT("Hammer");
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data, Sword);
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("Combatants spawned"), Loadout && Foe))
		{
			return false;
		}
		Hero = Loadout->GetOwner();
		MenuKeysAddLoadout(Foe);
		UInventoryComponent *Inventory = Hero->FindComponentByClass<UInventoryComponent>();
		if (!TestTrue(TEXT("a saved loadout"), Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return false;
		}
		FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		Active.PrimarySlotType = EPrimarySlotType::Weapon;
		Active.bShowPrimary = true;
		Active.PrimaryWeapon.WeaponEntry.PersistentID = FGuid::NewGuid();
		Active.SecondarySlotType = ESecondarySlotType::Weapon;
		Active.SecondaryWeapon.WeaponEntry.Weapon = Hammer;
		Active.SecondaryWeapon.WeaponEntry.PersistentID = FGuid::NewGuid();
		Inventory->Weapons.Add(Active.PrimaryWeapon.WeaponEntry);
		Inventory->Weapons.Add(Active.SecondaryWeapon.WeaponEntry);
		if (!Hero->FindComponentByClass<UInfusionVFXComponent>())
		{
			UInfusionVFXComponent *VFX = NewObject<UInfusionVFXComponent>(Hero);
			Hero->AddInstanceComponent(VFX);
			VFX->RegisterComponent();
		}
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		return TestTrue(TEXT("Hero's menu is open on turn 1"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero);
	}

	bool StartTwoFireSourcesDuel()
	{
		if (!Orchestrator || !Menu)
		{
			return false;
		}
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		Data->InnateElement = ESpellElement::Fire;
		UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
		Weapon->Name = TEXT("Sword");
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data, Weapon);
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("Combatants spawned"), Loadout && Foe))
		{
			return false;
		}
		Hero = Loadout->GetOwner();
		MenuKeysAddLoadout(Foe);
		UInventoryComponent *Inventory = Hero->FindComponentByClass<UInventoryComponent>();
		if (!TestTrue(TEXT("a saved loadout"), Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return false;
		}
		FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		Active.PrimarySlotType = EPrimarySlotType::Weapon;
		Active.bShowPrimary = true;
		Active.PrimaryWeapon.WeaponEntry.PersistentID = FGuid::NewGuid();
		Active.PrimaryWeapon.WeaponEntry.AttachedItem.Kind = EAttachedItemKind::Crystal;
		Active.PrimaryWeapon.WeaponEntry.AttachedItem.Crystal = FCrystalAttachment(MENU_KEYS_FIRE_GEM, MENU_KEYS_GEM_DURABILITY);
		Inventory->Weapons.Add(Active.PrimaryWeapon.WeaponEntry);
		UInfusionVFXComponent *VFX = NewObject<UInfusionVFXComponent>(Hero);
		Hero->AddInstanceComponent(VFX);
		VFX->RegisterComponent();
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		UCharacterDataComponent *Stats = Hero->FindComponentByClass<UCharacterDataComponent>();
		if (Stats)
		{
			Stats->MaxEP = Stats->CurrentEP = MENU_KEYS_PLENTY_EP;
		}
		return TestTrue(TEXT("Hero's menu is open on turn 1"), Stats && Menu->IsOpen() && Menu->GetCurrentActor() == Hero);
	}

	static bool HasHint(const UBattleCommandMenuWidget *View, const TCHAR *Label, const FKey &Key)
	{
		return View->GetHints().ContainsByPredicate([Label, &Key](const FBattleMenuHint &Hint)
													{ return Hint.Label.ToString() == Label && Hint.KeyId == Key; });
	}
END_DEFINE_SPEC(FCommandMenuKeysSpec)

void FCommandMenuKeysSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Orchestrator = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>() : nullptr;
		Menu = TestWorld->GetSubsystem<UCombatCommandMenuSubsystem>();
		TestNotNull(TEXT("Orchestrator"), Orchestrator);
		TestNotNull(TEXT("CommandMenu"), Menu);
	});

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

	It("an Anyone skill opens on the enemies, flips to the allies and back, and stays put when the other side is empty (B-436d)", [this]()
	{
		using namespace CommandMenuRules;
		TestEqual(TEXT("both sides: the enemies first"), DefaultAnyoneSide(true, true), ETargetType::Enemy);
		TestEqual(TEXT("no enemy left: the allies"), DefaultAnyoneSide(false, true), ETargetType::Ally);
		TestEqual(TEXT("nobody: the enemies"), DefaultAnyoneSide(false, false), ETargetType::Enemy);
		TestEqual(TEXT("enemies flip to allies"), FlippedAnyoneSide(ETargetType::Enemy, true), ETargetType::Ally);
		TestEqual(TEXT("allies flip to enemies"), FlippedAnyoneSide(ETargetType::Ally, true), ETargetType::Enemy);
		TestEqual(TEXT("an empty other side: no flip"), FlippedAnyoneSide(ETargetType::Enemy, false), ETargetType::Enemy);
	});

	It("defends from the main menu, and its cost 1 ends the turn at 0 (B-645)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		MenuKeysSpendToLastAction(Hero);
		TestTrue(TEXT("Defend key pressed the button"), Menu->PressMenuKey(EPieMenuCategory::Defend));
		TestTrue(TEXT("The turn moved on"), Orchestrator->GetCurrentActor() == Foe);
	});

	// D-258c
	It("does not defend from a submenu (D-258c)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		FPieMenuButtonData Abilities;
		Abilities.Category = EPieMenuCategory::Abilities;
		Menu->HandleSelection(Abilities);
		TestFalse(TEXT("In a submenu"), Menu->IsAtMainMenu());
		TestFalse(TEXT("Defend key does nothing"), Menu->PressMenuKey(EPieMenuCategory::Defend));
		TestTrue(TEXT("Still Hero's turn"), Orchestrator->GetCurrentActor() == Hero);
	});

	It("never defends when RB is pressed on a target screen (D-258c)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		if (!Hero->FindComponentByClass<UInfusionVFXComponent>())
		{
			FWoRTestWorld::AddComponent<UInfusionVFXComponent>(Hero);
		}
		FPieMenuButtonData Ability;
		Ability.Category = EPieMenuCategory::Ability;
		Ability.DataReference = NewObject<UAbilityData>(GetTransientPackage());
		Menu->HandleSelection(Ability);

		TArray<EPieMenuCategory> OnRB;
		for (const FCombatMenuKey &Key : ACombatPlayerController::GetMenuKeys())
		{
			if (Key.Gamepad == EKeys::Gamepad_RightShoulder)
			{
				OnRB.Add(Key.Category);
			}
		}
		if (!TestEqual(TEXT("RB is two actions"), OnRB.Num(), 2))
		{
			return;
		}
		Menu->PressMenuKey(OnRB[0]);
		Menu->PressMenuKey(OnRB[1]);
		TestEqual(TEXT("one press: one level up"), Menu->GetPendingInfusionLevel(), 1);
		Menu->PressMenuKey(OnRB[1]);
		Menu->PressMenuKey(OnRB[0]);
		TestEqual(TEXT("the other order: one more"), Menu->GetPendingInfusionLevel(), 2);
		TestTrue(TEXT("no Defend: still Hero's turn, still picking"),
				 Orchestrator->GetCurrentActor() == Hero && Menu->IsOpen() && !Menu->IsAtMainMenu());

		TArray<EPieMenuCategory> OnR;
		for (const FCombatMenuKey &Key : ACombatPlayerController::GetMenuKeys())
		{
			if (Key.Keyboard == EKeys::R)
			{
				OnR.Add(Key.Category);
			}
		}
		if (TestEqual(TEXT("R is two actions"), OnR.Num(), 2))
		{
			Menu->PressMenuKey(OnR[0]);
			Menu->PressMenuKey(OnR[1]);
			TestTrue(TEXT("R in the picker: no Defend"), Orchestrator->GetCurrentActor() == Hero && Menu->IsOpen() && !Menu->IsAtMainMenu());
			Menu->PressMenuKey(OnR[1]);
			Menu->PressMenuKey(OnR[0]);
			TestTrue(TEXT("the other order: still no Defend"), Orchestrator->GetCurrentActor() == Hero && Menu->IsOpen() && !Menu->IsAtMainMenu());
			for (int32 Step = 0; Step < MENU_KEYS_MAX_BACK_STEPS && !Menu->IsAtMainMenu(); ++Step)
			{
				Menu->HandleBack();
			}
			if (TestTrue(TEXT("back on the main menu"), Menu->IsAtMainMenu()))
			{
				MenuKeysSpendToLastAction(Hero);
				Menu->PressMenuKey(OnR[1]);
				Menu->PressMenuKey(OnR[0]);
				TestTrue(TEXT("R on the main menu: Defend, the turn moved on"), Orchestrator->GetCurrentActor() != Hero);
			}
		}
	});

	It("opens the only kind of skill at once, and Back returns to the main menu (D-258a)", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/false))
		{
			return;
		}
		TestTrue(TEXT("Skills key"), Menu->PressMenuKey(EPieMenuCategory::Skills));
		TestEqual(TEXT("straight into Abilities"), Menu->GetViewTitle().ToString(), FString(TEXT("Skills > Abilities")));
		TestTrue(TEXT("Back key"), Menu->PressMenuKey(EPieMenuCategory::Back));
		TestTrue(TEXT("the main menu"), Menu->IsAtMainMenu() && Menu->GetViewTitle().IsEmpty());
	});

	It("lists the kinds of skill by name only, and Back steps out one list at a time (D-258a, D-260)", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/true))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		TestTrue(TEXT("Skills key"), Menu->PressMenuKey(EPieMenuCategory::Skills));
		TestEqual(TEXT("the kinds"), Menu->GetViewTitle().ToString(), FString(TEXT("Skills")));
		for (const FText &Label : View->GetRowLabels())
		{
			TestFalse(FString::Printf(TEXT("no count in %s"), *Label.ToString()),
					  Label.ToString().Contains(TEXT("spells")) || Label.ToString().Contains(TEXT(" abilities")));
		}
		View->Teardown();

		FPieMenuButtonData Kind;
		Kind.Category = EPieMenuCategory::Refractions;
		Menu->HandleSelection(Kind);
		// S-70 (D-302): the schools are tabs, so the kind opens on its first school's spells, and one Back leaves it
		TestEqual(TEXT("its spells"), Menu->GetViewTitle().ToString(), FString(TEXT("Skills > Refractions")));
		Menu->PressMenuKey(EPieMenuCategory::Back);
		TestEqual(TEXT("back to the kinds"), Menu->GetViewTitle().ToString(), FString(TEXT("Skills")));
		Menu->PressMenuKey(EPieMenuCategory::Back);
		TestTrue(TEXT("back to the main menu"), Menu->IsAtMainMenu());
	});

	It("ignores Back on the main menu, so the turn keeps its menu (D-258)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		TestFalse(TEXT("Back key"), Menu->PressMenuKey(EPieMenuCategory::Back));
		TestTrue(TEXT("still open, on the main menu"), Menu->IsOpen() && Menu->IsAtMainMenu());
	});

	It("steps back out of a target screen, named for its action (D-260)", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/false))
		{
			return;
		}
		TestTrue(TEXT("Attack key"), Menu->PressMenuKey(EPieMenuCategory::Attack));
		TestEqual(TEXT("the header"), Menu->GetViewTitle().ToString(), FString(TEXT("Attack\nchoose a target")));
		TestTrue(TEXT("Back key"), Menu->PressMenuKey(EPieMenuCategory::Back));
		TestTrue(TEXT("the main menu"), Menu->IsAtMainMenu());
	});

	It("maps the pad as D-258 says: A, X, Y, B Back, RB Defend", [this]()
	{
		const auto PadOf = [](EPieMenuCategory Category)
		{
			const FCombatMenuKey *Key = ACombatPlayerController::GetMenuKeys().FindByPredicate(
				[Category](const FCombatMenuKey &Entry) { return Entry.Category == Category; });
			return Key ? Key->Gamepad : EKeys::Invalid;
		};
		TestTrue(TEXT("A Attack"), PadOf(EPieMenuCategory::Attack) == EKeys::Gamepad_FaceButton_Bottom);
		TestTrue(TEXT("X Skills"), PadOf(EPieMenuCategory::Skills) == EKeys::Gamepad_FaceButton_Left);
		TestTrue(TEXT("Y Items"), PadOf(EPieMenuCategory::Items) == EKeys::Gamepad_FaceButton_Top);
		TestTrue(TEXT("B Back"), PadOf(EPieMenuCategory::Back) == EKeys::Gamepad_FaceButton_Right);
		TestTrue(TEXT("RB Defend"), PadOf(EPieMenuCategory::Defend) == EKeys::Gamepad_RightShoulder);
		TestFalse(TEXT("no Spells key"), ACombatPlayerController::GetMenuKeysString().Contains(TEXT("IA_Combat_MenuSpells")));
	});

	It("opens Position on 4 / D-pad Up and picks a row on 1-3 / A X Y, the other hints hidden (B-588, D-263)", [this]()
	{
		const FCombatMenuKey *PositionKey = ACombatPlayerController::GetMenuKeys().FindByPredicate(
			[](const FCombatMenuKey &Key) { return Key.Category == EPieMenuCategory::MoveRow; });
		TestTrue(TEXT("4 / D-pad Up"), PositionKey && PositionKey->Keyboard == EKeys::Four && PositionKey->Gamepad == EKeys::Gamepad_DPad_Up);
		if (!StartDuel())
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		Menu->RefreshMenu();
		const auto CountHints = [View]()
		{
			TArray<FString> Lines;
			View->GetCommandMenuString().ParseIntoArrayLines(Lines);
			return Lines.FilterByPredicate([](const FString &Line) { return Line.Contains(TEXT("] hint ")); }).Num();
		};
		const FString Main = View->GetCommandMenuString();
		TestTrue(TEXT("one Position hint with its key"), Main.Contains(TEXT("hint [4] Position")));
		TestFalse(TEXT("no Step Forward / Back"), Main.Contains(TEXT("Step Forward")) || Main.Contains(TEXT("Step Back")));

		TestTrue(TEXT("Position key"), Menu->PressMenuKey(EPieMenuCategory::MoveRow));
		TestTrue(TEXT("the picker"), Menu->IsPositionPickerOpen());
		TestEqual(TEXT("its header"), Menu->GetViewTitle().ToString(), FString(TEXT("Position")));
		const FString Picker = View->GetCommandMenuString();
		TestTrue(TEXT("Front on 1"), Picker.Contains(TEXT("[1] Front Row")));
		TestTrue(TEXT("Middle marked, no key"), Picker.Contains(TEXT("Middle Row  (You are here.) (greyed)")));
		TestTrue(TEXT("Back on 3"), Picker.Contains(TEXT("[3] Back Row")));
		TestEqual(TEXT("only Back stays a hint"), CountHints(), 1);
		TestFalse(TEXT("the marked row's key does nothing"), Menu->PressMenuKey(EPieMenuCategory::Skills));

		TestTrue(TEXT("3 picks the back row"), Menu->PressMenuKey(EPieMenuCategory::Items));
		FCombatGridPosition Position;
		const UCombatGridSubsystem *Grid = TestWorld->GetSubsystem<UCombatGridSubsystem>();
		TestTrue(TEXT("moved to the back"), Grid && Grid->GetActorPosition(Hero, Position) && Position.Row == ECombatRow::Back);
		TestTrue(TEXT("the main menu again, still the hero's turn"), Menu->IsAtMainMenu() && Orchestrator->GetCurrentActor() == Hero);
		TestTrue(TEXT("Position greyed with why"), View->GetCommandMenuString().Contains(TEXT("Position  (Already moved this turn.) (greyed)")));
		TestFalse(TEXT("its key does nothing now"), Menu->PressMenuKey(EPieMenuCategory::MoveRow));
	});

	It("attacks the highlighted target on 1 / A again, and opens the next Attack on it while it lives (B-582, D-266)", [this]()
	{
		if (!Orchestrator || !Menu)
		{
			return;
		}
		Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *SecondFoe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("Combatants spawned"), Hero && Foe && SecondFoe))
		{
			return;
		}
		MenuKeysAddLoadout(Hero);
		MenuKeysAddLoadout(Foe);
		MenuKeysAddLoadout(SecondFoe);
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe, SecondFoe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		if (!TestTrue(TEXT("Hero's menu is open on turn 1"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero))
		{
			return;
		}
		const auto OpenAttack = [this]()
		{
			FPieMenuButtonData Attack;
			Attack.Category = EPieMenuCategory::Attack;
			Menu->HandleSelection(Attack);
			return Menu->GetHighlightedTarget();
		};

		AActor *Default = OpenAttack();
		TestEqual(TEXT("two targets"), Menu->GetHighlightTargetCount(), 2);
		TestNull(TEXT("nothing remembered yet"), Menu->GetLastAttackTarget(Hero));
		AActor *Other = Default == Foe ? SecondFoe : Foe;
		if (!TestTrue(TEXT("the first target by default"), Default == Foe || Default == SecondFoe))
		{
			return;
		}
		Menu->HighlightTarget(Other);
		TestTrue(TEXT("1 again is taken in the Attack picker"), Menu->PressMenuKey(EPieMenuCategory::Attack));
		TestNull(TEXT("and leaves it: the attack is sent"), Menu->GetHighlightedTarget());
		TestTrue(TEXT("on the highlighted target, which is remembered"), Menu->GetLastAttackTarget(Hero) == Other);
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);

		UCharacterDataComponent *OtherData = Other->FindComponentByClass<UCharacterDataComponent>();
		if (!TestTrue(TEXT("the target survived the hit"), OtherData && OtherData->bIsAlive))
		{
			return;
		}
		Menu->OpenForActor(Hero);
		TestTrue(TEXT("the hero's menu"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero);
		TestTrue(TEXT("the next Attack opens on the last target"), OpenAttack() == Other);
		Menu->HandleBack();
		OtherData->bIsAlive = false;
		TestTrue(TEXT("a dead last target: the default again"), OpenAttack() == Default);
		Menu->HandleBack();

		Menu->SetCombatOrchestrator(Orchestrator);
		TestNull(TEXT("forgotten with the fight"), Menu->GetLastAttackTarget(Hero));
	});

	It("confirms the highlighted target on Enter / Space in a target picker, and nowhere else (B-582b, D-267)", [this]()
	{
		const FString Keys = ACombatPlayerController::GetMenuKeysString();
		TestTrue(TEXT("Enter, its own action"), Keys.Contains(TEXT("IA_Combat_MenuConfirm (")) && Keys.Contains(EKeys::Enter.GetDisplayName().ToString()));
		TestTrue(TEXT("Space, its own action"), Keys.Contains(TEXT("IA_Combat_MenuConfirmSpace (")) && Keys.Contains(EKeys::SpaceBar.GetDisplayName().ToString()));
		if (!StartSkilledDuel(/*bTwoKinds=*/false))
		{
			return;
		}
		TestFalse(TEXT("nothing on the main menu"), Menu->PressMenuKey(EPieMenuCategory::Target));
		TestTrue(TEXT("still the main menu"), Menu->IsAtMainMenu());

		FPieMenuButtonData Position;
		Position.Category = EPieMenuCategory::MoveRow;
		Menu->HandleSelection(Position);
		TestFalse(TEXT("nothing in the Position picker"), Menu->PressMenuKey(EPieMenuCategory::Target));
		TestTrue(TEXT("still in it"), Menu->IsPositionPickerOpen());
		Menu->HandleBack();

		FPieMenuButtonData Ability;
		Ability.Category = EPieMenuCategory::Ability;
		Ability.DataReference = NewObject<UAbilityData>(GetTransientPackage());
		Menu->HandleSelection(Ability);
		TestTrue(TEXT("an ability's target picker, on the foe"), Menu->GetHighlightedTarget() == Foe);
		TestFalse(TEXT("1 is the Attack picker's only"), Menu->PressMenuKey(EPieMenuCategory::Attack));
		TestTrue(TEXT("Enter / Space picks the highlighted foe there too"), Menu->PressMenuKey(EPieMenuCategory::Target));
		TestNull(TEXT("and leaves the picker"), Menu->GetHighlightedTarget());
	});

	It("S-130: Enter / Space confirm a group pick (Self) too, as a click on its one row does", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/false))
		{
			return;
		}
		UAbilityData *Rally = NewObject<UAbilityData>(GetTransientPackage());
		Rally->TargetType = ETargetType::Self;
		FPieMenuButtonData Ability;
		Ability.Category = EPieMenuCategory::Ability;
		Ability.DataReference = Rally;
		Menu->HandleSelection(Ability);
		if (!TestTrue(TEXT("a Self pick: the target step, not a single-target picker"),
					  Menu->CurrentDepth == ECombatMenuDepth::TargetSelection && !Menu->IsSingleTargetPickerOpen()))
		{
			return;
		}
		TestTrue(TEXT("Enter / Space confirms it"), Menu->PressMenuKey(EPieMenuCategory::Target));
		TestTrue(TEXT("and leaves the pick"), Menu->CurrentDepth != ECombatMenuDepth::TargetSelection);
	});

	It("S-130: the pad's A confirms a group pick (All enemies) too", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/false))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		Menu->RefreshMenu();
		UAbilityData *Sweep = NewObject<UAbilityData>(GetTransientPackage());
		Sweep->TargetCount = ETargetCount::All;
		FPieMenuButtonData Ability;
		Ability.Category = EPieMenuCategory::Ability;
		Ability.DataReference = Sweep;
		Menu->HandleSelection(Ability);
		if (!TestTrue(TEXT("an All pick: the target step, not a single-target picker"),
					  Menu->CurrentDepth == ECombatMenuDepth::TargetSelection && !Menu->IsSingleTargetPickerOpen()))
		{
			return;
		}
		TestTrue(TEXT("A confirms it"), ACombatPlayerController::PressMenuNav(View, Menu, EBattleMenuNav::PadAccept));
		TestTrue(TEXT("and leaves the pick"), Menu->CurrentDepth != ECombatMenuDepth::TargetSelection);
	});

	It("opens the Attack step small, and 2 / 3 open the weapon and infusion lines, not Skills / Items (B-592, D-268)", [this]()
	{
		if (!StartTwoWeaponDuel())
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		TestTrue(TEXT("two weapons"), Menu->GetCurrentCapabilities().bCanSwitchWeapon);
		FPieMenuButtonData Attack;
		Attack.Category = EPieMenuCategory::Attack;
		Attack.DisplayName = FText::FromString(TEXT("Attack"));
		Menu->HandleSelection(Attack);

		FTargetPanelView Panel = View->GetPanel();
		TestTrue(TEXT("the panel shows"), Panel.bShown && Panel.Open == ETargetPanelLine::None);
		TestTrue(TEXT("small: no weapon, element or level chips"), Panel.Weapons.IsEmpty() && Panel.Elements.IsEmpty() && Panel.Levels.IsEmpty());
		TestTrue(TEXT("the summary names the weapon"), Panel.Summary.ToString().StartsWith(TEXT("Sword")));
		TestEqual(TEXT("B-599: no infusion, no infusion line (was No infusion)"), Panel.Summary.ToString(), FString(TEXT("Sword")));
		TestTrue(TEXT("hint 2 Weapon"), HasHint(View, TEXT("Weapon"), EKeys::Two));
		TestTrue(TEXT("hint 3 Infusion (the source is None: no element to name, B-599)"), HasHint(View, TEXT("Infusion"), EKeys::Three));
		TestFalse(TEXT("no infusion key hints while it is closed"), HasHint(View, TEXT("Level"), EKeys::T));

		TestTrue(TEXT("2 / X: the weapon line"), Menu->PressMenuKey(EPieMenuCategory::Skills));
		Panel = View->GetPanel();
		TestTrue(TEXT("not Skills: still the Attack step"), Panel.bShown && Menu->GetHighlightedTarget() == Foe);
		TestEqual(TEXT("its heading"), View->GetTitle().ToString(), FString(TEXT("Attack\nweapon")));
		if (TestEqual(TEXT("both weapons"), Panel.Weapons.Num(), 2))
		{
			TestEqual(TEXT("Sword first"), Panel.Weapons[0].ToString(), FString(TEXT("Sword")));
			TestEqual(TEXT("in hand"), Panel.ActiveWeapon, 0);
		}
		TestTrue(TEXT("only the weapon line"), Panel.Elements.IsEmpty() && Panel.Levels.IsEmpty());
		TestTrue(TEXT("hint 2 Next weapon"), HasHint(View, TEXT("Next weapon"), EKeys::Two));

		TestTrue(TEXT("2 / X again: the next weapon"), Menu->PressMenuKey(EPieMenuCategory::Skills));
		Panel = View->GetPanel();
		TestTrue(TEXT("the Hammer in hand, the line still open"), Panel.Open == ETargetPanelLine::Weapon && Panel.ActiveWeapon == 1);
		TestTrue(TEXT("the summary follows"), Panel.Summary.ToString().StartsWith(TEXT("Hammer")));
		TestTrue(TEXT("2 / X a third time"), Menu->PressMenuKey(EPieMenuCategory::Skills));
		TestEqual(TEXT("wraps back to the Sword"), View->GetPanel().ActiveWeapon, 0);
		Menu->PressMenuKey(EPieMenuCategory::Skills);
		TestEqual(TEXT("and on to the Hammer"), View->GetPanel().ActiveWeapon, 1);

		TestTrue(TEXT("3 / Y: the infusion lines"), Menu->PressMenuKey(EPieMenuCategory::Items));
		Panel = View->GetPanel();
		TestTrue(TEXT("not Items: the infusion line, the weapon line hidden"), Panel.Open == ETargetPanelLine::Infusion && Panel.Weapons.IsEmpty());
		TestEqual(TEXT("its heading"), View->GetTitle().ToString(), FString(TEXT("Attack\ninfusion")));
		TestEqual(TEXT("levels none, I, II"), Panel.Levels.Num(), MENU_KEYS_INFUSION_LEVELS);
		TestTrue(TEXT("hint T Level while it is open"), HasHint(View, TEXT("Level"), EKeys::T));
		TestTrue(TEXT("T steps the level, as now"), Menu->PressMenuKey(EPieMenuCategory::CycleLevel));
		TestEqual(TEXT("the level chip follows"), View->GetPanel().ActiveLevel, 1);
		TestEqual(TEXT("B-599: source None, so the heading names no element"), View->GetTitle().ToString(), FString(TEXT("Attack\ninfusion")));
		const TArray<FText> Sources = View->GetPanel().Elements;
		if (!TestTrue(TEXT("a second source to pick"), Sources.Num() > 1)) return;
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Element, 1);
		const FString Source = Sources[1].ToString();
		TestEqual(TEXT("B-599: the infused action's heading names its source"), View->GetTitle().ToString(), FString::Printf(TEXT("Attack (%s)\ninfusion"), *Source));
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Level, 0);
		TestEqual(TEXT("B-599: a source at level 0 is no infusion, the heading bare"), View->GetTitle().ToString(), FString(TEXT("Attack\ninfusion")));
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Level, 1);

		TestTrue(TEXT("3 / Y again closes it"), Menu->PressMenuKey(EPieMenuCategory::Items));
		Panel = View->GetPanel();
		TestTrue(TEXT("back to the small panel"), Panel.Open == ETargetPanelLine::None && Panel.Levels.IsEmpty());
		TestTrue(TEXT("its summary has the level"), Panel.Summary.ToString().Contains(TEXT("Lv I")));
		TestEqual(TEXT("B-599: Attack (source), then choose a target"), View->GetTitle().ToString(), FString::Printf(TEXT("Attack (%s)\nchoose a target"), *Source));
		TestTrue(TEXT("B-599: hint 3 names the source"), HasHint(View, *FString::Printf(TEXT("%s infusion"), *Source), EKeys::Three));
		Menu->PressMenuKey(EPieMenuCategory::Skills);
		Menu->PressMenuKey(EPieMenuCategory::Back);
		TestTrue(TEXT("Back closes an open line first"), View->GetPanel().bShown && View->GetPanel().Open == ETargetPanelLine::None);
		for (const FText &Label : View->GetRowLabels())
		{
			TestFalse(TEXT("no size line"), Label.ToString().Contains(TEXT("Size")));
			TestFalse(TEXT("no backlash line"), Label.ToString().Contains(TEXT("backlash")));
		}
	});

	It("B-649 (D-283): a skill's target step has no weapon switch; 2 / X and 6 / L3 do nothing there, and the weapon stays", [this]()
	{
		if (!StartTwoWeaponDuel())
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		TestTrue(TEXT("two weapons"), Menu->GetCurrentCapabilities().bCanSwitchWeapon);
		const FString InHand = Menu->GetCurrentCapabilities().ActiveWeaponName;

		FPieMenuButtonData Ability;
		Ability.Category = EPieMenuCategory::Ability;
		Ability.DisplayName = FText::FromString(TEXT("Strike"));
		Ability.DataReference = NewObject<UAbilityData>(GetTransientPackage());
		Menu->HandleSelection(Ability);
		if (!TestTrue(TEXT("the skill's target step, on the foe"), Menu->GetHighlightedTarget() == Foe))
		{
			return;
		}
		TestFalse(TEXT("no Weapon hint: the skill belongs to its weapon"), HasHint(View, TEXT("Weapon"), EKeys::Two));
		TestFalse(TEXT("2 / X does nothing"), Menu->PressMenuKey(EPieMenuCategory::Skills));
		TestFalse(TEXT("6 / L3 does nothing"), Menu->PressMenuKey(EPieMenuCategory::SwitchWeapon));
		TestEqual(TEXT("the same weapon in hand"), Menu->GetCurrentCapabilities().ActiveWeaponName, InHand);
		TestTrue(TEXT("still the skill's step, the panel small"), Menu->GetHighlightedTarget() == Foe && View->GetPanel().Open == ETargetPanelLine::None);

		Menu->HandleBack();
		FPieMenuButtonData Attack;
		Attack.Category = EPieMenuCategory::Attack;
		Attack.DisplayName = FText::FromString(TEXT("Attack"));
		Menu->HandleSelection(Attack);
		TestTrue(TEXT("the Attack step: hint 2 Weapon"), HasHint(View, TEXT("Weapon"), EKeys::Two));
	});

	It("B-644 (D-281): one chip per element; a click, R and A / D pick it; W / S move through the chip lines and the target", [this]()
	{
		if (!StartTwoFireSourcesDuel())
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		const TSharedRef<SWidget> Built = View->TakeWidget();
		ON_SCOPE_EXIT { View->Teardown(); };
		FPieMenuButtonData Attack;
		Attack.Category = EPieMenuCategory::Attack;
		Attack.DisplayName = FText::FromString(TEXT("Attack"));
		Menu->HandleSelection(Attack);
		TestTrue(TEXT("3 / Y: the infusion line"), Menu->PressMenuKey(EPieMenuCategory::Items));
		const TArray<FText> Elements = View->GetPanel().Elements;
		const int32 Fire = Elements.IndexOfByPredicate([](const FText &Chip) { return Chip.ToString().Contains(TEXT("\u00D72")); });
		if (!TestTrue(TEXT("Innate and the Garnet share one chip, x2 (ED-51)"), Elements.IsValidIndex(Fire)))
		{
			return;
		}
		TestEqual(TEXT("one chip per element: None, Raw, Fire x2 (was one per source)"), Elements.Num(), MENU_KEYS_STACKED_CHIPS);
		for (const FText &Element : Elements)
		{
			TestFalse(TEXT("a chip names the element only, no piece"), Element.ToString().Contains(TEXT("\u00B7")));
		}
		const int32 ElementLine = static_cast<int32>(ETargetPanelChoice::Element);
		const int32 LevelLine = static_cast<int32>(ETargetPanelChoice::Level);
		TestEqual(TEXT("the line opens lit on its element chips"), View->GetLitChipLine(), ElementLine);

		UButton *Chip = View->GetChipButton(ElementLine, Fire);
		if (!TestNotNull(TEXT("the Fire chip is built"), Chip))
		{
			return;
		}
		TestTrue(TEXT("Crown's bug: a shown chip takes clicks (was SelfHitTestInvisible)"), Chip->GetVisibility() == ESlateVisibility::Visible);
		Chip->OnClicked.Broadcast();
		TestEqual(TEXT("the click picks Fire"), View->GetPanel().ActiveElement, Fire);
		TestTrue(TEXT("the sources line names both Fire pieces"), View->GetPanel().ElementSources.ToString().Contains(TEXT(" + ")));

		const int32 AfterFire = (Fire + 1) % MENU_KEYS_STACKED_CHIPS;
		TestTrue(TEXT("R steps the element"), Menu->PressMenuKey(EPieMenuCategory::CycleSource));
		TestEqual(TEXT("R: the next element, not Fire's second source"), View->GetPanel().ActiveElement, AfterFire);
		for (int32 Press = 1; Press < MENU_KEYS_STACKED_CHIPS; ++Press)
		{
			Menu->PressMenuKey(EPieMenuCategory::CycleSource);
		}
		TestEqual(TEXT("R, once per chip: back on Fire"), View->GetPanel().ActiveElement, Fire);
		View->MoveAcross(1);
		TestEqual(TEXT("D: the next element"), View->GetPanel().ActiveElement, AfterFire);
		View->MoveAcross(-1);
		TestEqual(TEXT("A: back on Fire"), View->GetPanel().ActiveElement, Fire);
		TestEqual(TEXT("a pick keeps the line lit"), View->GetLitChipLine(), ElementLine);

		View->MoveLitRow(1);
		TestEqual(TEXT("S: the level chips"), View->GetLitChipLine(), LevelLine);
		View->MoveAcross(1);
		TestEqual(TEXT("D on the level line: Lv I"), View->GetPanel().ActiveLevel, 1);
		TestTrue(TEXT("T still steps the level"), Menu->PressMenuKey(EPieMenuCategory::CycleLevel));
		TestEqual(TEXT("Lv II"), View->GetPanel().ActiveLevel, MENU_KEYS_INFUSION_LEVELS - 1);
		TestEqual(TEXT("the element stays Fire"), View->GetPanel().ActiveElement, Fire);
		View->MoveLitRow(1);
		TestEqual(TEXT("S past the chips: the field's target"), View->GetLitChipLine(), static_cast<int32>(INDEX_NONE));
		TestEqual(TEXT("still marked"), Menu->GetHighlightedTarget(), Foe);
		View->MoveLitRow(-1);
		TestEqual(TEXT("W: back on the level chips"), View->GetLitChipLine(), LevelLine);
		View->MoveLitRow(-1);
		TestEqual(TEXT("W: the element chips"), View->GetLitChipLine(), ElementLine);
		View->MoveLitRow(-1);
		TestEqual(TEXT("W from the top wraps onto the field's target"), View->GetLitChipLine(), static_cast<int32>(INDEX_NONE));
		View->MoveLitRow(1);
		TestEqual(TEXT("S from the target wraps to the element chips"), View->GetLitChipLine(), ElementLine);

		TestTrue(TEXT("E with a chip line lit picks the marked target"), View->PressLitRow());
		TestNull(TEXT("and leaves the picker"), Menu->GetHighlightedTarget());
	});

	It("B-599: names an infused action's element in its title and on the infusion button", [this]()
	{
		const FText Strike = FText::FromString(TEXT("Force Strike"));
		const FText Fire = FText::FromString(TEXT("Fire"));
		TestEqual(TEXT("infused: the element in brackets"), UCombatCommandMenuSubsystem::MakeInfusedActionName(Strike, Fire).ToString(), FString(TEXT("Force Strike (Fire)")));
		TestEqual(TEXT("no infusion: the bare name"), UCombatCommandMenuSubsystem::MakeInfusedActionName(Strike, FText::GetEmpty()).ToString(), FString(TEXT("Force Strike")));
		TestEqual(TEXT("the button names the source"), UCombatCommandMenuSubsystem::MakeInfusionButtonName(Fire, true).ToString(), FString(TEXT("Fire infusion")));
		TestEqual(TEXT("level only"), UCombatCommandMenuSubsystem::MakeInfusionButtonName(Fire, false).ToString(), FString(TEXT("Fire infusion level")));
		TestEqual(TEXT("no source named"), UCombatCommandMenuSubsystem::MakeInfusionButtonName(FText::GetEmpty(), true).ToString(), FString(TEXT("Infusion")));
		TestEqual(TEXT("no source, level only"), UCombatCommandMenuSubsystem::MakeInfusionButtonName(FText::GetEmpty(), false).ToString(), FString(TEXT("Infusion level")));
	});

	It("shows no element for a spell of one fixed element, only its level (B-592, D-268)", [this]()
	{
		if (!StartTwoWeaponDuel())
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		FPieMenuButtonData Spell;
		Spell.Category = EPieMenuCategory::Spell;
		Spell.DisplayName = FText::FromString(TEXT("Shade Lance"));
		Spell.DataReference = NewObject<USpellData>(GetTransientPackage());
		Menu->HandleSelection(Spell);
		if (!TestTrue(TEXT("the spell's target step"), View->GetPanel().bShown))
		{
			return;
		}
		TestFalse(TEXT("no weapon hint for a spell"), HasHint(View, TEXT("Weapon"), EKeys::Two));
		TestTrue(TEXT("hint 3 Infusion level"), HasHint(View, TEXT("Infusion level"), EKeys::Three));
		TestTrue(TEXT("3 / Y"), Menu->PressMenuKey(EPieMenuCategory::Items));
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Level, 2);
		const FTargetPanelView Panel = View->GetPanel();
		TestTrue(TEXT("no element line"), Panel.Elements.IsEmpty());
		TestEqual(TEXT("only the level line"), Panel.Levels.Num(), MENU_KEYS_INFUSION_LEVELS);
		TestEqual(TEXT("a level chip click picks it"), Panel.ActiveLevel, 2);
		TestFalse(TEXT("no element key hint"), HasHint(View, TEXT("Element"), EKeys::R));
		Menu->PressMenuKey(EPieMenuCategory::Items);
		TestEqual(TEXT("the summary is the level alone"), View->GetPanel().Summary.ToString(), FString(TEXT("Lv II")));
	});

	It("S-70: a list shows 3 rows a page; Down crosses pages, A / D and the wheel flip them, wrapping; the page mark shows only past one page", [this]()
	{
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		constexpr int32 ItemRows = 7;
		constexpr int32 GreyedRow = 4;
		TArray<FPieMenuButtonData> Buttons;
		for (int32 Index = 0; Index < ItemRows; ++Index)
		{
			FPieMenuButtonData &Row = Buttons.AddDefaulted_GetRef();
			Row.ButtonID = FString::Printf(TEXT("Item%d"), Index);
			Row.DisplayName = FText::AsNumber(Index);
			Row.Category = EPieMenuCategory::Item;
			Row.bEnabled = Index != GreyedRow;
		}
		FPieMenuButtonData &Back = Buttons.AddDefaulted_GetRef();
		Back.Category = EPieMenuCategory::Back;
		Back.bEnabled = true;
		View->ShowRowsForTest(Buttons);

		TestEqual(TEXT("7 rows: 3 pages (Back is a corner hint)"), View->GetPageCount(), 3);
		TestTrue(TEXT("the first page"), View->GetPageRows() == TArray<int32>({0, 1, 2}));
		TestEqual(TEXT("its mark"), View->GetPageMark().ToString(), FString(TEXT("1/3")));
		TestEqual(TEXT("the first row lit"), View->GetLitRow(), 0);
		View->MoveLitRow(1);
		View->MoveLitRow(1);
		TestEqual(TEXT("Down stays on the page"), View->GetPage(), 0);
		View->MoveLitRow(1);
		TestTrue(TEXT("Down off the page's edge: the next page, its first row"), View->GetPage() == 1 && View->GetLitRow() == 3);
		View->MoveLitRow(1);
		TestTrue(TEXT("a greyed row is skipped"), View->GetLitRow() == 5 && View->GetPage() == 1);
		View->MoveAcross(1);
		TestTrue(TEXT("D: the last page, its first row"), View->GetPage() == 2 && View->GetLitRow() == 6 && View->GetPageRows() == TArray<int32>({6}));
		TestEqual(TEXT("its mark"), View->GetPageMark().ToString(), FString(TEXT("3/3")));
		TestEqual(TEXT("two dim empty slots keep the short last page three rows tall"), View->GetEmptySlotCount(), 2);
		View->MoveAcross(1);
		TestEqual(TEXT("a full page has no empty slot"), View->GetEmptySlotCount(), 0);
		TestTrue(TEXT("D past the last page wraps to the first"), View->GetPage() == 0 && View->GetLitRow() == 0);
		View->MoveLitRow(-1);
		TestTrue(TEXT("Up off the first row wraps to the last page"), View->GetPage() == 2 && View->GetLitRow() == 6);
		View->FlipPage(-1);
		TestEqual(TEXT("A: back a page"), View->GetPage(), 1);
		TestTrue(TEXT("a row on another page isn't lit"), View->GetPageRows().Contains(View->GetLitRow()));
		TestTrue(TEXT("wor.UI.Print shows the page"), View->GetCommandMenuString().Contains(TEXT("page=2/3")));

		Buttons.SetNum(ItemRows - 4);
		View->ShowRowsForTest(Buttons);
		TestEqual(TEXT("3 rows: one page"), View->GetPageCount(), 1);
		TestTrue(TEXT("no page mark"), View->GetPageMark().IsEmpty());
		TestEqual(TEXT("and no empty slots"), View->GetEmptySlotCount(), 0);
		View->MoveAcross(1);
		TestEqual(TEXT("A / D do nothing on one page"), View->GetPage(), 0);

		// a page of greyed rows (S-70 review)
		constexpr int32 GreyedPageRows = 6;
		Buttons.SetNum(GreyedPageRows);
		for (int32 Index = 0; Index < GreyedPageRows; ++Index)
		{
			Buttons[Index].bEnabled = Index >= UBattleCommandMenuWidget::ROWS_PER_PAGE;
		}
		View->ShowRowsForTest(Buttons);
		TestTrue(TEXT("a new list whose first page is all greyed lights the first row it can, on its page"), View->GetLitRow() == 3 && View->GetPage() == 1);
		for (int32 Index = 0; Index < GreyedPageRows; ++Index)
		{
			Buttons[Index].bEnabled = Index < UBattleCommandMenuWidget::ROWS_PER_PAGE;
		}
		View->ShowRowsForTest(Buttons);
		TestTrue(TEXT("a refresh that greys the lit row's page keeps that page, unlit"), View->GetPage() == 1 && View->GetLitRow() == INDEX_NONE);
		View->FlipPage(1);
		TestTrue(TEXT("a flip to the first page lights its first row"), View->GetPage() == 0 && View->GetLitRow() == 0);
		View->FlipPage(1);
		TestTrue(TEXT("flipped to a page of greyed rows: shown, none lit"), View->GetPage() == 1 && View->GetLitRow() == INDEX_NONE);
		View->ShowRowsForTest(Buttons);
		TestTrue(TEXT("a refresh keeps that page, unlit"), View->GetPage() == 1 && View->GetLitRow() == INDEX_NONE);
	});

	It("keeps a greyed main-menu row's key chip and gives greyed Skills no reason line (B-582c, Crown)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		Menu->RefreshMenu();
		const FText *Skills = View->GetRowLabels().FindByPredicate([](const FText &Label) { return Label.ToString().Contains(TEXT("Skills")); });
		if (TestNotNull(TEXT("a Skills row"), Skills))
		{
			TestTrue(TEXT("greyed Skills keeps its key chip"), Skills->ToString().StartsWith(TEXT("[")));
			TestFalse(TEXT("and has no reason line"), Skills->ToString().Contains(TEXT("(")));
		}
		const FText *Attack = View->GetRowLabels().FindByPredicate([](const FText &Label) { return Label.ToString().Contains(TEXT("Attack")); });
		TestTrue(TEXT("greyed Attack keeps its key chip too"), Attack && Attack->ToString().StartsWith(TEXT("[")));
	});

	It("moves the lit row with W / S (wrapping), opens it with D, picks a target with D, backs out with A (B-582c, D-269)", [this]()
	{
		if (!StartSkilledDuel(true))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		Menu->RefreshMenu();
		const auto LitLabel = [View]()
		{
			const int32 Lit = View->GetLitRow();
			return View->GetRowLabels().IsValidIndex(Lit) ? View->GetRowLabels()[Lit].ToString() : FString();
		};
		TestTrue(TEXT("the main menu opens lit on its first row, Attack"), LitLabel().Contains(TEXT("Attack")));
		View->MoveLitRow(-1);
		const FString Last = LitLabel();
		TestTrue(TEXT("W from the first wraps to the last row"), Last.Contains(TEXT("Skills")));
		View->MoveLitRow(1);
		TestTrue(TEXT("S from the last wraps to the first"), LitLabel().Contains(TEXT("Attack")));
		View->MoveLitRow(1);
		TestTrue(TEXT("S skips greyed Items and wraps to Skills"), LitLabel().Contains(TEXT("Skills")));
		View->MoveLitRow(1);
		TestTrue(TEXT("wor.UI.Print shows the lit row"), View->GetCommandMenuString().Contains(FString::Printf(TEXT("lit=%d"), View->GetLitRow())));

		TestFalse(TEXT("A (Back) on the main menu does nothing"), Menu->PressMenuKey(EPieMenuCategory::Back));
		TestTrue(TEXT("still the main menu"), Menu->IsOpen() && Menu->IsAtMainMenu());

		TestTrue(TEXT("D opens the lit row, as its key"), View->PressLitRow());
		TestEqual(TEXT("the Attack picker, on the foe"), Menu->GetHighlightedTarget(), Foe);
		TestEqual(TEXT("the foe's row is lit"), View->GetRowTarget(View->GetLitRow()), Foe);
		TestTrue(TEXT("A goes back one step"), Menu->PressMenuKey(EPieMenuCategory::Back));
		TestTrue(TEXT("to the main menu"), Menu->IsAtMainMenu());
		TestTrue(TEXT("Back re-lights the row you came from, Attack"), LitLabel().Contains(TEXT("Attack")));

		View->MoveLitRow(1);
		TestTrue(TEXT("D opens Skills"), View->PressLitRow() && !Menu->IsAtMainMenu());
		const FString Kind = LitLabel();
		TestTrue(TEXT("the kinds list opens lit on its first, Abilities"), Kind.Contains(TEXT("Abilities")));
		const FText KindsTitle = View->GetTitle();
		TestTrue(TEXT("D opens the kind"), View->PressLitRow() && !View->GetTitle().EqualTo(KindsTitle));
		TestFalse(TEXT("its list opens lit"), LitLabel().IsEmpty());
		TestTrue(TEXT("Back to the kinds"), Menu->PressMenuKey(EPieMenuCategory::Back) && View->GetTitle().EqualTo(KindsTitle));
		TestEqual(TEXT("on the kind you opened"), LitLabel(), Kind);
		TestTrue(TEXT("Back to the main menu"), Menu->PressMenuKey(EPieMenuCategory::Back) && Menu->IsAtMainMenu());
		TestTrue(TEXT("on Skills"), LitLabel().Contains(TEXT("Skills")));

		MenuKeysSpendToLastAction(Hero);
		TestTrue(TEXT("the hero defends"), Menu->PressMenuKey(EPieMenuCategory::Defend));
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		MenuKeysSpendToLastAction(Foe);
		TestTrue(TEXT("the foe defends"), Menu->GetCurrentActor() == Foe && Menu->PressMenuKey(EPieMenuCategory::Defend));
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		TestTrue(TEXT("the hero's next turn"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero && Menu->IsAtMainMenu());
		TestTrue(TEXT("opens lit on its first row, Attack"), LitLabel().Contains(TEXT("Attack")));

		View->PressLitRow();
		TestTrue(TEXT("D on a target row picks it, as Enter"), View->PressLitRow());
		TestNull(TEXT("and leaves the picker"), Menu->GetHighlightedTarget());

		const FString Keys = ACombatPlayerController::GetMenuKeysString();
		TestTrue(TEXT("W / S / E and A / D are bound"), Keys.Contains(TEXT("IA_Combat_MenuRowUp")) && Keys.Contains(TEXT("IA_Combat_MenuRowDown")) &&
															Keys.Contains(TEXT("IA_Combat_MenuForward")) && Keys.Contains(TEXT("IA_Combat_MenuLeft")) &&
															Keys.Contains(TEXT("IA_Combat_MenuRight")));
		// S-92
		TestTrue(TEXT("the arrows are bound as W / S / A / D"), Keys.Contains(FString::Printf(TEXT("IA_Combat_MenuRowUpArrow (as W, B-582c): %s"), *EKeys::Up.GetDisplayName().ToString())) &&
																	 Keys.Contains(FString::Printf(TEXT("IA_Combat_MenuRowDownArrow (as S, B-582c): %s"), *EKeys::Down.GetDisplayName().ToString())) &&
																	 Keys.Contains(TEXT("IA_Combat_MenuLeftArrow")) && Keys.Contains(TEXT("IA_Combat_MenuRightArrow")));
		TestEqual(TEXT("the key hints still show S, not the arrow"), ACombatPlayerController::GetMenuNavKey(EBattleMenuNav::RowDown, false), EKeys::S);
		// D-281, D-269
		TestTrue(TEXT("E is forward"), Keys.Contains(TEXT("IA_Combat_MenuForward (open the lit row; in a target pick, pick the marked target, B-582c): E")));
		const TArray<FCombatMenuKey> &MenuKeys = ACombatPlayerController::GetMenuKeys();
		const FCombatMenuKey *BackQ = MenuKeys.FindByPredicate([](const FCombatMenuKey &Key) { return Key.Keyboard == EKeys::Q; });
		TestTrue(TEXT("Q is a Back key"), BackQ && BackQ->Category == EPieMenuCategory::Back);
		TestFalse(TEXT("A, D and E are no menu category key (A was Back)"),
				  MenuKeys.ContainsByPredicate([](const FCombatMenuKey &Key) { return Key.Keyboard == EKeys::A || Key.Keyboard == EKeys::D || Key.Keyboard == EKeys::E; }));
		const FCombatMenuKey *FirstBack = MenuKeys.FindByPredicate([](const FCombatMenuKey &Key) { return Key.Category == EPieMenuCategory::Back; });
		TestTrue(TEXT("the Back hint still names Backspace"), FirstBack && FirstBack->Keyboard == EKeys::BackSpace);
	});

	It("colours the selector with the acting character's element or class, readable with white text (B-582c, Crown)", [this]()
	{
		if (!StartSkilledDuel(false))
		{
			return;
		}
		UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
		UCharacterDataComponent *FoeData = Foe->FindComponentByClass<UCharacterDataComponent>();
		if (!TestTrue(TEXT("both have character data"), HeroData && HeroData->CharacterData && FoeData && FoeData->CharacterData))
		{
			return;
		}
		HeroData->CharacterData->InnateElement = ESpellElement::Water;
		FoeData->CharacterData->CharacterClass = ECharacterClass::Generic;
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		const TSharedRef<SWidget> Built = View->TakeWidget();
		Menu->RefreshMenu();
		FLinearColor Fill, Outline;
		UBattleCommandMenuWidget::MakeSelectorColours(ElementColors::Water, Fill, Outline);
		TestEqual(TEXT("the Caster's selector is its element, Water"), View->GetSelectorFill(), Fill);
		TestEqual(TEXT("outlined in Water"), View->GetSelectorOutline(), ElementColors::Water);
		const FLinearColor HeroFill = View->GetSelectorFill();
		constexpr float MIN_WHITE_TEXT_LUMINANCE = 0.8f;
		TestEqual(TEXT("the Act tag is the selector's colour"), View->GetActTabFill(), HeroFill);
		TestTrue(TEXT("with white text and dots"), UBattleCommandMenuWidget::GetRelativeLuminance(View->GetActTabTextColour()) >= MIN_WHITE_TEXT_LUMINANCE);
		TestEqual(TEXT("B-644b: the durability tab on the Caster's turn: the Act box's black panel"), View->GetDurabilityTabFill(), WoRMenuStyle::PanelColor);

		MenuKeysSpendToLastAction(Hero);
		TestTrue(TEXT("the hero defends"), Menu->PressMenuKey(EPieMenuCategory::Defend));
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		TestTrue(TEXT("the foe's turn"), Menu->IsOpen() && Menu->GetCurrentActor() == Foe);
		UBattleCommandMenuWidget::MakeSelectorColours(ElementColors::Generic, Fill, Outline);
		TestEqual(TEXT("a Generic has no element: its class colour, the brown"), View->GetSelectorFill(), Fill);
		TestNotEqual(TEXT("the colour changed with the turn"), View->GetSelectorFill(), HeroFill);
		TestEqual(TEXT("and the Act tag with it"), View->GetActTabFill(), Fill);
		TestEqual(TEXT("B-644b: the durability tab keeps the Act box's black panel"), View->GetDurabilityTabFill(), WoRMenuStyle::PanelColor);
		TestNotEqual(TEXT("B-644b: ... not the selector's colour"), View->GetDurabilityTabFill(), Fill);
		TestTrue(TEXT("wor.UI.Print shows it"), View->GetCommandMenuString().Contains(TEXT("selector=")));

		constexpr float MIN_TEXT_CONTRAST = 4.5f;
		constexpr float WCAG_FLARE = 0.05f;
		TArray<FLinearColor> Accents = {ClassColors::ResonatorSilver, ElementColors::Generic, ElementColors::Ice};
		for (const ESpellElement Element : {ESpellElement::Fire, ESpellElement::Lightning, ESpellElement::Earth, ESpellElement::Wind,
											ESpellElement::Water, ESpellElement::Reality, ESpellElement::Void, ESpellElement::Light,
											ESpellElement::Darkness})
		{
			Accents.Add(ElementColors::GetColorForElement(Element));
		}
		for (const FLinearColor &Accent : Accents)
		{
			UBattleCommandMenuWidget::MakeSelectorColours(Accent, Fill, Outline);
			const float Contrast = (1.0f + WCAG_FLARE) / (UBattleCommandMenuWidget::GetRelativeLuminance(Fill) + WCAG_FLARE);
			TestTrue(FString::Printf(TEXT("white text on %s's fill reads (%.1f:1)"), *Accent.ToFColor(true).ToHex(), Contrast), Contrast >= MIN_TEXT_CONTRAST);
			TestTrue(FString::Printf(TEXT("%s's outline shows"), *Accent.ToFColor(true).ToHex()), UBattleCommandMenuWidget::GetRelativeLuminance(Outline) >= WCAG_FLARE);
		}
		UBattleCommandMenuWidget::MakeSelectorColours(ElementColors::Darkness, Fill, Outline);
		TestEqual(TEXT("Darkness keeps its black fill with the pale outline"), Outline, ElementColors::TextOutline);
	});

	It("picks a single target on the field: no name rows, W / S cycle, D confirms, the pointer marks and picks (B-582c, D-270)", [this]()
	{
		if (!Orchestrator || !Menu)
		{
			return;
		}
		Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *SecondFoe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("combatants spawned"), Hero && Foe && SecondFoe))
		{
			return;
		}
		MenuKeysAddLoadout(Hero);
		MenuKeysAddLoadout(Foe);
		MenuKeysAddLoadout(SecondFoe);
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe, SecondFoe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		if (!TestTrue(TEXT("the hero's menu"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View) || !TestNotNull(TEXT("battle HUD"), HUD))
		{
			return;
		}
		View->Initialise();
		HUD->Initialise({Hero}, {Foe, SecondFoe});
		ON_SCOPE_EXIT
		{
			View->Teardown();
			HUD->Teardown();
		};
		const auto FieldRows = [View]()
		{
			TArray<FString> Lines;
			View->GetCommandMenuString().ParseIntoArrayLines(Lines);
			return Lines.FilterByPredicate([](const FString &Line) { return Line.Contains(TEXT("] field ")); }).Num();
		};

		TestTrue(TEXT("the HUD binds the foes' pointer events"), Foe->OnBeginCursorOver.IsBound() && SecondFoe->OnClicked.IsBound());
		Foe->OnClicked.Broadcast(Foe, EKeys::LeftMouseButton);
		TestTrue(TEXT("a click on a foe on the main menu picks nothing"), Menu->IsAtMainMenu());

		FPieMenuButtonData Attack;
		Attack.Category = EPieMenuCategory::Attack;
		Attack.DisplayName = FText::FromString(TEXT("Attack"));
		Menu->HandleSelection(Attack);
		TestTrue(TEXT("a single-target pick"), Menu->IsSingleTargetPickerOpen());
		TestEqual(TEXT("it opens on the first foe"), Menu->GetHighlightedTarget(), Foe);
		TestEqual(TEXT("no name rows: both foes are picked on the field"), FieldRows(), 2);
		TestTrue(TEXT("the heading stays"), !View->GetTitle().IsEmpty());

		View->MoveLitRow(1);
		TestEqual(TEXT("S marks the next foe"), Menu->GetHighlightedTarget(), SecondFoe);
		View->MoveLitRow(1);
		TestEqual(TEXT("S wraps to the first"), Menu->GetHighlightedTarget(), Foe);
		View->MoveLitRow(-1);
		TestEqual(TEXT("W wraps back to the last"), Menu->GetHighlightedTarget(), SecondFoe);
		TestFalse(TEXT("D-pad Up (Position) does nothing in a target pick"), Menu->PressMenuKey(EPieMenuCategory::MoveRow));
		TestEqual(TEXT("the mark stays"), Menu->GetHighlightedTarget(), SecondFoe);

		Foe->OnBeginCursorOver.Broadcast(Foe);
		TestEqual(TEXT("the pointer over a foe marks it"), Menu->GetHighlightedTarget(), Foe);
		SecondFoe->OnClicked.Broadcast(SecondFoe, EKeys::RightMouseButton);
		TestTrue(TEXT("a right click picks nothing"), Menu->IsSingleTargetPickerOpen() && Menu->GetHighlightedTarget() == Foe);
		SecondFoe->OnClicked.Broadcast(SecondFoe, EKeys::LeftMouseButton);
		TestFalse(TEXT("a left click on a foe picks it"), Menu->IsSingleTargetPickerOpen());
		TestEqual(TEXT("the one clicked"), Menu->GetLastAttackTarget(Hero), SecondFoe);

		const FString Keys = ACombatPlayerController::GetMenuKeysString();
		TestTrue(TEXT("the pad's row keys are listed (B-657: were the target keys)"), Keys.Contains(TEXT("IA_Combat_MenuRowUpPad")) && Keys.Contains(TEXT("IA_Combat_MenuRowDownPad")));
	});

	It("B-657 (Q-657): with the pad, X opens Skills, the D-pad moves down a row, A opens it and A confirms the target; the main menu keeps its keys", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/true))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		Menu->RefreshMenu();
		const auto Press = [this, View](EBattleMenuNav Nav) { return ACombatPlayerController::PressMenuNav(View, Menu, Nav); };
		const auto LitLabel = [View]()
		{
			const int32 Lit = View->GetLitRow();
			return View->GetRowLabels().IsValidIndex(Lit) ? View->GetRowLabels()[Lit].ToString() : FString();
		};

		const int32 MainLit = View->GetLitRow();
		for (const EBattleMenuNav Nav : {EBattleMenuNav::PadRowUp, EBattleMenuNav::PadRowDown, EBattleMenuNav::PadLeft, EBattleMenuNav::PadRight})
		{
			TestFalse(TEXT("on the main menu the D-pad is Position / Flee / End Turn / Change ring, not a move"), Press(Nav));
		}
		TestTrue(TEXT("the main menu's lit row stays"), Menu->IsAtMainMenu() && View->GetLitRow() == MainLit);

		const FCombatMenuKey *SkillsKey = ACombatPlayerController::GetMenuKeys().FindByPredicate([](const FCombatMenuKey &Key) { return Key.Category == EPieMenuCategory::Skills; });
		TestTrue(TEXT("X is the Skills key"), SkillsKey && SkillsKey->Gamepad == EKeys::Gamepad_FaceButton_Left);
		TestTrue(TEXT("X opens Skills"), Menu->PressMenuKey(EPieMenuCategory::Skills) && !Menu->IsAtMainMenu());
		TestTrue(TEXT("the kinds, lit on Abilities"), LitLabel().Contains(TEXT("Abilities")));
		TestTrue(TEXT("D-pad Up moves"), Press(EBattleMenuNav::PadRowUp));
		TestTrue(TEXT("up wraps to the last kind"), LitLabel().Contains(TEXT("Refractions")));
		TestTrue(TEXT("D-pad Down moves"), Press(EBattleMenuNav::PadRowDown));
		TestTrue(TEXT("down a row, to Abilities"), LitLabel().Contains(TEXT("Abilities")));
		const FText KindsTitle = View->GetTitle();
		TestTrue(TEXT("A opens the lit kind"), Press(EBattleMenuNav::PadAccept));
		TestEqual(TEXT("its list"), Menu->GetViewTitle().ToString(), FString(TEXT("Skills > Abilities")));
		const FText ListTitle = View->GetTitle();
		TestTrue(TEXT("A presses the lit skill"), Press(EBattleMenuNav::PadAccept));
		TestTrue(TEXT("its target pick"), Menu->IsSingleTargetPickerOpen() && !View->GetTitle().EqualTo(ListTitle) && !View->GetTitle().EqualTo(KindsTitle));
		TestTrue(TEXT("A confirms the marked target"), Press(EBattleMenuNav::PadAccept));
		TestFalse(TEXT("and leaves the pick"), Menu->IsSingleTargetPickerOpen());
		TestNull(TEXT("nothing marked"), Menu->GetHighlightedTarget());

		const FString Keys = ACombatPlayerController::GetMenuKeysString();
		for (const TCHAR *Name : {TEXT("IA_Combat_MenuRowUpPad"), TEXT("IA_Combat_MenuRowDownPad"), TEXT("IA_Combat_MenuRowUpStick"), TEXT("IA_Combat_MenuRowDownStick"),
								  TEXT("IA_Combat_MenuLeftPad"), TEXT("IA_Combat_MenuRightPad"), TEXT("IA_Combat_MenuForwardPad")})
		{
			TestTrue(FString::Printf(TEXT("%s is bound"), Name), Keys.Contains(Name));
		}
	});

	It("S-89: Enter presses the lit row in the Skills lists, then confirms the target; on the main menu it does nothing", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/true))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		Menu->RefreshMenu();
		const auto Enter = [this, View]() { return ACombatPlayerController::PressConfirm(View, Menu); };

		TestFalse(TEXT("Enter on the main menu does nothing (row 38)"), Enter());
		TestTrue(TEXT("still the main menu"), Menu->IsAtMainMenu());
		TestTrue(TEXT("Skills opens"), Menu->PressMenuKey(EPieMenuCategory::Skills) && Menu->IsListOpen());
		TestTrue(TEXT("Enter opens the lit kind"), Enter());
		TestEqual(TEXT("its list"), Menu->GetViewTitle().ToString(), FString(TEXT("Skills > Abilities")));
		TestTrue(TEXT("Enter picks the lit skill"), Enter());
		TestTrue(TEXT("its target pick"), Menu->IsSingleTargetPickerOpen() && !Menu->IsListOpen());
		TestTrue(TEXT("Enter confirms the marked target"), Enter());
		TestFalse(TEXT("and leaves the pick"), Menu->IsSingleTargetPickerOpen());
	});

	It("S-50: a Broken Darkness caster with EP reaches a Refraction's target pick by keys (Skills, S, E to the pick, E casts) and by pad (X, D-pad, A); with no EP the spell is greyed", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/true, /*bBrokenDarkness=*/true))
		{
			return;
		}
		UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
		if (!TestTrue(TEXT("a Broken Darkness member"), HeroData && HeroData->IsBrokenDarkness()))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		const auto Press = [this, View](EBattleMenuNav Nav) { return ACombatPlayerController::PressMenuNav(View, Menu, Nav); };
		const auto LitLabel = [View]()
		{
			const int32 Lit = View->GetLitRow();
			return View->GetRowLabels().IsValidIndex(Lit) ? View->GetRowLabels()[Lit].ToString() : FString();
		};
		const auto OpenRefractions = [this, &Press, &LitLabel](EBattleMenuNav Down)
		{
			for (int32 Step = 0; Step <= MENU_KEYS_MAX_FORWARD_STEPS && !Menu->IsAtMainMenu(); ++Step)
			{
				Menu->PressMenuKey(EPieMenuCategory::Back);
			}
			Menu->PressMenuKey(EPieMenuCategory::Skills);
			// the kinds list re-lights the kind last opened, so step down until Refractions is lit
			for (int32 Step = 0; Step < MENU_KEYS_MAX_FORWARD_STEPS && !LitLabel().Contains(TEXT("Refractions")); ++Step)
			{
				Press(Down);
			}
			return LitLabel().Contains(TEXT("Refractions"));
		};
		const auto ForwardToTargetPick = [this, &Press](EBattleMenuNav Forward)
		{
			for (int32 Step = 0; Step < MENU_KEYS_MAX_FORWARD_STEPS && !Menu->IsSingleTargetPickerOpen(); ++Step)
			{
				if (!Press(Forward))
				{
					break;
				}
			}
			return Menu->IsSingleTargetPickerOpen();
		};

		TestEqual(TEXT("a born Broken Darkness member starts the fight at 0 EP (PA-18)"), HeroData->CurrentEP, 0);
		HeroData->CurrentEP = 0;
		Menu->RefreshMenu();
		TestTrue(TEXT("no EP: Refractions still opens"), OpenRefractions(EBattleMenuNav::RowDown));
		TestFalse(TEXT("no EP: no target pick"), ForwardToTargetPick(EBattleMenuNav::Forward));
		const FString NoEPMenu = View->GetCommandMenuString();
		TestTrue(FString::Printf(TEXT("no EP: the spell is greyed and says Not enough EP (%s)"), *NoEPMenu),
				 NoEPMenu.Contains(TEXT("Not enough EP")) && NoEPMenu.Contains(TEXT("(greyed)")));

		HeroData->CurrentEP = HeroData->MaxEP;
		Menu->RefreshMenu();
		TestTrue(TEXT("keys: Skills, then S lights Refractions"), OpenRefractions(EBattleMenuNav::RowDown));
		TestTrue(TEXT("keys: E reaches the target pick"), ForwardToTargetPick(EBattleMenuNav::Forward));
		TestEqual(TEXT("on the foe"), Menu->GetHighlightedTarget(), Foe);
		TestTrue(TEXT("pad: back to the main menu, X, then D-pad Down lights Refractions"), OpenRefractions(EBattleMenuNav::PadRowDown));
		TestTrue(TEXT("pad: A reaches the target pick"), ForwardToTargetPick(EBattleMenuNav::PadAccept));
		TestTrue(TEXT("pad: A casts on the marked foe"), Press(EBattleMenuNav::PadAccept));
		TestFalse(TEXT("and leaves the pick"), Menu->IsSingleTargetPickerOpen());
	});

	It("S-55: a ringless, weaponless Broken Darkness Refractor keeps casting its Generic kit spells after absorbing an element it has no pool for",[this]()
	{
		if (!Orchestrator || !Menu)
		{
			return;
		}
		// The QA party's BD: a born Broken Darkness Refractor, no weapon, no ring, the Refractor kit's spells in its innate places.
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		Data->InnateElement = ESpellElement::Darkness;
		Data->bBrokenDarknessInnate = true;
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data);
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("Combatants spawned"), Loadout && Foe))
		{
			return;
		}
		Hero = Loadout->GetOwner();
		MenuKeysAddLoadout(Foe);
		UBrokenDarknessManager *BD = Hero->FindComponentByClass<UBrokenDarknessManager>();
		BD = BD ? BD : FWoRTestWorld::AddComponent<UBrokenDarknessManager>(Hero);
		BD->InitializeBornBrokenDarkness();
		UInventoryComponent *Inventory = Hero->FindComponentByClass<UInventoryComponent>();
		if (!TestTrue(TEXT("a saved loadout"), Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return;
		}
		FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		TestTrue(TEXT("no weapon, no ring"), Active.PrimarySlotType != EPrimarySlotType::Weapon && Active.PrimarySlotType != EPrimarySlotType::Ring);
		for (int32 Index = 0; Index < MENU_KEYS_BD_KIT_SPELLS; ++Index)
		{
			USpellData *KitSpell = NewObject<USpellData>(GetTransientPackage());
			KitSpell->Element = ESpellElement::Generic;
			KitSpell->BaseEnergyCost = MENU_KEYS_STRIKE_EP;
			Active.InnateSpells.Add(KitSpell);
		}
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
		if (!TestTrue(TEXT("the BD's menu is open on turn 1"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero && HeroData))
		{
			return;
		}

		// A guarded Water hit: Water becomes the active pool, and the BD has no Water pool (the boss rerun).
		BD->GrantAbsorptionEnergy(static_cast<float>(HeroData->MaxEP), ESpellElement::Water);
		TestEqual(TEXT("Water is the active pool"), BD->GetActivePool(), ESpellElement::Water);
		TestTrue(TEXT("it has EP"), HeroData->CurrentEP >= MENU_KEYS_STRIKE_EP);
		TestEqual(TEXT("its kit spells stay listed"), Menu->GetCurrentCapabilities().RefractionSpells.Num(), MENU_KEYS_BD_KIT_SPELLS);
		// D-301 (S-56): the Generic kit spells are copied into the Water pool, so it casts them as Water now.
		TestTrue(TEXT("a Water cast is allowed (the Generic copies)"),
				 UBrokenDarknessManager::IsElementCastable(Hero, HeroData, BD, ESpellElement::Water));
		TestTrue(TEXT("a Darkness cast still is (D-301 point 3: its Darkness tab)"),
				 UBrokenDarknessManager::IsElementCastable(Hero, HeroData, BD, ESpellElement::Darkness));

		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		TestTrue(TEXT("Skills opens"), Menu->PressMenuKey(EPieMenuCategory::Skills));
		for (int32 Step = 0; Step < MENU_KEYS_MAX_FORWARD_STEPS && !Menu->IsSingleTargetPickerOpen(); ++Step)
		{
			if (!ACombatPlayerController::PressMenuNav(View, Menu, EBattleMenuNav::Forward))
			{
				break;
			}
		}
		TestTrue(FString::Printf(TEXT("a kit spell reaches its target pick (%s)"), *View->GetCommandMenuString()), Menu->IsSingleTargetPickerOpen());
		TestTrue(TEXT("E casts it"), ACombatPlayerController::PressMenuNav(View, Menu, EBattleMenuNav::Forward));
		TestFalse(TEXT("and leaves the pick"), Menu->IsSingleTargetPickerOpen());

		// An absorbed element whose pool holds a spell is cast from, as before.
		FCombatLoadout WithWater = Active;
		FBDElementSpellPool &WaterPool = WithWater.BDSpellPools.AddDefaulted_GetRef();
		WaterPool.Element = ESpellElement::Water;
		WaterPool.Spells.Add(NewObject<USpellData>(GetTransientPackage()));
		ESpellElement CastPool = ESpellElement::None;
		TestEqual(TEXT("Water's own spell and the Generic copies are listed"), WithWater.GetBDCastPool(ESpellElement::Water, CastPool).Num(), 1 + MENU_KEYS_BD_KIT_SPELLS);
		TestEqual(TEXT("and cast from"), CastPool, ESpellElement::Water);
		FCombatLoadout NoGeneric = WithWater;
		NoGeneric.InnateSpells.Reset();
		USpellData *DarkOnly = NewObject<USpellData>(GetTransientPackage());
		DarkOnly->Element = ESpellElement::Darkness;
		NoGeneric.InnateSpells.Add(DarkOnly);
		TestEqual(TEXT("with no Generic spell, an empty Fire pool falls back to the Darkness pool"), NoGeneric.GetBDCastPool(ESpellElement::Fire, CastPool).Num(), 1);
		TestEqual(TEXT("cast as Darkness"), CastPool, ESpellElement::Darkness);
	});

	It("S-57: after F flips an item's targets to the allies, an ally is lit and the keys move between allies", [this]()
	{
		if (!Orchestrator || !Menu)
		{
			return;
		}
		Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *Ally = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("combatants spawned"), Hero && Ally && Foe))
		{
			return;
		}
		for (AActor *Fighter : {Hero, Ally, Foe})
		{
			MenuKeysAddLoadout(Fighter);
		}
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero, Ally}, {Foe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		AActor *Turn = Menu->GetCurrentActor();
		if (!TestTrue(TEXT("a party member's menu is open"), Menu->IsOpen() && (Turn == Hero || Turn == Ally)))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };

		FPieMenuButtonData Item;
		Item.Category = EPieMenuCategory::Item;
		Item.DataIndex = 0;
		Menu->HandleSelection(Item);
		if (!TestTrue(TEXT("the item's target pick"), Menu->IsSingleTargetPickerOpen() && Menu->CanFlipTargetSide()))
		{
			return;
		}
		if (Menu->GetHighlightedTarget() == Foe)
		{
			TestTrue(TEXT("F flips to the allies"), ACombatPlayerController::PressMenuNav(View, Menu, EBattleMenuNav::TargetSide));
		}
		AActor *Lit = Menu->GetHighlightedTarget();
		if (!TestTrue(FString::Printf(TEXT("an ally is lit (%s)"), *GetNameSafe(Lit)), Lit == Hero || Lit == Ally))
		{
			return;
		}
		for (const EBattleMenuNav Nav : {EBattleMenuNav::RowDown, EBattleMenuNav::Right, EBattleMenuNav::PadRowDown})
		{
			AActor *Before = Menu->GetHighlightedTarget();
			ACombatPlayerController::PressMenuNav(View, Menu, Nav);
			AActor *After = Menu->GetHighlightedTarget();
			TestTrue(FString::Printf(TEXT("nav %d moves to the other ally (%s -> %s)"), static_cast<int32>(Nav), *GetNameSafe(Before), *GetNameSafe(After)),
					 After != Before && (After == Hero || After == Ally));
		}
	});

	It("D-301 point 3 (S-56): a Broken Darkness member's Refractions show a Darkness tab and the absorbed element's tab, and a Generic spell casts in the tab's element", [this]()
	{
		if (!Orchestrator || !Menu)
		{
			return;
		}
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		Data->InnateElement = ESpellElement::Darkness;
		Data->bBrokenDarknessInnate = true;
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data);
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		if (!TestTrue(TEXT("combatants and executor"), Loadout && Foe && Executor))
		{
			return;
		}
		Hero = Loadout->GetOwner();
		MenuKeysAddLoadout(Foe);
		UBrokenDarknessManager *BD = Hero->FindComponentByClass<UBrokenDarknessManager>();
		BD = BD ? BD : FWoRTestWorld::AddComponent<UBrokenDarknessManager>(Hero);
		BD->InitializeBornBrokenDarkness();
		UInventoryComponent *Inventory = Hero->FindComponentByClass<UInventoryComponent>();
		if (!TestTrue(TEXT("a saved loadout"), Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return;
		}
		FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		USpellData *Bolt = NewObject<USpellData>(GetTransientPackage());
		Bolt->Element = ESpellElement::Generic;
		USpellData *ShadeOnly = NewObject<USpellData>(GetTransientPackage());
		ShadeOnly->Element = ESpellElement::Darkness;
		Active.InnateSpells = {Bolt, ShadeOnly};
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		if (!TestTrue(TEXT("the BD's menu is open"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero))
		{
			return;
		}

		FPieMenuButtonData Refractions;
		Refractions.Category = EPieMenuCategory::Refractions;
		Menu->HandleSelection(Refractions);
		TArray<FPieMenuButtonData> Tabs = Menu->BuildBDPoolButtons();
		TestEqual(TEXT("nothing absorbed: the Darkness tab and Back"), Tabs.Num(), 2);
		TestEqual(TEXT("the Darkness tab"), Tabs[0].BDPool, ESpellElement::Darkness);

		BD->GrantAbsorptionEnergy(static_cast<float>(MENU_KEYS_STRIKE_EP), ESpellElement::Fire);
		Menu->RebuildCapabilities();
		Menu->HandleSelection(Refractions);
		Tabs = Menu->BuildBDPoolButtons();
		if (!TestEqual(TEXT("Fire absorbed: Darkness, Fire, Back"), Tabs.Num(), 3))
		{
			return;
		}
		TestEqual(TEXT("Darkness first"), Tabs[0].BDPool, ESpellElement::Darkness);
		TestEqual(TEXT("then Fire"), Tabs[1].BDPool, ESpellElement::Fire);
		TestEqual(TEXT("no school names: the tab is the element"), Tabs[1].DisplayName.ToString(), FString(TEXT("Fire")));

		const auto CastElementFromTab = [this, Executor](const FPieMenuButtonData &Tab, const USpellData *Spell, int32 &OutListed)
		{
			Menu->HandleSelection(Tab);
			const TArray<FPieMenuButtonData> Rows = Menu->BuildSpellButtons(Menu->GetCurrentCapabilities().GetBDPoolSpells(Tab.BDPool), Tab.School, Tab.BDPool);
			OutListed = Rows.FilterByPredicate([](const FPieMenuButtonData &Row) { return Row.Category == EPieMenuCategory::Spell; }).Num();
			const FPieMenuButtonData *Row = Rows.FindByPredicate([Spell](const FPieMenuButtonData &Candidate) { return Candidate.DataReference == Spell; });
			return Row ? Executor->GetActionHitElement(Hero, Menu->BuildActionFromButton(*Row)) : ESpellElement::None;
		};
		int32 Listed = 0;
		TestEqual(TEXT("Bolt from the Darkness tab casts Darkness"), CastElementFromTab(Tabs[0], Bolt, Listed), ESpellElement::Darkness);
		TestEqual(TEXT("the Darkness tab lists Bolt and the Darkness-only spell"), Listed, 2);
		TestEqual(TEXT("Bolt from the Fire tab casts Fire (its D-301 copy)"), CastElementFromTab(Tabs[1], Bolt, Listed), ESpellElement::Fire);
		TestEqual(TEXT("the Fire tab lists only the copy"), Listed, 1);
		TestTrue(TEXT("the Darkness-only spell stays castable"), Loadout->GetAvailableSpells().Contains(ShadeOnly));
	});

	It("S-70 (D-302): a Broken Darkness member's pools are tabs under Refractions' title; LB / RB and Z / C switch them, wrapping; Back leaves the kind; a target screen keeps LB / RB", [this]()
	{
		if (!Orchestrator || !Menu)
		{
			return;
		}
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		Data->InnateElement = ESpellElement::Darkness;
		Data->bBrokenDarknessInnate = true;
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data);
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("combatants"), Loadout && Foe))
		{
			return;
		}
		Hero = Loadout->GetOwner();
		MenuKeysAddLoadout(Foe);
		UBrokenDarknessManager *BD = Hero->FindComponentByClass<UBrokenDarknessManager>();
		BD = BD ? BD : FWoRTestWorld::AddComponent<UBrokenDarknessManager>(Hero);
		BD->InitializeBornBrokenDarkness();
		UInventoryComponent *Inventory = Hero->FindComponentByClass<UInventoryComponent>();
		if (!TestTrue(TEXT("a saved loadout"), Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return;
		}
		USpellData *Bolt = NewObject<USpellData>(GetTransientPackage());
		Bolt->Name = TEXT("Bolt");
		Bolt->Element = ESpellElement::Generic;
		USpellData *Shade = NewObject<USpellData>(GetTransientPackage());
		Shade->Name = TEXT("Shade");
		Shade->Element = ESpellElement::Darkness;
		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].InnateSpells = {Bolt, Shade};
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		UCharacterDataComponent *Stats = Hero->FindComponentByClass<UCharacterDataComponent>();
		if (!TestTrue(TEXT("the BD's menu is open"), Stats && Menu->IsOpen() && Menu->GetCurrentActor() == Hero))
		{
			return;
		}
		Stats->CurrentEP = Stats->MaxEP;
		BD->GrantAbsorptionEnergy(static_cast<float>(MENU_KEYS_STRIKE_EP), ESpellElement::Fire);
		Menu->RebuildCapabilities();
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		const auto Press = [this, View](EBattleMenuNav Nav) { return ACombatPlayerController::PressMenuNav(View, Menu, Nav); };
		const auto Shows = [View](const TCHAR *Label)
		{ return View->GetRowLabels().ContainsByPredicate([Label](const FText &Each) { return Each.ToString().Contains(Label); }); };

		FPieMenuButtonData Refractions;
		Refractions.Category = EPieMenuCategory::Refractions;
		Menu->HandleSelection(Refractions);
		const TArray<FText> &Tabs = View->GetTabs();
		if (!TestEqual(TEXT("two tabs: Darkness and Fire"), Tabs.Num(), 2))
		{
			return;
		}
		TestTrue(TEXT("Darkness first, then Fire"), Tabs[0].ToString() == TEXT("Darkness") && Tabs[1].ToString() == TEXT("Fire"));
		TestTrue(TEXT("opens straight on the Darkness tab's spells"), View->GetActiveTab() == 0 && Shows(TEXT("Shade")) && Shows(TEXT("Bolt")));
		TestTrue(TEXT("wor.UI.Print names the tabs"), View->GetCommandMenuString().Contains(TEXT("tabs=Darkness | Fire (on 1)")));
		TestTrue(TEXT("RB: the Fire tab"), Press(EBattleMenuNav::TabNext) && View->GetActiveTab() == 1);
		TestTrue(TEXT("it lists only Bolt's Fire copy"), Shows(TEXT("Bolt")) && !Shows(TEXT("Shade")));
		TestTrue(TEXT("its first row is lit"), View->GetLitRow() != INDEX_NONE);
		TestTrue(TEXT("RB past the last tab wraps to Darkness"), Press(EBattleMenuNav::TabNext) && View->GetActiveTab() == 0 && Shows(TEXT("Shade")));
		TestTrue(TEXT("LB wraps back to Fire"), Press(EBattleMenuNav::TabPrev) && View->GetActiveTab() == 1);
		TestEqual(TEXT("the keyboard's tab keys are Z / C"), ACombatPlayerController::GetMenuNavKey(EBattleMenuNav::TabPrev, false), EKeys::Z);
		TestEqual(TEXT("the pad's are LB / RB"), ACombatPlayerController::GetMenuNavKey(EBattleMenuNav::TabNext, true), EKeys::Gamepad_RightShoulder);

		for (int32 Step = 0; Step < MENU_KEYS_MAX_FORWARD_STEPS && !Menu->IsSingleTargetPickerOpen(); ++Step)
		{
			Press(EBattleMenuNav::Forward);
		}
		if (TestTrue(TEXT("E reaches Bolt's target pick"), Menu->IsSingleTargetPickerOpen()))
		{
			TestFalse(TEXT("RB switches no tab on a target screen"), Press(EBattleMenuNav::TabNext));
			TestTrue(TEXT("and the pick stays open"), Menu->IsSingleTargetPickerOpen());
			Menu->PressMenuKey(EPieMenuCategory::Back);
			TestTrue(TEXT("Back from the pick returns to the Fire tab"), View->GetActiveTab() == 1 && Shows(TEXT("Bolt")) && !Shows(TEXT("Shade")));
		}
		Menu->PressMenuKey(EPieMenuCategory::Back);
		TestTrue(TEXT("Back from a tab leaves the kind, not to a list of pools"), View->GetTabs().IsEmpty() && !Shows(TEXT("Bolt")) && !Shows(TEXT("Darkness")));
		TestFalse(TEXT("off a tabbed list, LB / RB switch nothing"), Press(EBattleMenuNav::TabNext));
	});

	It("S-67 (S-66 PIE): at 0 EP a Broken Darkness member's Darkness tab still opens from the menu, its spells greyed", [this]()
	{
		if (!Orchestrator || !Menu)
		{
			return;
		}
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		Data->InnateElement = ESpellElement::Darkness;
		Data->bBrokenDarknessInnate = true;
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data);
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("combatants"), Loadout && Foe))
		{
			return;
		}
		Hero = Loadout->GetOwner();
		MenuKeysAddLoadout(Foe);
		UBrokenDarknessManager *BD = Hero->FindComponentByClass<UBrokenDarknessManager>();
		BD = BD ? BD : FWoRTestWorld::AddComponent<UBrokenDarknessManager>(Hero);
		BD->InitializeBornBrokenDarkness();
		UInventoryComponent *Inventory = Hero->FindComponentByClass<UInventoryComponent>();
		if (!TestTrue(TEXT("a saved loadout"), Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return;
		}
		USpellData *Missile = NewObject<USpellData>(GetTransientPackage());
		Missile->Name = TEXT("Missile");
		Missile->Element = ESpellElement::Darkness;
		Missile->BaseEnergyCost = MENU_KEYS_STRIKE_EP;
		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].InnateSpells = {Missile};
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		UCharacterDataComponent *Stats = Hero->FindComponentByClass<UCharacterDataComponent>();
		if (!TestTrue(TEXT("the BD's menu is open"), Stats && Menu->IsOpen() && Menu->GetCurrentActor() == Hero))
		{
			return;
		}
		Stats->CurrentEP = 0;
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		FPieMenuButtonData Refractions;
		Refractions.Category = EPieMenuCategory::Refractions;
		Menu->HandleSelection(Refractions);
		const auto Shows = [View](const TCHAR *Label)
		{ return View->GetRowLabels().ContainsByPredicate([Label](const FText &Each) { return Each.ToString().Contains(Label); }); };
		// S-70 (D-302): the pools are tabs now, so Refractions opens straight on the first, Darkness
		TestTrue(TEXT("Refractions opens the Darkness pool at 0 EP: Missile is listed (greyed)"), Shows(TEXT("Missile")));
		TestTrue(TEXT("one pool: no tab row"), View->GetTabs().IsEmpty());
	});

	It("B-657 (Q-657): the pad's A is still Attack on the main menu, and the quick attack in its picker", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/false))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		Menu->RefreshMenu();
		const auto Press = [this, View](EBattleMenuNav Nav) { return ACombatPlayerController::PressMenuNav(View, Menu, Nav); };

		for (const FCombatMenuKey &Key : ACombatPlayerController::GetMenuKeys())
		{
			TestFalse(FString::Printf(TEXT("%s doesn't map A"), *Key.ActionName.ToString()),
					  ACombatPlayerController::GetMappedGamepad(Key) == EKeys::Gamepad_FaceButton_Bottom);
		}
		const FCombatMenuKey *AttackKey = ACombatPlayerController::GetMenuKeys().FindByPredicate([](const FCombatMenuKey &Key) { return Key.Category == EPieMenuCategory::Attack; });
		TestTrue(TEXT("the Attack row's hint is still A"), AttackKey && AttackKey->Gamepad == EKeys::Gamepad_FaceButton_Bottom);
		TestTrue(TEXT("A is the pad's forward"), ACombatPlayerController::GetMenuKeysString().Contains(
													 FString::Printf(TEXT("IA_Combat_MenuForwardPad (past the main menu, as E; on it and in the Position picker, the Attack key, B-582c): %s"),
																	 *EKeys::Gamepad_FaceButton_Bottom.GetDisplayName().ToString())));

		TestTrue(TEXT("A on the main menu is Attack"), Press(EBattleMenuNav::PadAccept));
		TestTrue(TEXT("the Attack pick"), Menu->IsSingleTargetPickerOpen());
		TestTrue(TEXT("A again attacks the marked foe, once"), Press(EBattleMenuNav::PadAccept));
		TestEqual(TEXT("the foe"), Menu->GetLastAttackTarget(Hero), Foe);
	});

	It("B-657 (Q-657): in the Position picker the pad's A is the Front row and the D-pad doesn't move (B-588, D-263)", [this]()
	{
		if (!StartSkilledDuel(/*bTwoKinds=*/false))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		Menu->RefreshMenu();
		const auto Press = [this, View](EBattleMenuNav Nav) { return ACombatPlayerController::PressMenuNav(View, Menu, Nav); };

		TestTrue(TEXT("D-pad Up is Position"), Menu->PressMenuKey(EPieMenuCategory::MoveRow) && Menu->IsPositionPickerOpen());
		const int32 PickerLit = View->GetLitRow();
		TestFalse(TEXT("the D-pad doesn't move in the Position picker (A / X / Y are its rows)"), Press(EBattleMenuNav::PadRowDown));
		TestEqual(TEXT("its lit row stays"), View->GetLitRow(), PickerLit);
		TestTrue(TEXT("A picks the Front row"), Press(EBattleMenuNav::PadAccept));
		FCombatGridPosition Position;
		const UCombatGridSubsystem *Grid = TestWorld->GetSubsystem<UCombatGridSubsystem>();
		TestTrue(TEXT("moved to the front"), Grid && Grid->GetActorPosition(Hero, Position) && Position.Row == ECombatRow::Front);
	});

	It("confirms a single target with D, the marked one (B-582c, D-270)", [this]()
	{
		if (!StartSkilledDuel(false))
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		ON_SCOPE_EXIT { View->Teardown(); };
		Menu->RefreshMenu();
		TestTrue(TEXT("D opens Attack"), View->PressLitRow() && Menu->IsSingleTargetPickerOpen());
		TestTrue(TEXT("D picks the marked foe"), View->PressLitRow());
		TestEqual(TEXT("the foe"), Menu->GetLastAttackTarget(Hero), Foe);
	});

	It("never moves the possessed fighter on move input in a fight (B-582c, D-269)", [this]()
	{
		APawn *Pawn = TestWorld->GetWorld()->SpawnActor<APawn>();
		ACombatPlayerController *Controller = TestWorld->GetWorld()->SpawnActor<ACombatPlayerController>();
		if (!TestNotNull(TEXT("a fighter pawn"), Pawn) || !TestNotNull(TEXT("the fight's player controller"), Controller))
		{
			return;
		}
		Controller->Possess(Pawn);
		TestTrue(TEXT("move input is ignored"), Controller->IsMoveInputIgnored());
		Pawn->AddMovementInput(FVector::ForwardVector, 1.0f);
		TestTrue(TEXT("no movement queued"), Pawn->GetPendingMovementInputVector().IsNearlyZero());
	});

	It("picks the nearest fighter whose screen box holds the pointer (B-582c QA, D-270)", [this]()
	{
		FBox2D Unbuilt(FVector2D(0, 0), FVector2D(400, 400));
		Unbuilt.bIsValid = false;
		const TArray<FBox2D> Boxes = {FBox2D(FVector2D(100, 100), FVector2D(200, 300)), FBox2D(FVector2D(150, 150), FVector2D(250, 350)), Unbuilt};
		const TArray<double> Distances = {900.0, 600.0, 10.0};
		TestEqual(TEXT("inside one box: that fighter"), UBattleHUDWidget::PickNearestBoxAt(Boxes, Distances, FVector2D(120, 120)), 0);
		TestEqual(TEXT("inside both: the nearer"), UBattleHUDWidget::PickNearestBoxAt(Boxes, Distances, FVector2D(175, 200)), 1);
		TestEqual(TEXT("outside every valid box: none (the invalid one, the nearest, is skipped)"),
				  UBattleHUDWidget::PickNearestBoxAt(Boxes, Distances, FVector2D(10, 10)), INDEX_NONE);
	});

	It("traces the pointer on the channel a fighter's capsule blocks (B-582c QA, D-270)", [this]()
	{
		ACombatPlayerController *Controller = TestWorld->GetWorld()->SpawnActor<ACombatPlayerController>();
		ACharacter *Fighter = TestWorld->GetWorld()->SpawnActor<ACharacter>();
		if (!TestNotNull(TEXT("the fight's player controller"), Controller) || !TestNotNull(TEXT("a fighter"), Fighter))
		{
			return;
		}
		TestEqual(TEXT("hover and click trace the Pawn channel"), Controller->CurrentClickTraceChannel.GetValue(), ECC_Pawn);
		TestEqual(TEXT("the fighter's capsule blocks that channel"),
				  Fighter->GetCapsuleComponent()->GetCollisionResponseToChannel(Controller->CurrentClickTraceChannel), ECR_Block);
		TestTrue(TEXT("mouse-over and click events are on"), Controller->bEnableMouseOverEvents && Controller->bEnableClickEvents);
	});

	It("steps back out of the Position picker without moving (B-588)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		FPieMenuButtonData Position;
		Position.Category = EPieMenuCategory::MoveRow;
		Menu->HandleSelection(Position);
		TestTrue(TEXT("the picker"), Menu->IsPositionPickerOpen());
		TestTrue(TEXT("Back key"), Menu->PressMenuKey(EPieMenuCategory::Back));
		TestTrue(TEXT("the main menu"), Menu->IsAtMainMenu());
		FCombatGridPosition Where;
		const UCombatGridSubsystem *Grid = TestWorld->GetSubsystem<UCombatGridSubsystem>();
		TestTrue(TEXT("not moved"), Grid && Grid->GetActorPosition(Hero, Where) && Where.Row == ECombatRow::Middle);
		TestTrue(TEXT("the move is still free"), Orchestrator->GetMoveToRowRefusedReason(Hero, ECombatRow::Front).IsEmpty());
	});

	It("cycles the infusion level in a target picker that offers it", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		UInfusionVFXComponent *VFX = Hero->FindComponentByClass<UInfusionVFXComponent>();
		if (!VFX)
		{
			VFX = NewObject<UInfusionVFXComponent>(Hero);
			Hero->AddInstanceComponent(VFX);
			VFX->RegisterComponent();
		}
		FPieMenuButtonData Ability;
		Ability.Category = EPieMenuCategory::Ability;
		Ability.DataReference = NewObject<UAbilityData>(GetTransientPackage());
		Menu->HandleSelection(Ability);

		const int32 LevelBefore = Menu->GetPendingInfusionLevel();
		TestEqual(TEXT("The picker opens at L0"), LevelBefore, 0);
		TestTrue(TEXT("Infusion level key pressed"), Menu->PressMenuKey(EPieMenuCategory::CycleLevel));
		TestEqual(TEXT("Next level"), Menu->GetPendingInfusionLevel(), (LevelBefore + 1) % MENU_KEYS_INFUSION_LEVELS);
		TestEqual(TEXT("The VFX shows the pending level"), VFX->GetCurrentInfusionLevel(), Menu->GetPendingInfusionLevel());
		TestTrue(TEXT("Still Hero's turn"), Orchestrator->GetCurrentActor() == Hero);
	});

	It("wraps the pending infusion level and resets it when the picker closes (B-034)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		UInfusionVFXComponent *VFX = Hero->FindComponentByClass<UInfusionVFXComponent>();
		if (!VFX)
		{
			VFX = NewObject<UInfusionVFXComponent>(Hero);
			Hero->AddInstanceComponent(VFX);
			VFX->RegisterComponent();
		}
		FPieMenuButtonData Ability;
		Ability.Category = EPieMenuCategory::Ability;
		Ability.DataReference = NewObject<UAbilityData>(GetTransientPackage());
		Menu->HandleSelection(Ability);

		for (int32 Press = 0; Press < MENU_KEYS_INFUSION_LEVELS; ++Press)
		{
			Menu->PressMenuKey(EPieMenuCategory::CycleLevel);
		}
		TestEqual(TEXT("A full cycle wraps back to L0"), Menu->GetPendingInfusionLevel(), 0);

		Menu->PressMenuKey(EPieMenuCategory::CycleLevel);
		TestEqual(TEXT("Back to L1"), Menu->GetPendingInfusionLevel(), 1);
		Menu->HandleBack();
		TestEqual(TEXT("Leaving the picker resets the level"), Menu->GetPendingInfusionLevel(), 0);
		TestEqual(TEXT("The VFX follows"), VFX->GetCurrentInfusionLevel(), 0);
	});

	It("ignores the infusion keys outside a target picker", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		TestFalse(TEXT("Infusion source key"), Menu->PressMenuKey(EPieMenuCategory::CycleSource));
		TestFalse(TEXT("Infusion level key"), Menu->PressMenuKey(EPieMenuCategory::CycleLevel));
		TestTrue(TEXT("Still Hero's turn"), Orchestrator->GetCurrentActor() == Hero);
		TestTrue(TEXT("Menu still open"), Menu->IsOpen());
	});

	It("ignores the Defend key while picking a target", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		FPieMenuButtonData Ability;
		Ability.Category = EPieMenuCategory::Ability;
		Ability.DataReference = NewObject<UAbilityData>(GetTransientPackage());
		Menu->HandleSelection(Ability);

		TestFalse(TEXT("Defend key"), Menu->PressMenuKey(EPieMenuCategory::Defend));
		TestTrue(TEXT("Still Hero's turn"), Orchestrator->GetCurrentActor() == Hero);
		TestTrue(TEXT("Still picking"), Menu->IsOpen());
	});

	It("does nothing with the menu closed", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		Menu->Close();
		TestFalse(TEXT("Defend key"), Menu->PressMenuKey(EPieMenuCategory::Defend));
		TestTrue(TEXT("Still Hero's turn"), Orchestrator->GetCurrentActor() == Hero);
	});

	It("matches each category key to its class's buttons (B-391)", [this]()
	{
		TestTrue(TEXT("Skills key presses Abilities"),
				 CommandMenuRules::KeyPressesButton(EPieMenuCategory::Abilities, EPieMenuCategory::Abilities));
		TestTrue(TEXT("Skills key presses a weapon resonance"),
				 CommandMenuRules::KeyPressesButton(EPieMenuCategory::Abilities, EPieMenuCategory::ResonateWeapon));
		TestTrue(TEXT("Spells key presses a ring resonance"),
				 CommandMenuRules::KeyPressesButton(EPieMenuCategory::Refractions, EPieMenuCategory::ResonateRing));
		TestTrue(TEXT("Spells key presses a breakthrough"),
				 CommandMenuRules::KeyPressesButton(EPieMenuCategory::Refractions, EPieMenuCategory::Breakthrough));
		TestFalse(TEXT("Attack key never presses Items"),
				  CommandMenuRules::KeyPressesButton(EPieMenuCategory::Attack, EPieMenuCategory::Items));
		TestTrue(TEXT("Attack is a main-menu key"), CommandMenuRules::IsMainMenuKey(EPieMenuCategory::Attack));
		TestTrue(TEXT("End Turn is a main-menu key (B-170e)"), CommandMenuRules::IsMainMenuKey(EPieMenuCategory::EndTurn));
		TestTrue(TEXT("Defend is a main-menu key (D-258c)"), CommandMenuRules::IsMainMenuKey(EPieMenuCategory::Defend));
		TestTrue(TEXT("Skills is a main-menu key (D-258a)"), CommandMenuRules::IsMainMenuKey(EPieMenuCategory::Skills));
	});

	It("ignores a category key whose button the menu doesn't offer (B-391)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		// D-260
		TestFalse(TEXT("Attack key"), Menu->PressMenuKey(EPieMenuCategory::Attack));
		TestFalse(TEXT("Skills key"), Menu->PressMenuKey(EPieMenuCategory::Skills));
		TestTrue(TEXT("Still on the main menu"), Menu->IsAtMainMenu());
		TestTrue(TEXT("Still Hero's turn"), Orchestrator->GetCurrentActor() == Hero);
	});

	It("B-598b: a greyed corner hint says why in the panel's second line, not a tooltip", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		UBattleCommandMenuWidget *View = CreateWidget<UBattleCommandMenuWidget>(TestWorld->GetWorld(), UBattleCommandMenuWidget::StaticClass());
		if (!TestNotNull(TEXT("menu widget"), View))
		{
			return;
		}
		View->Initialise();
		const FText Reason = FText::FromString(TEXT("Can't flee a boss"));
		const FText FrameReason = FText::FromString(TEXT("No weapon to attack with."));
		TArray<FPieMenuButtonData> Rows;
		Rows.Add(FPieMenuButtonData::MakeDisabledButton(TEXT("Attack"), FText::FromString(TEXT("Attack")), FrameReason, EPieMenuCategory::Attack));
		Rows.Add(FPieMenuButtonData(TEXT("Defend"), FText::FromString(TEXT("Defend")), EPieMenuCategory::Defend));
		Rows.Add(FPieMenuButtonData::MakeDisabledButton(TEXT("Flee"), FText::FromString(TEXT("Flee")), Reason, EPieMenuCategory::Flee));
		Menu->OnCommandMenuReady.Broadcast(Rows);
		const int32 FleeRow = 2;
		TestTrue(TEXT("Flee is a greyed corner hint"), View->GetHints().ContainsByPredicate([FleeRow](const FBattleMenuHint &Hint)
																						  { return Hint.RowIndex == FleeRow && !Hint.bEnabled; }));
		TestTrue(TEXT("nothing in the line yet"), View->GetRefusal().IsEmpty());

		View->PressRow(FleeRow);
		TestEqual(TEXT("the click shows the reason"), View->GetRefusal().ToString(), Reason.ToString());
		TestTrue(TEXT("wor.UI.Print shows it"), View->GetCommandMenuString().Contains(TEXT("refusal=")));
		TestTrue(TEXT("still on the main menu"), Menu->IsAtMainMenu());

		Menu->OnCommandMenuReady.Broadcast(Rows);
		TestTrue(TEXT("a new view clears it"), View->GetRefusal().IsEmpty());
		TestTrue(TEXT("the Flee key shows the reason"), View->ShowRefusalForKey(EPieMenuCategory::Flee));
		TestEqual(TEXT("the same reason"), View->GetRefusal().ToString(), Reason.ToString());

		Menu->OnCommandMenuReady.Broadcast(Rows);
		TestFalse(TEXT("an enabled command's key: no reason"), View->ShowRefusalForKey(EPieMenuCategory::Defend));
		TestFalse(TEXT("a greyed frame row already says why under it"), View->ShowRefusalForKey(EPieMenuCategory::Attack));
		View->PressRow(0);
		TestTrue(TEXT("nor does a click on it"), View->GetRefusal().IsEmpty());
		View->Teardown();
	});

	It("ignores the category keys outside the main menu (B-391)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		FPieMenuButtonData Ability;
		Ability.Category = EPieMenuCategory::Ability;
		Ability.DataReference = NewObject<UAbilityData>(GetTransientPackage());
		Menu->HandleSelection(Ability);

		TestFalse(TEXT("Items key"), Menu->PressMenuKey(EPieMenuCategory::Items));
		TestFalse(TEXT("Flee key"), Menu->PressMenuKey(EPieMenuCategory::Flee));
		TestTrue(TEXT("Still picking"), Menu->IsOpen() && !Menu->IsAtMainMenu());
		TestTrue(TEXT("Still Hero's turn"), Orchestrator->GetCurrentActor() == Hero);
	});

	It("lists the menu keys", [this]()
	{
		const FString Keys = ACombatPlayerController::GetMenuKeysString();
		TestTrue(TEXT("Defend"), Keys.Contains(TEXT("IA_Combat_MenuDefend")));
		TestTrue(TEXT("Source"), Keys.Contains(TEXT("IA_Combat_MenuInfusionSource")));
		TestTrue(TEXT("Level"), Keys.Contains(TEXT("IA_Combat_MenuInfusionLevel")));
		TestTrue(TEXT("Attack (B-391)"), Keys.Contains(TEXT("IA_Combat_MenuAttack")));
		TestTrue(TEXT("Skills (B-391)"), Keys.Contains(TEXT("IA_Combat_MenuSkills")));
		TestTrue(TEXT("End Turn (B-627, Crown: end turn on G)"), Keys.Contains(TEXT("IA_Combat_MenuEndTurn")));
	});

	It("has no End Turn button when the player hid it, and the turn goes on (B-170e, Crown 2026-11-12)", [this]()
	{
		USaveSubsystem *Save = TestWorld->GetSubsystem<USaveSubsystem>();
		if (!TestNotNull(TEXT("the save"), Save))
		{
			return;
		}
		const bool bHiddenBefore = Save->IsEndTurnButtonHidden();
		ON_SCOPE_EXIT { Save->SetEndTurnButtonHidden(bHiddenBefore); };
		Save->SetEndTurnButtonHidden(true);
		if (!StartDuel())
		{
			return;
		}
		TestFalse(TEXT("End Turn press finds no button"), Menu->PressMenuKey(EPieMenuCategory::EndTurn));
		TestTrue(TEXT("Still Hero's turn"), Orchestrator->GetCurrentActor() == Hero);
		TestTrue(TEXT("Defend is still there"), Menu->PressMenuKey(EPieMenuCategory::Defend));
	});

	It("ends the turn from the End Turn button and banks the actions (B-170e)", [this]()
	{
		USaveSubsystem *Save = TestWorld->GetSubsystem<USaveSubsystem>();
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
		const UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
		const int32 ActionsBefore = HeroData ? HeroData->CurrentActions : INDEX_NONE;
		TestTrue(TEXT("End Turn press reached the button"), Menu->PressMenuKey(EPieMenuCategory::EndTurn));
		TestTrue(TEXT("The turn moved on"), Orchestrator->GetCurrentActor() == Foe);
		TestEqual(TEXT("Nothing was spent: the actions stay banked"), HeroData ? HeroData->CurrentActions : INDEX_NONE, ActionsBefore);
	});

	It("ignores an End Turn press outside the main menu (B-170e)", [this]()
	{
		if (!StartDuel())
		{
			return;
		}
		FPieMenuButtonData Abilities;
		Abilities.Category = EPieMenuCategory::Abilities;
		Menu->HandleSelection(Abilities);
		TestFalse(TEXT("End Turn press in a submenu"), Menu->PressMenuKey(EPieMenuCategory::EndTurn));
		TestTrue(TEXT("Still Hero's turn"), Orchestrator->GetCurrentActor() == Hero);
	});

	It("gives every menu key a unique action name and a keyboard key (D-063, B-391)", [this]()
	{
		TSet<FName> Names;
		for (const FCombatMenuKey &Key : ACombatPlayerController::GetMenuKeys())
		{
			TestFalse(FString::Printf(TEXT("%s is unique"), *Key.ActionName.ToString()), Names.Contains(Key.ActionName));
			Names.Add(Key.ActionName);
			TestTrue(FString::Printf(TEXT("%s has a keyboard key"), *Key.ActionName.ToString()), Key.Keyboard.IsValid());
			const bool bKnownRule = Key.Category == EPieMenuCategory::Defend || Key.Category == EPieMenuCategory::CycleSource ||
									Key.Category == EPieMenuCategory::CycleLevel || Key.Category == EPieMenuCategory::Back ||
									CommandMenuRules::IsMainMenuKey(Key.Category);
			TestTrue(FString::Printf(TEXT("%s presses a category PressMenuKey knows"), *Key.ActionName.ToString()), bKnownRule);
		}
	});

	It("keeps a fighter's infusion on for its next actions until turned off, off for one it can't pay, for one fight (B-613, Q-613)", [this]()
	{
		if (!StartTwoWeaponDuel())
		{
			return;
		}
		UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
		if (!TestNotNull(TEXT("hero data"), HeroData))
		{
			return;
		}
		HeroData->MaxEP = HeroData->CurrentEP = MENU_KEYS_PLENTY_EP;
		ULoadoutComponent *Loadout = Hero->FindComponentByClass<ULoadoutComponent>();
		UWeaponData *Sword = Loadout ? Loadout->GetPrimaryWeapon() : nullptr;
		if (!TestNotNull(TEXT("the sword in hand"), Sword))
		{
			return;
		}
		UAbilityData *Strike = NewObject<UAbilityData>(GetTransientPackage());
		Strike->BaseEnergyCost = MENU_KEYS_STRIKE_EP;
		Sword->WeaponAttack = Strike;
		const auto OpenAttack = [this]()
		{
			FPieMenuButtonData Attack;
			Attack.Category = EPieMenuCategory::Attack;
			Menu->HandleSelection(Attack);
		};
		const auto PickLevel = [this](int32 Level)
		{
			Menu->PressMenuKey(EPieMenuCategory::Items);
			Menu->PickTargetPanelChoice(ETargetPanelChoice::Level, Level);
		};
		const auto HerosNextTurn = [this, HeroData]()
		{
			TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
			HeroData->CurrentEP = MENU_KEYS_PLENTY_EP;
			Menu->OpenForActor(Hero);
		};

		OpenAttack();
		TestEqual(TEXT("the first Attack: no infusion"), Menu->GetPendingInfusionLevel(), 0);
		PickLevel(1);
		const UInfusionVFXComponent *VFX = Hero->FindComponentByClass<UInfusionVFXComponent>();
		const int32 RawIndex = VFX ? VFX->GetCachedSources().IndexOfByKey(EInfusionSourceOption::Raw) : INDEX_NONE;
		if (!TestTrue(TEXT("Raw is offered"), RawIndex != INDEX_NONE))
		{
			return;
		}
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Element, RawIndex);
		TestTrue(TEXT("attack at Raw, Lv I"), Menu->PressMenuKey(EPieMenuCategory::Attack));
		TestEqual(TEXT("remembered"), Menu->GetStickyInfusionLevel(Hero), 1);
		TestEqual(TEXT("not the foe's"), Menu->GetStickyInfusionLevel(Foe), 0);

		HerosNextTurn();
		OpenAttack();
		TestEqual(TEXT("the next Attack opens at Lv I"), Menu->GetPendingInfusionLevel(), 1);
		TestEqual(TEXT("on Raw"), VFX->GetCurrentSourceIndex(), RawIndex);
		Menu->HandleBack();
		TestEqual(TEXT("backing out keeps it"), Menu->GetStickyInfusionLevel(Hero), 1);

		HeroData->CurrentEP = MENU_KEYS_STRIKE_EP;
		OpenAttack();
		TestEqual(TEXT("not the EP to infuse it: off for this action"), Menu->GetPendingInfusionLevel(), 0);
		TestTrue(TEXT("and says so"), Menu->IsStickyInfusionDropped() &&
										  Menu->GetTargetPanel().Summary.ToString().Contains(TEXT("not enough EP")));
		Menu->HandleBack();
		TestEqual(TEXT("still on for the next action"), Menu->GetStickyInfusionLevel(Hero), 1);

		HeroData->CurrentEP = MENU_KEYS_PLENTY_EP;
		OpenAttack();
		TestTrue(TEXT("EP back: on again"), Menu->GetPendingInfusionLevel() == 1 && !Menu->IsStickyInfusionDropped());
		PickLevel(0);
		TestTrue(TEXT("attack at no infusion"), Menu->PressMenuKey(EPieMenuCategory::Attack));
		TestEqual(TEXT("turned off"), Menu->GetStickyInfusionLevel(Hero), 0);

		HerosNextTurn();
		OpenAttack();
		TestEqual(TEXT("the next Attack: no infusion"), Menu->GetPendingInfusionLevel(), 0);
		PickLevel(2);
		Menu->PressMenuKey(EPieMenuCategory::Attack);
		TestEqual(TEXT("on at Lv II"), Menu->GetStickyInfusionLevel(Hero), 2);
		Menu->SetCombatOrchestrator(Orchestrator);
		TestEqual(TEXT("forgotten with the fight"), Menu->GetStickyInfusionLevel(Hero), 0);
	});

	It("offers no infusion on a weapon buff, and using one keeps the infusion on (B-620, D-275)", [this]()
	{
		if (!StartTwoWeaponDuel())
		{
			return;
		}
		UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
		ULoadoutComponent *Loadout = Hero->FindComponentByClass<ULoadoutComponent>();
		UWeaponData *Sword = Loadout ? Loadout->GetPrimaryWeapon() : nullptr;
		const UInfusionVFXComponent *VFX = Hero->FindComponentByClass<UInfusionVFXComponent>();
		if (!TestNotNull(TEXT("hero data"), HeroData) || !TestNotNull(TEXT("the sword in hand"), Sword) || !TestNotNull(TEXT("infusion"), VFX))
		{
			return;
		}
		HeroData->MaxEP = HeroData->CurrentEP = MENU_KEYS_PLENTY_EP;
		UAbilityData *Strike = NewObject<UAbilityData>(GetTransientPackage());
		Strike->BaseEnergyCost = MENU_KEYS_STRIKE_EP;
		UAbilityData *Rally = MakeWeaponBuff(ETargetType::Self);
		const auto OpenAttack = [this]()
		{
			FPieMenuButtonData Attack;
			Attack.Category = EPieMenuCategory::Attack;
			Menu->HandleSelection(Attack);
		};

		Sword->WeaponAttack = Strike;
		OpenAttack();
		Menu->PressMenuKey(EPieMenuCategory::Items);
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Level, 1);
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Element, VFX->GetCachedSources().IndexOfByKey(EInfusionSourceOption::Raw));
		TestTrue(TEXT("strike at Raw, Lv I"), Menu->PressMenuKey(EPieMenuCategory::Attack));
		TestEqual(TEXT("infusion on"), Menu->GetStickyInfusionLevel(Hero), 1);

		TestWorld->Tick(MENU_KEYS_SETTLE_FRAMES);
		HeroData->CurrentEP = MENU_KEYS_PLENTY_EP;
		Menu->OpenForActor(Hero);
		Sword->WeaponAttack = Rally;
		OpenAttack();
		TestEqual(TEXT("a weapon buff opens at no infusion"), Menu->GetPendingInfusionLevel(), 0);
		Menu->PressMenuKey(EPieMenuCategory::Items);
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Level, 2);
		TestEqual(TEXT("a level can't be picked"), Menu->GetPendingInfusionLevel(), 0);
		FPieMenuButtonData OnSelf;
		OnSelf.Category = EPieMenuCategory::Target;
		OnSelf.Targets.Add(Hero);
		Menu->HandleSelection(OnSelf);
		TestFalse(TEXT("rally used: the menu closed"), Menu->IsOpen());
		TestEqual(TEXT("the infusion stays on for the next strike"), Menu->GetStickyInfusionLevel(Hero), 1);
	});

	It("greys a skill the fighter can't pay the EP for, and the targets of a level it can't pay, with the reason (B-625)", [this]()
	{
		if (!StartTwoWeaponDuel())
		{
			return;
		}
		UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
		ULoadoutComponent *Loadout = Hero->FindComponentByClass<ULoadoutComponent>();
		UWeaponData *Sword = Loadout ? Loadout->GetPrimaryWeapon() : nullptr;
		const UInfusionVFXComponent *VFX = Hero->FindComponentByClass<UInfusionVFXComponent>();
		if (!TestNotNull(TEXT("hero data"), HeroData) || !TestNotNull(TEXT("the sword in hand"), Sword) || !TestNotNull(TEXT("infusion"), VFX))
		{
			return;
		}
		HeroData->CharacterData->CharacterClass = ECharacterClass::Caster;
		HeroData->CharacterData->InnateElement = ESpellElement::Fire;
		HeroData->MaxEP = MENU_KEYS_PLENTY_EP;
		HeroData->CurrentEP = MENU_KEYS_STRIKE_EP - 1;
		UAbilityData *Strike = NewObject<UAbilityData>(GetTransientPackage());
		Strike->Name = TEXT("Strike");
		Strike->BaseEnergyCost = MENU_KEYS_STRIKE_EP;
		Sword->WeaponAttack = Strike;
		Menu->OpenForActor(Hero);

		FPieMenuButtonData Row = FPieMenuButtonData::MakeDataButton(TEXT("Ability_0"), FText::FromString(Strike->Name), EPieMenuCategory::Ability, Strike, 0);
		Row.bEnabled = true;
		Menu->ShowActionCost(Row);
		TestFalse(TEXT("one EP short: greyed"), Row.bEnabled);
		TestEqual(TEXT("with the reason"), Row.Description.ToString(), FString::Printf(TEXT("Not enough EP (%d needed)."), MENU_KEYS_STRIKE_EP));

		HeroData->CurrentEP = MENU_KEYS_STRIKE_EP;
		Row.bEnabled = true;
		Menu->ShowActionCost(Row);
		TestTrue(TEXT("enough EP: it can be picked"), Row.bEnabled);

		FPieMenuButtonData Attack;
		Attack.Category = EPieMenuCategory::Attack;
		Menu->HandleSelection(Attack);
		auto FirstTarget = [this]()
		{
			const TArray<FPieMenuButtonData> Rows = Menu->RebuildCurrentPicker();
			const FPieMenuButtonData *Target = Rows.FindByPredicate([](const FPieMenuButtonData &Candidate) { return Candidate.Category == EPieMenuCategory::Target; });
			return Target ? TOptional<FPieMenuButtonData>(*Target) : TOptional<FPieMenuButtonData>();
		};
		TOptional<FPieMenuButtonData> Target = FirstTarget();
		if (!TestTrue(TEXT("a target row"), Target.IsSet())) return;
		TestTrue(TEXT("no infusion: the target can be picked"), Target->bEnabled);

		Menu->PressMenuKey(EPieMenuCategory::Items);
		const int32 InnateIndex = VFX->GetCachedSources().IndexOfByKey(EInfusionSourceOption::Innate);
		if (!TestTrue(TEXT("Innate offered"), InnateIndex != INDEX_NONE)) return;
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Element, InnateIndex);
		Menu->PickTargetPanelChoice(ETargetPanelChoice::Level, MENU_KEYS_INFUSION_LEVELS - 1);
		Target = FirstTarget();
		if (!TestTrue(TEXT("a target row"), Target.IsSet())) return;
		TestFalse(TEXT("a level it can't pay: the target is greyed"), Target->bEnabled);
		TestTrue(TEXT("with the reason"), Target->Description.ToString().StartsWith(TEXT("Not enough EP (")));
		TestFalse(TEXT("so it can't be confirmed"), Menu->ConfirmHighlightedTarget());
		TestTrue(TEXT("the menu stays in the target step"), Menu->IsOpen());

		Menu->PickTargetPanelChoice(ETargetPanelChoice::Level, 0);
		Target = FirstTarget();
		TestTrue(TEXT("back to no infusion: it can be picked again"), Target.IsSet() && Target->bEnabled);
	});

	It("drops the infusion of a weapon buff's or debuff's action, not of a strike's or a spell buff's (B-620, D-275)", [this]()
	{
		UAbilityData *Strike = NewObject<UAbilityData>(GetTransientPackage());
		Strike->BaseDamage = MENU_KEYS_STRIKE_EP;
		UAbilityData *Rally = MakeWeaponBuff(ETargetType::Ally);
		UAbilityData *Hex = MakeNoDamageSkill<UAbilityData>(ETargetType::Enemy, ESkillEffectType::DefenseDebuff);
		UAbilityData *Utility = NewObject<UAbilityData>(GetTransientPackage());
		Utility->BaseDamage = 0;
		Utility->TargetType = ETargetType::Self;
		USpellData *SpellBuff = MakeNoDamageSkill<USpellData>(ETargetType::Ally);
		TestTrue(TEXT("Rally (a buff) counts"), SupportSkillRules::IsWeaponBuffOrDebuff(Rally));
		TestTrue(TEXT("a debuff on a foe counts"), SupportSkillRules::IsWeaponBuffOrDebuff(Hex));
		TestFalse(TEXT("a strike doesn't"), SupportSkillRules::IsWeaponBuffOrDebuff(Strike));
		TestFalse(TEXT("a no-damage skill with no effect doesn't"), SupportSkillRules::IsWeaponBuffOrDebuff(Utility));
		TestFalse(TEXT("a spell buff doesn't: spells are naturally infused"), SupportSkillRules::IsWeaponBuffOrDebuff(SpellBuff));

		FAction SpellCast;
		SpellCast.ActionType = EActionType::Spell;
		SpellCast.SpellData = SpellBuff;
		SpellCast.SpellInfusionLevel = 2;
		TestEqual(TEXT("a spell buff keeps its infusion"), SupportSkillRules::WithoutWeaponBuffOrDebuffInfusion(SpellCast).SpellInfusionLevel, 2);

		FAction Infused;
		Infused.ActionType = EActionType::Ability;
		Infused.SelectedSource = EInfusionSourceOption::Raw;
		Infused.AbilityInfusionLevel = 2;
		Infused.bIceInfusion = true;
		Infused.SkillData = Rally;
		const FAction Dropped = SupportSkillRules::WithoutWeaponBuffOrDebuffInfusion(Infused);
		TestTrue(TEXT("the buff's infusion is dropped"), Dropped.SelectedSource == EInfusionSourceOption::None &&
															 Dropped.AbilityInfusionLevel == 0 && !Dropped.bIceInfusion);
		Infused.SkillData = Strike;
		const FAction Kept = SupportSkillRules::WithoutWeaponBuffOrDebuffInfusion(Infused);
		TestTrue(TEXT("the strike's is kept"), Kept.SelectedSource == EInfusionSourceOption::Raw && Kept.AbilityInfusionLevel == 2);
	});
}

#endif

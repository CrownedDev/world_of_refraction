// D-170, Q-393, D-218

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Combat/Presentation/ParryVisuals.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CombatCharacter.h"
#include "Character/CosmeticsData.h"
#include "Field/FieldSkillTypes.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Infusion/ElementColors.h"
#include "Loadout/LoadoutComponent.h"
#include "NiagaraSystem.h"

namespace
{
	TSoftObjectPtr<UNiagaraSystem> ParryTestVFX(const TCHAR *Name)
	{
		return TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(FString::Printf(TEXT("/Game/Test/%s.%s"), Name, Name)));
	}

	FParryVisualInputs WeaponGuardInputs()
	{
		FParryVisualInputs Inputs;
		Inputs.Guard = EGuardStyle::Weapon;
		Inputs.Spark = ParryTestVFX(TEXT("Spark"));
		Inputs.WeaponGuardEffect = ParryTestVFX(TEXT("WeaponCircle"));
		Inputs.UnarmedGuardEffect = ParryTestVFX(TEXT("BodyCircle"));
		return Inputs;
	}

	constexpr bool PARRY_TEST_NORMAL_GUARD = false;
}

BEGIN_DEFINE_SPEC(FParryVisualsSpec, "WoR.Presentation.ParryVisuals",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;

	ULoadoutComponent *SpawnDefender(ECharacterClass Class, ESpellElement Innate, bool bArmed)
	{
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = Class;
		Data->InnateElement = Innate;
		Data->Cosmetics = NewObject<UCosmeticsData>(GetTransientPackage());
		Data->Cosmetics->GuardSparkVFX = ParryTestVFX(TEXT("Spark"));
		Data->Cosmetics->WeaponGuardParryEffectVFX = ParryTestVFX(TEXT("WeaponCircle"));
		Data->Cosmetics->UnarmedGuardParryEffectVFX = ParryTestVFX(TEXT("BodyCircle"));
		return TestWorld->SpawnCombatantWithLoadout(Data, bArmed ? NewObject<UWeaponData>(GetTransientPackage()) : nullptr);
	}
END_DEFINE_SPEC(FParryVisualsSpec)

void FParryVisualsSpec::Define()
{
	Describe("the rule", [this]()
	{
		It("a weapon with no element sparks only", [this]()
		{
			const FParryVisualChoice Choice = ParryVisuals::Resolve(WeaponGuardInputs());
			TestTrue(TEXT("sparks"), Choice.Spark == ParryTestVFX(TEXT("Spark")));
			TestFalse(TEXT("no parry effect"), Choice.ShouldSpawnEffect());
			TestTrue(TEXT("no element source"), Choice.ElementSource == EParryElementSource::None);
		});

		It("unarmed with no element shows nothing", [this]()
		{
			FParryVisualInputs Inputs = WeaponGuardInputs();
			Inputs.Guard = EGuardStyle::Unarmed;
			const FParryVisualChoice Choice = ParryVisuals::Resolve(Inputs);
			TestFalse(TEXT("no spark"), Choice.ShouldSpawnSpark());
			TestFalse(TEXT("no parry effect"), Choice.ShouldSpawnEffect());
		});

		It("a weapon's crystal tints the weapon guard's effect, on top of the spark", [this]()
		{
			FParryVisualInputs Inputs = WeaponGuardInputs();
			Inputs.WeaponElement = ESpellElement::Fire;
			const FParryVisualChoice Choice = ParryVisuals::Resolve(Inputs);
			TestTrue(TEXT("sparks"), Choice.ShouldSpawnSpark());
			TestTrue(TEXT("the weapon guard's effect"), Choice.Effect == ParryTestVFX(TEXT("WeaponCircle")));
			TestTrue(TEXT("Fire, from the weapon"), Choice.Element == ESpellElement::Fire && Choice.ElementSource == EParryElementSource::Weapon);
			TestTrue(TEXT("Fire's colour"), Choice.Tint.Equals(ElementColors::GetColorForElement(ESpellElement::Fire)));
		});

		It("the loadout priority picks between adapter and weapon", [this]()
		{
			FParryVisualInputs Inputs = WeaponGuardInputs();
			Inputs.WeaponElement = ESpellElement::Fire;
			Inputs.MagicElement = ESpellElement::Water;
			Inputs.Priority = EParryElementPriority::Weapon;
			TestTrue(TEXT("Weapon first: Fire"), ParryVisuals::Resolve(Inputs).Element == ESpellElement::Fire);
			Inputs.Priority = EParryElementPriority::Magic;
			const FParryVisualChoice Magic = ParryVisuals::Resolve(Inputs);
			TestTrue(TEXT("Magic first: Water, from the adapter"), Magic.Element == ESpellElement::Water && Magic.ElementSource == EParryElementSource::Magic);
			Inputs.MagicElement = ESpellElement::None;
			TestTrue(TEXT("Magic first with none: the weapon's Fire"), ParryVisuals::Resolve(Inputs).Element == ESpellElement::Fire);
		});

		It("an unarmed guard has put the weapon away: its crystal doesn't count", [this]()
		{
			FParryVisualInputs Inputs = WeaponGuardInputs();
			Inputs.Guard = EGuardStyle::Unarmed;
			Inputs.WeaponElement = ESpellElement::Fire;
			TestFalse(TEXT("nothing"), ParryVisuals::Resolve(Inputs).ShouldSpawnEffect());
			Inputs.MagicElement = ESpellElement::Wind;
			const FParryVisualChoice Choice = ParryVisuals::Resolve(Inputs);
			TestTrue(TEXT("the unarmed guard's effect"), Choice.Effect == ParryTestVFX(TEXT("BodyCircle")));
			TestTrue(TEXT("Wind"), Choice.Element == ESpellElement::Wind);
		});

		It("a field pick: a swing guards with the weapon in its element, a pulse guards unarmed in its own (B-503s, D-218)", [this]()
		{
			FFieldAttackEntry Swing;
			FParryVisualInputs Inputs = WeaponGuardInputs();
			Inputs.MagicElement = ESpellElement::Wind;
			ParryVisuals::ApplyFieldPick(Inputs, Swing, /*bWeaponInHand=*/true);
			const FParryVisualChoice Plain = ParryVisuals::Resolve(Inputs);
			TestTrue(TEXT("a plain weapon: the spark only"), Plain.ShouldSpawnSpark() && !Plain.ShouldSpawnEffect());
			Swing.Element = ESpellElement::Lightning;
			ParryVisuals::ApplyFieldPick(Inputs, Swing, true);
			const FParryVisualChoice Infused = ParryVisuals::Resolve(Inputs);
			TestTrue(TEXT("infused: the spark and the weapon guard's effect in Lightning"),
					 Infused.ShouldSpawnSpark() && Infused.Effect == ParryTestVFX(TEXT("WeaponCircle")) && Infused.Element == ESpellElement::Lightning);
			ParryVisuals::ApplyFieldPick(Inputs, Swing, /*bWeaponInHand=*/false);
			TestTrue(TEXT("an unarmed swing guards unarmed, still Lightning"), Inputs.Guard == EGuardStyle::Unarmed &&
																				 ParryVisuals::Resolve(Inputs).Element == ESpellElement::Lightning);

			FFieldAttackEntry DarkFire;
			DarkFire.Kind = EFieldAttackKind::Innate;
			DarkFire.Element = ESpellElement::Fire;
			ParryVisuals::ApplyFieldPick(Inputs, DarkFire, true);
			const FParryVisualChoice Pulse = ParryVisuals::Resolve(Inputs);
			TestTrue(TEXT("a pulse: unarmed, no spark, the unarmed effect in Fire"), Inputs.Guard == EGuardStyle::Unarmed && !Pulse.ShouldSpawnSpark() &&
																						 Pulse.Effect == ParryTestVFX(TEXT("BodyCircle")) && Pulse.Element == ESpellElement::Fire);
			FFieldAttackEntry Ice = DarkFire;
			Ice.Element = ESpellElement::Water;
			Ice.bIce = true;
			ParryVisuals::ApplyFieldPick(Inputs, Ice, true);
			TestTrue(TEXT("Ice in Ice's colour"), ParryVisuals::Resolve(Inputs).Tint.Equals(ElementColors::Ice));
		});

		It("Generic is no colour; a Perfect Guard's flash replaces the spark but the effect plays", [this]()
		{
			FParryVisualInputs Inputs = WeaponGuardInputs();
			Inputs.WeaponElement = ESpellElement::Generic;
			TestFalse(TEXT("Generic: no effect"), ParryVisuals::Resolve(Inputs).ShouldSpawnEffect());
			Inputs.WeaponElement = ESpellElement::Light;
			Inputs.bPerfect = true;
			const FParryVisualChoice Perfect = ParryVisuals::Resolve(Inputs);
			TestFalse(TEXT("no spark (the flash plays)"), Perfect.ShouldSpawnSpark());
			TestTrue(TEXT("the effect, Light"), Perfect.ShouldSpawnEffect() && Perfect.Element == ESpellElement::Light);
		});
	});

	Describe("the defender", [this]()
	{
		BeforeEach([this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			TestTrue(TEXT("Test world created"), TestWorld->Create());
		});

		AfterEach([this]()
		{
			TestWorld.Reset();
		});

		It("a Refractor's circle takes its source element", [this]()
		{
			const ULoadoutComponent *Loadout = SpawnDefender(ECharacterClass::Caster, ESpellElement::Fire, false);
			if (!TestNotNull(TEXT("spawned"), Loadout)) return;
			const FParryVisualChoice Choice = ParryVisuals::ResolveForDefender(Loadout->GetOwner(), PARRY_TEST_NORMAL_GUARD);
			TestFalse(TEXT("unarmed: no spark"), Choice.ShouldSpawnSpark());
			TestTrue(TEXT("the unarmed guard's circle"), Choice.Effect == ParryTestVFX(TEXT("BodyCircle")));
			TestTrue(TEXT("Fire, its own"), Choice.Element == ESpellElement::Fire && Choice.ElementSource == EParryElementSource::Magic);
		});

		It("a weapon with no element sparks only", [this]()
		{
			const ULoadoutComponent *Loadout = SpawnDefender(ECharacterClass::Generic, ESpellElement::Generic, true);
			if (!TestNotNull(TEXT("spawned"), Loadout)) return;
			const FParryVisualChoice Choice = ParryVisuals::ResolveForDefender(Loadout->GetOwner(), PARRY_TEST_NORMAL_GUARD);
			TestTrue(TEXT("sparks"), Choice.Spark == ParryTestVFX(TEXT("Spark")));
			TestFalse(TEXT("no parry effect"), Choice.ShouldSpawnEffect());
		});

		It("guards with its field pick once it has one; never picked, the settings (B-503s, D-218)", [this]()
		{
			ULoadoutComponent *Loadout = SpawnDefender(ECharacterClass::Caster, ESpellElement::Water, true);
			UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
			UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
			UCharacterDataComponent *CharComp = Loadout ? Loadout->GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
			if (!TestTrue(TEXT("set up"), Party && CharComp)) return;
			Party->Members.Empty();
			FPartyMember &Record = Party->Members.AddDefaulted_GetRef();
			Record.PawnClass = ACombatCharacter::StaticClass();
			Record.CharacterData = CharComp->CharacterData;
			Record.MemberId = FGuid::NewGuid();
			CharComp->PartyMemberId = Record.MemberId;
			TestTrue(TEXT("never picked: the weapon guard setting"), Loadout->GetGuardStyle() == EGuardStyle::Weapon);
			constexpr int32 ICE_OPTION = 1;
			PartySession->SetMemberFieldAttackIndex(0, ICE_OPTION);
			TestTrue(TEXT("picked: the innate's pulse guards unarmed"), Loadout->GetGuardStyle() == EGuardStyle::Unarmed);
			const FParryVisualChoice Choice = ParryVisuals::ResolveForDefender(Loadout->GetOwner(), PARRY_TEST_NORMAL_GUARD);
			TestTrue(TEXT("the unarmed effect in Ice's colour, no spark"), !Choice.ShouldSpawnSpark() && Choice.Effect == ParryTestVFX(TEXT("BodyCircle")) &&
																			  Choice.Element == ESpellElement::Water && Choice.Tint.Equals(ElementColors::Ice));
		});

		It("the priority setting is the loadout's, default Weapon", [this]()
		{
			ULoadoutComponent *Loadout = SpawnDefender(ECharacterClass::Generic, ESpellElement::Generic, true);
			if (!TestNotNull(TEXT("spawned"), Loadout)) return;
			TestTrue(TEXT("default Weapon"), Loadout->GetParryElementPriority() == EParryElementPriority::Weapon);
			Loadout->SetParryElementPriority(EParryElementPriority::Magic);
			TestTrue(TEXT("Magic kept"), Loadout->GetParryElementPriority() == EParryElementPriority::Magic);
			TestTrue(TEXT("the resolver reads it"),
					 ParryVisuals::GatherInputs(Loadout->GetOwner(), PARRY_TEST_NORMAL_GUARD).Priority == EParryElementPriority::Magic);
		});
	});
}

#endif

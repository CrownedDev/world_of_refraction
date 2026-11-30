// CombatCharacter.cpp

#include "Character/CombatCharacter.h"

#include "Character/BattleConfigComponent.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/AI/CombatAIController.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Currency/CurrencyComponent.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Weapons/WeaponMeshComponent.h"
#include "Infusion/InfusionVFXComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "AbilitySystemComponent.h"
#include "GAS/WoRAttributeSyncComponent.h"
#include "GAS/WoRTurnEffectTracker.h"
#include "GAS/WoREffectMirrorComponent.h"
#include "Combat/StatusBarStateComponent.h"
#include "Combat/CombatPresentationComponent.h"
#include "Combat/Grid/CombatGridSlotComponent.h"
#include "GAS/WoRAttributeSets.h"

ACombatCharacter::ACombatCharacter()
{
    CharacterDataComponent = CreateDefaultSubobject<UCharacterDataComponent>(TEXT("CharacterDataComponent"));
    WeaponMeshComponent = CreateDefaultSubobject<UWeaponMeshComponent>(TEXT("WeaponMeshComponent"));
    CurrencyComponent = CreateDefaultSubobject<UCurrencyComponent>(TEXT("CurrencyComponent"));
    InventoryComponent = CreateDefaultSubobject<UInventoryComponent>(TEXT("InventoryComponent"));
    CrystalInventoryComponent = CreateDefaultSubobject<UCrystalInventoryComponent>(TEXT("CrystalInventoryComponent"));
    EvolutionInventoryComponent = CreateDefaultSubobject<UEvolutionInventoryComponent>(TEXT("EvolutionInventoryComponent"));
    InfusionVFXComponent = CreateDefaultSubobject<UInfusionVFXComponent>(TEXT("InfusionVFXComponent"));
    LoadoutComponent = CreateDefaultSubobject<ULoadoutComponent>(TEXT("LoadoutComponent"));
    BrokenDarknessComponent = CreateDefaultSubobject<UBrokenDarknessManager>(TEXT("BrokenDarknessComponent"));
    BattleConfigComponent = CreateDefaultSubobject<UBattleConfigComponent>(TEXT("BattleConfigComponent"));

    AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
    AbilitySystemComponent->SetIsReplicated(true);
    AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
    VitalsAttributes = CreateDefaultSubobject<UWoRAttributeSet_Vitals>(TEXT("VitalsAttributes"));
    StatsAttributes = CreateDefaultSubobject<UWoRAttributeSet_Stats>(TEXT("StatsAttributes"));
    ResistanceAttributes = CreateDefaultSubobject<UWoRAttributeSet_Resistance>(TEXT("ResistanceAttributes"));
    AttributeSyncComponent = CreateDefaultSubobject<UWoRAttributeSyncComponent>(TEXT("AttributeSyncComponent"));
    TurnEffectTracker = CreateDefaultSubobject<UWoRTurnEffectTracker>(TEXT("TurnEffectTracker"));
    EffectMirrorComponent = CreateDefaultSubobject<UWoREffectMirrorComponent>(TEXT("EffectMirrorComponent"));
    StatusBarState = CreateDefaultSubobject<UStatusBarStateComponent>(TEXT("StatusBarState"));
    CombatPresentation = CreateDefaultSubobject<UCombatPresentationComponent>(TEXT("CombatPresentation"));
    GridSlot = CreateDefaultSubobject<UCombatGridSlotComponent>(TEXT("GridSlot"));

    AIControllerClass = ACombatAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

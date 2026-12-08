// Q-391, D-254, D-260, D-261, D-264, D-263, Q-111, Q-391c, D-024

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/Actions/ActionStructs.h"
#include "Combat/Defense/EDefenseType.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "UI/Combat/Battle/BattleHUDCard.h"
#include "UI/Combat/PieMenuButtonData.h"
#include "UI/Combat/Battle/BattleHUDView.h"
#include "UI/Combat/Battle/BattleIntelView.h"
#include "UI/Combat/Battle/DamageNumberView.h"
#include "BattleHUDWidget.generated.h"

class ACombatOrchestrator;
class UActionExecutor;
class UBattleCommandMenuWidget;
class UBattleIntelWidget;
class UCombatCommandMenuSubsystem;
class UDefenseSystem;
enum class ECombatState : uint8;
class UBorder;
class UCombatPresentationComponent;
class UCanvasPanel;
class UCharacterDataComponent;
class ULoadoutComponent;
class UPanelWidget;
class UProgressBar;
class USkillEffectManager;
class UStatusBarStateComponent;
class UStatusBuildupManager;
class UTextBlock;
class UTexture;
class UTextureRenderTarget2D;
class UTurnManager;
class UTurnStateComponent;
class UVerticalBox;
class UWeaponData;
class UWoREffectMirrorComponent;

/** One pooled floating damage number. */
USTRUCT()
struct FBattleDamageNumber
{
	GENERATED_BODY()

	TWeakObjectPtr<AActor> Target;
	FCombatHitShown Hit;
	FDamageNumberStyle Style;
	FVector WorldPoint = FVector::ZeroVector;
	double SpawnTime = 0.0;
	int32 StackIndex = 0;
	float StackLift = 0.0f;  // S-145: the rows the newer ones on its target pushed it up, each by its own height
	bool bLive = false;

	UPROPERTY()
	TObjectPtr<UTextBlock> Text;
};

UCLASS()
class WORLD_OF_REFRACTION_API UBattleHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Initialise(const TArray<AActor *> &Party, const TArray<AActor *> &Enemies);

	void Teardown();

	FString GetBattleHUDString() const;

	const TArray<FBattleHUDCard> &GetCards() const { return Cards; }
	const TArray<FText> &GetTurnLines() const { return TurnLines; }
	const TArray<FBattleTurnHex> &GetTurnHexes() const { return TurnHexes; }
	bool IsTurnOrderColumn() const { return bTurnOrderColumn; }
	const FText &GetStatusPanelText() const { return StatusPanelText; }
	bool IsStatusPanelOpen() const { return bStatusPanelOpen; }

	void SetStatusPanelOpen(bool bOpen);

	// D-261, D-254
	void InspectCard(int32 CardIndex);

	// D-261
	void OpenIntel(int32 CardIndex);
	void ToggleIntel();
	// D-262
	void CycleIntel();
	void PressIntelKey();
	bool IsIntelKeyCycle() const;
	void StepIntelTab(int32 Delta);
	void SelectIntelTab(int32 Tab);
	void CloseIntel();
	bool IsIntelOpen() const { return bIntelOpen; }
	UBattleCommandMenuWidget *GetCommandMenu() const { return CommandMenu; }
	int32 GetIntelTab() const { return IntelTab; }
	const TArray<FBattleIntelPage> &GetIntelPages() const { return IntelPages; }
	TArray<int32> GetIntelCardOrder() const;

	// D-263
	int32 GetMarkedCardIndex() const;

	// D-270
	bool PickFighterUnderPointer();
	AActor *GetOfferedFighterAt(const FVector2D &Point) const;
	static int32 PickNearestBoxAt(const TArray<FBox2D> &Boxes, const TArray<double> &Distances, const FVector2D &Point);
	FString GetOfferedFighterBoxesString() const;

	// OBSOLETE (B-586, D-261): inspect moved to Intel; always INDEX_NONE now.
	int32 GetInspectedCardIndex() const { return InspectedCard; }

	void ShowDamageNumber(AActor *Target, const FCombatHitShown &Hit);

	/** A damage number or a word (S-10: "Dodged") rising over Target from the shared pool. */
	void ShowFloatingText(AActor *Target, const FCombatHitShown &Hit, const FDamageNumberStyle &Style);

	/** S-121: a turn that starts with the fighter who took the turn before it (a first-strike opening round, a bonus turn)
	 *  floats "Again" over it, so a repeat turn doesn't read as a lost End Turn. */
	void NoteTurnStart(AActor *Actor);

	int32 GetLiveDamageNumberCount() const;
	const TArray<FBattleDamageNumber> &GetDamageNumbers() const { return DamageNumbers; }

	int32 GetFeaturedCardIndex() const;

	// OBSOLETE (B-436g): the menu sits in the HUD's party column now (SetCommandMenu); used only when no HUD is built.
	static FVector2D GetCommandMenuOffset();

	// D-260
	void SetCommandMenu(UBattleCommandMenuWidget *Menu);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void AddCard(AActor *Actor, bool bParty);
	void LayoutPartyCards();

	void RefreshPools();
	void RefreshStatuses();
	void RefreshTurnStrip();
	void RefreshGear();
	void PushToWidgets();

	static void SetCardBuildup(FBattleHUDCard &Card, float Current, float Max, ESpellElement PendingElement, const AActor *Source);

	TArray<FActiveSkillEffect> GetStatusesOf(AActor *Actor) const;

	void EnsureDamageNumberPool();
	void BuildDamageNumberWidgets(UCanvasPanel *Canvas);
	void StepDamageNumbers();
	void PlaceDamageNumber(FBattleDamageNumber &Number, double Now);
	void HideDamageNumber(FBattleDamageNumber &Number);

	UFUNCTION()
	void HandleHitShown(AActor *Target, const FCombatHitShown &Hit);

	UFUNCTION()
	void HandlePoolChanged(int32 Current, int32 Max);

	UFUNCTION()
	void HandleLifeChanged(AActor *Actor);

	UFUNCTION()
	void HandleEffectChanged(AActor *Target, const FActiveSkillEffect &Effect);

	/** S-149b: refreshes the badges and floats a fight effect's name over its holder (not a permanent gear effect). */
	UFUNCTION()
	void HandleEffectApplied(AActor *Target, const FActiveSkillEffect &Effect);

	UFUNCTION()
	void HandleEffectCountChanged(AActor *Target, const FActiveSkillEffect &Effect, int32 Count);

	UFUNCTION()
	void HandleHeldSnapshotChanged(AActor *Holder);

	UFUNCTION()
	void HandleTurnStarted(AActor *Actor, int32 TurnNumber);

	UFUNCTION()
	void HandleTurnStateChanged();

	/** The picker's highlight moved (null: none). */
	UFUNCTION()
	void HandleTargetHighlighted(AActor *Actor, AActor *Target, int32 TargetCount);

	UFUNCTION()
	void HandleCommandMenuClosed();

	/** Any menu view change (a level or element pick in the target step too): the ghost follows. */
	UFUNCTION()
	void HandleCommandMenuReady(const TArray<FPieMenuButtonData> &Buttons);

	void RefreshHPGhost();

	void SetMarkedTarget(AActor *Target);

	void PlaceTargetMarker();

	void CloseIntelForFight(const TCHAR *Why);

	/** A guard / dodge prompt for a party member (the cue, then the window). */
	UFUNCTION()
	void HandleDefenseCue(AActor *Defender, float TimeUntilWindow);

	UFUNCTION()
	void HandleDefenseWindowOpened(AActor *Defender, float AttackSize, float WindowDuration);

	/** S-10: an enemy that dodged or guarded a hit shows the word where the damage number would be. */
	UFUNCTION()
	void HandleDefenseResolved(AActor *Defender, AActor *Attacker, EDefenseType DefenseType, bool bPerfect, int32 ImpactIndex,
							   float AttackEnergyCost);

	/** S-118: a party member's result for each hit it was dealt (misses too) rises beside that hit's number. */
	UFUNCTION()
	void HandleDefenseAttempt(AActor *Defender, AActor *Attacker, EDefenseAttemptResult Result, int32 ImpactIndex, float TimingSeconds);

	/** Victory, defeat, a draw or a flight. */
	UFUNCTION()
	void HandleCombatStateChanged(ECombatState NewState);
	/** S-88: an attack armed to land on a later turn shows "Gathering <skill>" over its user. */
	UFUNCTION()
	void HandleActionArmed(AActor *Caster, const FAction &Action, int32 DelayTurns);

	/** A left click on a party card (UBorder::OnMouseButtonDownEvent, one handler for all of them). (D-254) */
	UFUNCTION()
	FEventReply HandleCardMouseDown(FGeometry MyGeometry, const FPointerEvent &MouseEvent);

	/** The pointer over a fighter marks it in an open single-target picker (the picker ignores one it doesn't offer). (D-270) */
	UFUNCTION()
	void HandleFighterCursorOver(AActor *Fighter);
	/** A left click on a fighter marks and confirms it in an open single-target picker. (D-270) */
	UFUNCTION()
	void HandleFighterClicked(AActor *Fighter, FKey ButtonPressed);
	// D-270
	bool PickFighter(AActor *Fighter);
	void HoverFighterUnderPointer();
	bool GetFighterScreenBox(const AActor *Fighter, FBox2D &OutBox, double &OutDistance) const;

	// OBSOLETE (B-586, D-261): Intel replaced the inspect; kept until PIE (docs/PIE/Sweep.md).
	FText BuildInspectText(const FBattleHUDCard &Card) const;

	void RefreshIntelPages();

	void HandleIntelStepClicked(int32 Delta);

	UFUNCTION()
	void HandleBuildupChanged(AActor *Target, float Current, float Max, ESpellElement PendingElement, AActor *Source);

	UFUNCTION()
	void HandleLoadoutChanged(int32 NewLoadoutIndex);

	UFUNCTION()
	void HandleActiveWeaponChanged(UWeaponData *NewWeapon);

	UPROPERTY(Transient)
	TArray<FBattleHUDCard> Cards;

	TArray<FText> TurnLines;
	TArray<FBattleTurnHex> TurnHexes;
	int32 TurnsShown = BattleHUDView::DEFAULT_TURNS_SHOWN;
	bool bTurnOrderColumn = false;

	// Q-590
	UTexture *FindFace(const AActor *Actor);
	TMap<const AActor *, UTextureRenderTarget2D *> FaceCaptures;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextureRenderTarget2D>> FaceTargets;
	FText StatusPanelText;
	bool bStatusPanelOpen = false;
	// D-254
	int32 InspectedCard = INDEX_NONE;
	bool bBound = false;
	int32 CurrentTurnNumber = 1;
	int32 LastActingPartyCard = INDEX_NONE;
	TWeakObjectPtr<AActor> LastTurnActor;  // S-121

	TWeakObjectPtr<USkillEffectManager> BoundEffects;
	TWeakObjectPtr<UTurnStateComponent> BoundTurnState;
	TWeakObjectPtr<UTurnManager> BoundTurnManager;
	TArray<TWeakObjectPtr<UWoREffectMirrorComponent>> BoundMirrors;
	TArray<TWeakObjectPtr<UCombatPresentationComponent>> BoundPresentations;
	TWeakObjectPtr<UStatusBuildupManager> BoundBuildup;
	TArray<TWeakObjectPtr<UStatusBarStateComponent>> BoundBarStates;
	TWeakObjectPtr<UDefenseSystem> BoundDefense;
	TWeakObjectPtr<UActionExecutor> BoundExecutor;
	TWeakObjectPtr<ACombatOrchestrator> BoundOrchestrator;
	TWeakObjectPtr<UCombatCommandMenuSubsystem> BoundMenu;
	TWeakObjectPtr<AActor> MarkedTarget;
	FTimerHandle TargetMarkerTimer;
	TOptional<FVector2D> LastHoverPointer;

	FTimerHandle LowHPPulseTimer;
	void UpdateLowHPPulse();
	void StepLowHPPulse();

	UPROPERTY(Transient)
	TArray<FBattleDamageNumber> DamageNumbers;

	FTimerHandle DamageNumberTimer;
	int32 DamageNumbersShown = 0;
	FString LastDamageNumber;

	/** The turn order's two hexagon strips, built once; one shows. */
	UPROPERTY()
	TObjectPtr<UPanelWidget> TurnRow;

	UPROPERTY()
	TObjectPtr<UPanelWidget> TurnColumn;

	UPROPERTY()
	TObjectPtr<UBorder> StatusPanel;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusPanelBody;

	/** The command menu in the party column (UCombatHUD made it). */
	UPROPERTY()
	TObjectPtr<UBattleCommandMenuWidget> CommandMenu;

	/** The Intel panel, its open tab and pages (plain data; the widget only draws). (D-261) */
	UPROPERTY()
	TObjectPtr<UBattleIntelWidget> IntelPanel;
	bool bIntelOpen = false;
	int32 IntelTab = 0;
	TArray<FBattleIntelPage> IntelPages;

	/** Hidden while Intel is open, which takes the enemy cards' place under the turn order: the enemy cards, the command menu's holder and the corner hints' holder. */
	UPROPERTY()
	TObjectPtr<UWidget> EnemyColumn;
	UPROPERTY()
	TObjectPtr<UWidget> MenuHolder;
	UPROPERTY()
	TObjectPtr<UWidget> CornerHints;

	// D-262
	void UpdateIntelCamera();
	TWeakObjectPtr<AActor> IntelCameraSubject;
};

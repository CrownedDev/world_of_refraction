// D-076

#pragma once

#include "CoreMinimal.h"
#include "Field/FieldSkillTypes.h"
#include "GameFramework/PlayerController.h"
#include "Templates/SubclassOf.h"
#include "WoRHubController.generated.h"

class ACombatCharacter;
class UCommonActivatableWidget;
class UInputAction;
class UWoRRootLayout;
struct FInputActionValue;
class UFieldMovementComponent;

/** Which non-combat context this controller is driving. ⚠️ Combat is deliberately NOT a value here. */
UENUM(BlueprintType)
enum class EHubMode : uint8
{
	Hub,
	Trial
};

UCLASS()
class WORLD_OF_REFRACTION_API AWoRHubController : public APlayerController
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Hub")
	EHubMode GetHubMode() const { return CurrentMode; }

	UFUNCTION(BlueprintCallable, Category = "Hub")
	void SetHubMode(EHubMode NewMode);

	/** Push a widget onto the root layout's menu layer. */
	UFUNCTION(BlueprintCallable, Category = "Hub|UI")
	UCommonActivatableWidget *PushMenu(TSubclassOf<UCommonActivatableWidget> WidgetClass);

	UFUNCTION(BlueprintCallable, Category = "Hub|UI")
	void PopMenu();

	UFUNCTION(BlueprintPure, Category = "Hub|UI")
	UWoRRootLayout *GetRootLayout() const { return RootLayout; }

	/** Opens the game menu (UPauseMenuWidget) on the menu layer; nothing when a screen is already up. IA_ToggleMenu calls it; also callable from BP / console (wor.UI.Pause). */
	UFUNCTION(BlueprintCallable, Category = "Hub|UI")
	void OpenGameMenu();

	/** Interact with the nearest in-range door / merchant / recruit / map feature. Also callable from BP / console. */
	UFUNCTION(BlueprintCallable, Category = "Hub|Interaction")
	void InteractWithNearest();

	/** Debug: what E would hit right now, with distances. */
	UFUNCTION(BlueprintCallable, Category = "Hub|Interaction|Debug")
	FString GetInteractionStateString() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn *InPawn) override;
	virtual void SetPawn(APawn *InPawn) override;
	virtual void SetupInputComponent() override;

	/** Leave empty to use DefaultInteractAction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hub|Input")
	TObjectPtr<UInputAction> InteractAction;

	/** IA_Interact, set in Config/DefaultGame.ini; loaded when InteractAction is empty (B-205). */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Hub|Input")
	TSoftObjectPtr<UInputAction> DefaultInteractAction;

	/** Uses the possessed pawn's active field skill (double-tap sprint). Leave empty to use DefaultFieldMovementSkillAction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hub|Input")
	TObjectPtr<UInputAction> FieldMovementSkillAction;

	/** IA_Field_MovementSkill, set in Config/DefaultGame.ini once B-214g makes the asset; until then
	 *  wor.Field.Activate stands in. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Hub|Input")
	TSoftObjectPtr<UInputAction> DefaultFieldMovementSkillAction;

	/** The field attack, on release (left mouse, RB). (D-217) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hub|Input")
	TObjectPtr<UInputAction> FieldAttackAction;

	UPROPERTY(Config, EditDefaultsOnly, Category = "Hub|Input")
	TSoftObjectPtr<UInputAction> DefaultFieldAttackAction;

	/** Held, opens the field attack wheel (R, RB); a tap does nothing. (D-217) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hub|Input")
	TObjectPtr<UInputAction> FieldSwitchSourceAction;

	UPROPERTY(Config, EditDefaultsOnly, Category = "Hub|Input")
	TSoftObjectPtr<UInputAction> DefaultFieldSwitchSourceAction;

	/** Fly up (+) / down (-) while flying, a 1D axis. Leave empty to use DefaultFieldFlyVerticalAction (IA_Field_FlyVertical). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hub|Input")
	TObjectPtr<UInputAction> FieldFlyVerticalAction;

	UPROPERTY(Config, EditDefaultsOnly, Category = "Hub|Input")
	TSoftObjectPtr<UInputAction> DefaultFieldFlyVerticalAction;

	/** Opens the game menu. Leave empty to use DefaultToggleMenuAction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hub|Input")
	TObjectPtr<UInputAction> ToggleMenuAction;

	/** IA_ToggleMenu, set in Config/DefaultGame.ini; loaded when ToggleMenuAction is empty. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Hub|Input")
	TSoftObjectPtr<UInputAction> DefaultToggleMenuAction;

	/** Leader pawn class for the lazily created Trial Party. Null = the possessed pawn's class,
	 *  then PartySessionSubsystem's DefaultSoloPawnClass. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hub|Party")
	TSoftClassPtr<ACombatCharacter> LocalPartyPawnClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hub|Party")
	bool bEnsureLocalPartyOnPossess = true;

	/** WBP deriving from UWoRRootLayout. Unset is a graceful skip, not a crash —
	 *  the same tolerance UMerchantShopSubsystem applies to its window class, so
	 *  a controller with no layout authored still plays. */
	UPROPERTY(EditDefaultsOnly, Category = "Hub|UI")
	TSubclassOf<UWoRRootLayout> RootLayoutClass;

private:
	/** Created once in BeginPlay, owned for the controller's lifetime. Transient:
	 *  a widget is runtime state and must never be saved with the controller. */
	UPROPERTY(Transient)
	TObjectPtr<UWoRRootLayout> RootLayout;

	/** The interact prompt and the money chip (a viewport widget; local player only). */
	UPROPERTY(Transient)
	TObjectPtr<class UHubHUDWidget> HubHUD;

	EHubMode CurrentMode = EHubMode::Hub;

	/** The field keys made in code (attack, source cycle, fly up / down) when no asset is set; mapped at WoRInputPriority::FIELD_KEYS. */
	UPROPERTY(Transient)
	TObjectPtr<class UInputMappingContext> FieldKeysContext;

	void BuildCodeFieldActions();

	/** A tap of Tab opens the game menu too (Esc ends PIE in the editor). */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> GameMenuTabAction;
	UPROPERTY(Transient)
	TObjectPtr<class UInputMappingContext> GameMenuTabContext;
	void BuildGameMenuTabKey();

	/** S-49: Appraise the nearest enemy (Kit Sight's field use, Q-572): F / D-pad Down, code-built, not eaten. */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FieldAppraiseAction;
	UPROPERTY(Transient)
	TObjectPtr<class UInputMappingContext> FieldAppraiseContext;
	void BuildFieldAppraiseKey();
	void HandleFieldAppraise(const FInputActionValue &Value);

	double FieldAttackPressTime = 0.0;
	bool bFieldAttackPressed = false;

	/** S-120: the interact action's Triggered is logged once per press (it repeats while E is held). */
	bool bInteractTriggerLogged = false;
	// D-218
	bool bFieldSourcePressed = false;
	FTimerHandle FieldWheelOpenTimer;

	/** The wheel's keys, made in code and mapped only while it is up (IMC_Field_Wheel, priority FIELD_WHEEL, eaten). (D-217, D-222) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FieldWheelPickAction;
	/** Mapped only to eat the mouse's travel while the wheel is up; the cursor picks (FieldWheelHoverTimer). */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FieldWheelMouseAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FieldWheelElementAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FieldWheelScrollAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FieldWheelConfirmAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FieldWheelCloseAction;
	UPROPERTY(Transient)
	TObjectPtr<class UInputMappingContext> FieldWheelContext;
	/** The entries read when the wheel opened, and its pick; INDEX_NONE: the wheel is down. */
	UPROPERTY(Transient)
	TArray<FFieldAttackEntry> FieldWheelEntries;
	int32 FieldWheelPick = INDEX_NONE;
	int32 FieldWheelKept = INDEX_NONE;
	bool bFieldWheelCursor = false;
	FTimerHandle FieldWheelHoverTimer;
	FVector2f FieldWheelCursorAt = FVector2f::ZeroVector;

	bool IsFieldWheelOpen() const { return FieldWheelPick != INDEX_NONE; }
	void BuildFieldWheelKeys();
	void OpenFieldWheel();
	void CloseFieldWheel();
	void ConfirmFieldWheel();
	void HandleFieldWheelPick(const FInputActionValue &Value);
	void HandleFieldWheelElement(const FInputActionValue &Value);
	void HandleFieldWheelScroll(const FInputActionValue &Value);
	void HandleFieldWheelConfirm(const FInputActionValue &Value);
	void HandleFieldWheelClose(const FInputActionValue &Value);
	void UpdateFieldWheelHover();
	void PickFieldWheelSlice(int32 Slice);
	void StepFieldWheelElement(int32 Delta);
	void StepFieldWheelPiece(int32 Delta);

	void HandleInteractPressed(const FInputActionValue &Value);

	/** S-120: logs that the interact action triggered (the packaged game showed no Interact line at all). */
	void HandleInteractTriggered(const FInputActionValue &Value);
	void HandleFieldMovementSkill(const FInputActionValue &Value);
	void HandleFieldAttackStarted(const FInputActionValue &Value);
	void HandleFieldAttackCompleted(const FInputActionValue &Value);
	void HandleFieldAttackCanceled(const FInputActionValue &Value);
	void HandleFieldSwitchSourceStarted(const FInputActionValue &Value);
	void HandleFieldSwitchSource(const FInputActionValue &Value);
	void HandleFieldSwitchSourceCanceled(const FInputActionValue &Value);
	void HandleFieldFlyVertical(const FInputActionValue &Value);

	UFieldMovementComponent *GetFieldMovement() const;
	void HandleToggleMenu(const FInputActionValue &Value);

	void EnsureFieldMovement(APawn *InPawn) const;
};

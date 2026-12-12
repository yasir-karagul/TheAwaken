// Public/GameFrameworkClassTable/AwakenPlayerController.h
#pragma once
#include "GameFramework/PlayerController.h"
#include "AwakenPlayerController.generated.h"

class UInputMappingContext;
class UDialogueComponent;
class UScreenEffectComponent;
class UAudioListenerComponent;
class UActionInputComponent;
class UCosmeticEventRelayComponent;
class UCinematicRelayComponent;
class USessionRelayComponent;
class UFirstPersonCameraComponent;
struct FS_CameraComfortSettings;

UCLASS()
class THEAWAKEN_API AAwakenPlayerController : public APlayerController{
    GENERATED_BODY()
public:
    AAwakenPlayerController();

    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    // Doc B04 step 5: every new Character (first spawn and every respawn) gets the chosen field of view and settings again.
    virtual void AcknowledgePossession(APawn* possessedPawn) override;
    // Doc B04 step 8: the look limit of a rope ride or a climb is applied to the yaw after the engine has turned the view.
    virtual void UpdateRotation(float deltaTime) override;
    // Doc B20 Step 13 and 16: the host closed this connection and the reason is the kick text (G8).
    virtual void ClientWasKicked_Implementation(const FText& kickReason) override;
    // Doc B20 Step 13: a leaving player's pawn is handled by the session when the session owns the leave.
    virtual void PawnLeavingGame() override;

    USessionRelayComponent* getSessionRelay() const{
        return sessionRelay;
    }

    UScreenEffectComponent* getScreenEffects() const{
        return screenEffects;
    }

    /** Doc R12 11.1 (R12-IG13). The input layer (R04, B17) calls this from its Enhanced Input action callbacks on the owning machine.
     *  At most one unreliable call per heartbeatIntervalSeconds reaches the host, which keeps the time of the last one. */
    void noteInputActivity();

    /** Host only. Seconds since the host last heard from this player's input. The PlayerState sleep adapter reads it. */
    double getSecondsSinceLastInput() const;

    /** Doc B17 3.13. Called by ULocalUIManager after Settings.Changed: applies the camera comfort values and the
     *  press-once switch again. Local machine only. */
    void refreshSettings();

    UFUNCTION(Server, Unreliable)
    void serverInputHeartbeat();

    /** K62, Doc B22 3.3: a Host dev command typed on a client, sent once to the host. The host runs it only for its own player and
     *  logs a refusal otherwise (Dev.FailReason.NotAuthority). A Shipping build ignores it. */
    UFUNCTION(Server, Reliable)
    void serverRunDevCommand(const FString& commandName, const TArray<FString>& arguments);

private:
    void addInputMappings();
    // Doc B04 step 5 item 3. Reads the settings store of Doc B17 3.13 (UAwakenGameUserSettings).
    FS_CameraComfortSettings readComfortSettings() const;
    void applyComfortSettings();
    // Doc B17 3.13: "press once instead of hold" goes to the interaction component of the current pawn.
    void applyInteractionSettings();
    void stampInputOnHost();

    static constexpr double heartbeatIntervalSeconds = 5.0;
    double lastInputHostTime = 0.0;   // host world time of the last heartbeat
    double lastHeartbeatSentTime = -1000.0;   // owning machine, to rate-limit the call

    UPROPERTY(EditDefaultsOnly, Category="Awaken|Input")
    TArray<TObjectPtr<UInputMappingContext>> defaultMappings;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDialogueComponent> dialogue;

    // Doc R04 A5: binds DA_ActionInputMap to the ability system. Set inputMap on this component in the controller Blueprint.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UActionInputComponent> actionInput;

    // Doc B21 A.3 (gap G2): the client call of the cosmetic event channel.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCosmeticEventRelayComponent> cosmeticRelay;

    // Doc R17 5 (PROPOSED, decision 5): the calls between the host and this player's machine for a scene.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCinematicRelayComponent> cinematicRelay;

    // Doc B20 (Session guide, Step 4 and 11): the calls between the host and this player's machine for the session (leave, chat, host handover).
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USessionRelayComponent> sessionRelay;

    // Doc B04 step 5: a default subobject (not NewObject at BeginPlay), so cameraConfig and screenEffectMaterial can be set in the controller Blueprint.
    // It switches itself off on a controller that is not local.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UScreenEffectComponent> screenEffects;

    // Cached for UpdateRotation, which runs every frame. Refreshed when the pawn changes.
    TWeakObjectPtr<UFirstPersonCameraComponent> lookCamera;

    UPROPERTY()
    TObjectPtr<UAudioListenerComponent> audioListener;
};
// Private/GameFrameworkClassTable/AwakenPlayerController.cpp
#include "GameFrameworkClassTable/AwakenPlayerController.h"
#include "DevToolsTestingFramework/AwakenDevCommands.h"
#include "GameFrameworkClassTable/AwakenGameMode.h"
#include "DialogueFramework/DialogueComponent.h"
#include "AbilityActionFramework/ActionInputComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventRelayComponent.h"
#include "CinematicFramework/CinematicRelayComponent.h"
#include "SessionLobbyFramework/SessionRelayComponent.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "GameplayTagContainer.h"
#include "CameraFramework/ScreenEffectComponent.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "CameraFramework/01Structs/S_CameraFramework.h"
#include "AudioFramework/AudioListenerComponent.h"
#include "DevToolsTestingFramework/AwakenCheatManager.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "GameFlowSaveSlotFramework/AwakenMainMenuGameMode.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/DA_UIConfig.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"

AAwakenPlayerController::AAwakenPlayerController(){
    dialogue = CreateDefaultSubobject<UDialogueComponent>(TEXT("Dialogue"));
    actionInput = CreateDefaultSubobject<UActionInputComponent>(TEXT("ActionInput"));
    cosmeticRelay = CreateDefaultSubobject<UCosmeticEventRelayComponent>(TEXT("CosmeticRelay"));
    cinematicRelay = CreateDefaultSubobject<UCinematicRelayComponent>(TEXT("CinematicRelay"));   // Doc R17 5
    sessionRelay = CreateDefaultSubobject<USessionRelayComponent>(TEXT("SessionRelay"));   // Doc B20
    screenEffects = CreateDefaultSubobject<UScreenEffectComponent>(TEXT("ScreenEffects"));
#if UE_WITH_CHEAT_MANAGER
    CheatClass = UAwakenCheatManager::StaticClass();
#endif
}

void AAwakenPlayerController::ClientWasKicked_Implementation(const FText& kickReason){
    // The host sends the reason as the kick text: a Session.EndReason.* tag, or a join-refusal tag (Doc B20 G8).
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleKickedByHost(FGameplayTag::RequestGameplayTag(FName(*kickReason.ToString()), false));
    }
    Super::ClientWasKicked_Implementation(kickReason);
}

void AAwakenPlayerController::PawnLeavingGame(){
    // Only when this controller is going away. When the session owns the leave it has already dealt with the pawn (kept it frozen or destroyed it).
    USessionSubsystem* session = USessionSubsystem::get(this);
    if(session != nullptr && IsActorBeingDestroyed() && session->handleLeaving(this)){
        return;
    }
    Super::PawnLeavingGame();
}

void AAwakenPlayerController::BeginPlay(){
    Super::BeginPlay();
    if(HasAuthority()){
        stampInputOnHost();   // a new player is not Away from the first second
    }
    if(!IsLocalController()){
        return;
    }
    audioListener = NewObject<UAudioListenerComponent>(this);
    audioListener->RegisterComponent();
    addInputMappings();

    // Doc B17 3.5: a fresh layout is attached to every local controller, so a level change builds a new one.
    ULocalPlayer* localPlayer = GetLocalPlayer();
    ULocalUIManager* manager = localPlayer != nullptr ? localPlayer->GetSubsystem<ULocalUIManager>() : nullptr;
    if(manager != nullptr){
        manager->attachToController(this);
        // The Main Menu level opens its screen on boot. attachToController builds the layout at once, so the screen can open now.
        if(Cast<AAwakenMainMenuGameMode>(GetWorld()->GetAuthGameMode()) != nullptr){
            FGameplayTag refusal;
            manager->openScreen(T_UI_Screen_MainMenu, FGuid(), refusal);
        }
    }
}

void AAwakenPlayerController::SetupInputComponent(){
    Super::SetupInputComponent();
    actionInput->bindToInputComponent(InputComponent);

    // Doc B17 5.5: the four UI keys. The action assets come from DA_UIConfig.
    UEnhancedInputComponent* enhanced = Cast<UEnhancedInputComponent>(InputComponent);
    ULocalPlayer* localPlayer = GetLocalPlayer();
    ULocalUIManager* manager = localPlayer != nullptr ? localPlayer->GetSubsystem<ULocalUIManager>() : nullptr;
    const UDA_UIConfig* config = GetDefault<UAwakenUISettings>()->config.LoadSynchronous();
    if(enhanced == nullptr || manager == nullptr || config == nullptr){
        return;
    }
    UInputAction* pause = config->pauseAction.LoadSynchronous();
    if(pause != nullptr){
        enhanced->BindAction(pause, ETriggerEvent::Started, manager, &ULocalUIManager::pauseKeyPressed);
    }
    UInputAction* bag = config->openBagAction.LoadSynchronous();
    if(bag != nullptr){
        enhanced->BindAction(bag, ETriggerEvent::Started, manager, &ULocalUIManager::bagKeyPressed);
    }
    UInputAction* map = config->openMapAction.LoadSynchronous();
    if(map != nullptr){
        enhanced->BindAction(map, ETriggerEvent::Started, manager, &ULocalUIManager::mapKeyPressed);
    }
    UInputAction* blueprints = config->openBlueprintsAction.LoadSynchronous();
    if(blueprints != nullptr){
        enhanced->BindAction(blueprints, ETriggerEvent::Started, manager, &ULocalUIManager::blueprintsKeyPressed);
    }
    UInputAction* chat = config->chatAction.LoadSynchronous();
    if(chat != nullptr){
        enhanced->BindAction(chat, ETriggerEvent::Started, manager, &ULocalUIManager::chatKeyPressed);
    }
}

FS_CameraComfortSettings AAwakenPlayerController::readComfortSettings() const{
    FS_CameraComfortSettings comfort;   // the defaults of the struct: field of view 90, every scale 1
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    // A field of view below 1 means the settings store has no ranges yet (DA_SettingsConfig not set): keep the defaults.
    if(settings != nullptr && settings->getValue(E_SettingsValue::FieldOfView) >= 1.0f){
        comfort.fieldOfView = settings->getValue(E_SettingsValue::FieldOfView);
        comfort.shakeScale = settings->getValue(E_SettingsValue::CameraShakeScale);
        comfort.headBobScale = settings->getValue(E_SettingsValue::HeadBobScale);
        comfort.screenEffectIntensity = settings->getValue(E_SettingsValue::ScreenEffectIntensity);
    }
    return comfort;
}

void AAwakenPlayerController::applyInteractionSettings(){
    if(!IsLocalController()){
        return;
    }
    const APawn* controlledPawn = GetPawn();
    UInteractionComponent* interaction = controlledPawn != nullptr ? controlledPawn->FindComponentByClass<UInteractionComponent>() : nullptr;
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(interaction != nullptr && settings != nullptr){
        interaction->setPressOnceMode(settings->getValue(E_SettingsValue::PressOnceInsteadOfHold) > 0.5f);
    }
}

void AAwakenPlayerController::refreshSettings(){
    applyComfortSettings();
    applyInteractionSettings();
}

void AAwakenPlayerController::applyComfortSettings(){
    if(screenEffects == nullptr || !IsLocalController()){
        return;
    }
    screenEffects->setComfortSettings(readComfortSettings());
}

void AAwakenPlayerController::AcknowledgePossession(APawn* possessedPawn){
    Super::AcknowledgePossession(possessedPawn);
    // The new Character has a fresh camera component after a respawn, so the settings are applied again, not only once.
    applyComfortSettings();
    applyInteractionSettings();

    // Doc B17 9.1: the UI follows the new pawn's incapacitated state.
    ULocalPlayer* localPlayer = GetLocalPlayer();
    ULocalUIManager* manager = localPlayer != nullptr ? localPlayer->GetSubsystem<ULocalUIManager>() : nullptr;
    if(manager != nullptr){
        manager->onPawnChanged(possessedPawn);
    }
}

void AAwakenPlayerController::UpdateRotation(float deltaTime){
    Super::UpdateRotation(deltaTime);
    APawn* controlledPawn = GetPawn();
    if(controlledPawn == nullptr){
        return;
    }
    if(!lookCamera.IsValid() || lookCamera->GetOwner() != controlledPawn){
        lookCamera = controlledPawn->FindComponentByClass<UFirstPersonCameraComponent>();
    }
    if(!lookCamera.IsValid()){
        return;
    }
    // Yaw only. Pitch stays free (rope ride and climb, Camera guide step 8). clampYaw returns the yaw unchanged when no limit is active.
    FRotator rotation = GetControlRotation();
    const float clampedYaw = lookCamera->clampYaw(rotation.Yaw);
    if(!FMath::IsNearlyEqual(clampedYaw, rotation.Yaw)){
        rotation.Yaw = clampedYaw;
        SetControlRotation(rotation);
    }
}

void AAwakenPlayerController::stampInputOnHost(){
    if(const UWorld* world = GetWorld()){
        lastInputHostTime = world->GetTimeSeconds();
    }
}

void AAwakenPlayerController::noteInputActivity(){
    const UWorld* world = GetWorld();
    if(world == nullptr || !IsLocalController()){
        return;
    }
    if(HasAuthority()){
        stampInputOnHost();   // the host's own player needs no call
        return;
    }
    const double now = world->GetTimeSeconds();
    if(now - lastHeartbeatSentTime < heartbeatIntervalSeconds){
        return;
    }
    lastHeartbeatSentTime = now;
    serverInputHeartbeat();
}

void AAwakenPlayerController::serverInputHeartbeat_Implementation(){
    stampInputOnHost();
}

double AAwakenPlayerController::getSecondsSinceLastInput() const{
    const UWorld* world = GetWorld();
    return world != nullptr ? FMath::Max(0.0, world->GetTimeSeconds() - lastInputHostTime) : 0.0;
}

void AAwakenPlayerController::addInputMappings(){
    UEnhancedInputLocalPlayerSubsystem* inputSubsystem =
        ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if(inputSubsystem == nullptr){
        return;
    }
    for(int32 index = 0; index < defaultMappings.Num(); index++){
        inputSubsystem->AddMappingContext(defaultMappings[index], 0);
    }
}

void AAwakenPlayerController::serverRunDevCommand_Implementation(const FString& commandName, const TArray<FString>& arguments){
#if !UE_BUILD_SHIPPING
    FAwakenDevCommands::receiveFromClient(this, commandName, arguments);
#endif
}

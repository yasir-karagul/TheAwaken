// Private/GameFrameworkClassTable/AwakenCharacter.cpp
#include "GameFrameworkClassTable/AwakenCharacter.h"
#include "GameFrameworkClassTable/AwakenMovementComponent.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "CombatFramework/CombatComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CraftingFramework/UCraftingComponent.h"
#include "BuildingFramework/BPC_BuildComponent.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "CheckpointRespawnFramework/DownedComponent.h"
#include "WeatherFramework/ShelterComponent.h"
#include "ItemTransportFramework/TransportRiderComponent.h"
#include "ProcessingFramework/ProcessingRequestComponent.h"
#include "HarvestCorpseFramework/HarvestRequestComponent.h"
#include "AbilitySystemComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CameraFramework/CameraFramework.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"

AAwakenCharacter::AAwakenCharacter(const FObjectInitializer& objectInitializer)
    : Super(objectInitializer.SetDefaultSubobjectClass<UAwakenMovementComponent>(ACharacter::CharacterMovementComponentName)){
    heldItem = CreateDefaultSubobject<UHeldItemComponent>(TEXT("HeldItem"));
    combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));
    carry = CreateDefaultSubobject<UCarryComponent>(TEXT("Carry"));
    crafting = CreateDefaultSubobject<UCraftingComponent>(TEXT("Crafting"));
    buildTool = CreateDefaultSubobject<UBPC_BuildComponent>(TEXT("BuildTool"));
    interaction = CreateDefaultSubobject<UInteractionComponent>(TEXT("Interaction"));
    downed = CreateDefaultSubobject<UDownedComponent>(TEXT("Downed"));
    shelter = CreateDefaultSubobject<UShelterComponent>(TEXT("Shelter"));
    transportRider = CreateDefaultSubobject<UTransportRiderComponent>(TEXT("TransportRider"));
    processingRequests = CreateDefaultSubobject<UProcessingRequestComponent>(TEXT("ProcessingRequests"));
    harvestRequests = CreateDefaultSubobject<UHarvestRequestComponent>(TEXT("HarvestRequests"));
}

UAbilitySystemComponent* AAwakenCharacter::GetAbilitySystemComponent() const{
    const AAwakenPlayerState* awakenState = GetPlayerState<AAwakenPlayerState>();
    if(awakenState == nullptr){
        return nullptr;
    }
    return awakenState->GetAbilitySystemComponent();
}

void AAwakenCharacter::PossessedBy(AController* newController){
    Super::PossessedBy(newController);
    bindAbilitySystem();
}

void AAwakenCharacter::OnRep_PlayerState(){
    Super::OnRep_PlayerState();
    bindAbilitySystem();
}

void AAwakenCharacter::bindAbilitySystem(){
    AAwakenPlayerState* awakenState = GetPlayerState<AAwakenPlayerState>();
    if(awakenState == nullptr){
        return;
    }
    UAbilitySystemComponent* abilitySystem = awakenState->GetAbilitySystemComponent();
    if(HasAuthority()){
        // A3 step 5: end everything before the new pawn is bound. Only the Action.State.* and Action.Cooldown.* effects go;
        // effects and loose tags that other frameworks own (Player.State.Incapacitated, Doc B02) stay.
        abilitySystem->CancelAllAbilities();
        FGameplayTagContainer actionStateTags;
        actionStateTags.AddTag(T_Action_State);
        actionStateTags.AddTag(T_Action_Cooldown);
        abilitySystem->RemoveActiveEffectsWithGrantedTags(actionStateTags);
    }
    abilitySystem->InitAbilityActorInfo(awakenState, this);
    if(HasAuthority()){
        awakenState->grantLoadoutOnce();   // A3 step 4: once per PlayerState, not once per pawn
        // Doc B18 guide Step 9: server only. Runs again after every respawn, and bindAbilitySystem unbinds before it binds.
        interaction->bindAbilitySystem(abilitySystem);
    }
}

void AAwakenCharacter::SetupPlayerInputComponent(UInputComponent* playerInputComponent){
    Super::SetupPlayerInputComponent(playerInputComponent);
    // Doc B18 guide Step 4: Unreal calls this on the locally controlled pawn only. The Interaction component binds IA_Interact
    // and starts its focus timer. Camera look and movement binding belong to their own frameworks.
    interaction->bindInput(playerInputComponent);
    combat->bindInput(playerInputComponent);
    buildTool->bindInput(playerInputComponent);

    // TEMPORARY move and look (see the header). Triggered fires every frame while the key or mouse moves, which is what an axis needs.
    UEnhancedInputComponent* input = Cast<UEnhancedInputComponent>(playerInputComponent);
    if(input == nullptr){
        return;
    }
    if(tempMoveAction != nullptr){
        input->BindAction(tempMoveAction, ETriggerEvent::Triggered, this, &AAwakenCharacter::tempMove);
    }
    if(tempLookAction != nullptr){
        input->BindAction(tempLookAction, ETriggerEvent::Triggered, this, &AAwakenCharacter::tempLook);
    }
}

void AAwakenCharacter::tempMove(const FInputActionValue& value){
    // x = right, y = forward, relative to where the player looks (yaw only).
    const FVector2D axis = value.Get<FVector2D>();
    const FRotationMatrix yaw(FRotator(0.0f, GetControlRotation().Yaw, 0.0f));
    AddMovementInput(yaw.GetUnitAxis(EAxis::X), axis.Y);
    AddMovementInput(yaw.GetUnitAxis(EAxis::Y), axis.X);
}

void AAwakenCharacter::tempLook(const FInputActionValue& value){
    // Mouse up is positive Y; Unreal's positive pitch input looks down, so it is negated.
    const FVector2D axis = value.Get<FVector2D>();
    AddControllerYawInput(axis.X);
    AddControllerPitchInput(-axis.Y);
}

UFirstPersonCameraComponent* AAwakenCharacter::findCamera() const{
    return FindComponentByClass<UFirstPersonCameraComponent>();
}

void AAwakenCharacter::BeginPlay(){
    Super::BeginPlay();
    // Camera guide step 4 item 2: the rig sits on the head socket of the body mesh. Every machine does it, so no camera is left floating on a remote Character.
    UFirstPersonCameraComponent* camera = findCamera();
    if(camera != nullptr){
        camera->attachToHeadSocket(GetMesh());
    }
}

void AAwakenCharacter::NotifyControllerChanged(){
    Super::NotifyControllerChanged();
    UFirstPersonCameraComponent* camera = findCamera();
    if(camera == nullptr){
        if(IsLocallyControlled()){
            UE_LOG(LogAwakenCamera, Warning, TEXT("Local: no UFirstPersonCameraComponent on this Character Blueprint, so there is no first-person camera. Add BPC_FirstPersonCameraComponent."));
        }
        return;
    }
    if(IsLocallyControlled()){
        // Only the owner's machine. A remote Character, and the host's copy of a client's Character, never get here, so they register nothing and keep the whole head.
        camera->setLocalListening(true);
        camera->applyControllerSettings();
        camera->applyOwnerHeadHidingFromConfig(GetMesh());
    }else{
        // Controller released (or never local): stop listening and show the head again.
        camera->setLocalListening(false);
        camera->clearOwnerHeadHiding();
    }
}

void AAwakenCharacter::UnPossessed(){
    // Doc B18 guide Step 4 and 11: stop focus, send a lost key release, end any hold and free the locks.
    interaction->onUnpossessed();
    Super::UnPossessed();
}

// ---- Doc B02 CP5.4: a Downed character offers Interaction.Revive (forwards to `downed`) ----

FGameplayTag AAwakenCharacter::getInteractionTag_Implementation() const{
    return T_Interaction_Revive;
}

E_InteractionKind AAwakenCharacter::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;   // B11's hold-to-activate pattern (3.5)
}

bool AAwakenCharacter::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return downed != nullptr && downed->canBeRevivedBy(instigator, failReason);
}

FS_InteractionPrompt AAwakenCharacter::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Checkpoint.Prompt.Revive");   // a text key (R10 3.3)
    prompt.isHold = true;
    return prompt;
}

void AAwakenCharacter::interact_Implementation(AActor* instigator){
    // A Hold object completes through onActivationComplete (B18 3.2); nothing happens on the press itself.
}

E_InteractionLockPolicy AAwakenCharacter::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // CD14: a second reviver finds the player already up
}

bool AAwakenCharacter::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 AAwakenCharacter::getInteractionPriority_Implementation() const{
    return 10;   // a teammate on the ground wins over the object behind them
}

bool AAwakenCharacter::isInteractableBy_Implementation(AActor* instigator) const{
    return downed != nullptr && downed->isDowned() && instigator != this;   // a standing character is not an interactable
}

float AAwakenCharacter::getHoldDuration_Implementation(AActor* instigator) const{
    return downed != nullptr ? downed->getReviveHoldSeconds() : 0.0f;
}

bool AAwakenCharacter::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return downed != nullptr && downed->canBeRevivedBy(instigator, failReason);   // at the start and again at completion (B11)
}

void AAwakenCharacter::onActivationComplete_Implementation(AActor* instigator){
    if(downed != nullptr){
        downed->reviveFromDowned(instigator);
    }
}

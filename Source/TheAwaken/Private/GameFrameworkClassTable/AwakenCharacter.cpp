// Private/GameFrameworkClassTable/AwakenCharacter.cpp
#include "GameFrameworkClassTable/AwakenCharacter.h"
#include "GameFrameworkClassTable/RelevanceSubsystem.h"
#include "GameFrameworkClassTable/AwakenNetSettings.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/BreathComponent.h"
#include "CharacterAnimationFramework/CharacterAnimationLog.h"
#include "CharacterAnimationFramework/CharacterVisualsComponent.h"
#include "CharacterAnimationFramework/DA_CharacterMeshPool.h"
#include "CharacterAnimationFramework/DA_MovementTuning.h"
#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "Components/CapsuleComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Net/UnrealNetwork.h"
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
    // Doc R07 guide Step 3: the outfit, the visuals and the breath. Step 11: the movement component owns the body yaw (problem 35).
    outfitMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("OutfitMesh"));
    outfitMesh->SetupAttachment(GetMesh());
    // OPT-ANI-001 (R07 Step 16: set it explicitly, never rely on the default). A body off screen ticks only its montages, with update rate
    // optimization on; the leader-pose outfit ticks only when drawn. The local player's own body is set back to AlwaysTickPose on possession.
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
    GetMesh()->bEnableUpdateRateOptimizations = true;
    // D3: the player character's cull distance from data. 0 keeps the engine default until the value is chosen in testing.
    if(UAwakenNetSettings::get()->playerCharacterCullDistanceCm > 0.0f){
        SetNetCullDistanceSquared(FMath::Square(UAwakenNetSettings::get()->playerCharacterCullDistanceCm));
    }
    outfitMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    visuals = CreateDefaultSubobject<UCharacterVisualsComponent>(TEXT("Visuals"));
    visuals->setOutfitMesh(outfitMesh);
    breath = CreateDefaultSubobject<UBreathComponent>(TEXT("Breath"));
    bUseControllerRotationYaw = false;
}

UAwakenMovementComponent* AAwakenCharacter::getAwakenMovement() const{
    return Cast<UAwakenMovementComponent>(GetCharacterMovement());
}

void AAwakenCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AAwakenCharacter, deathPresentation);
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
    refreshCosmeticMesh();   // Doc R07 Step 4: the host, including every respawn
}

void AAwakenCharacter::OnRep_PlayerState(){
    Super::OnRep_PlayerState();
    bindAbilitySystem();
    refreshCosmeticMesh();   // Doc R07 Step 4: clients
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
    // Doc R07 guide Step 5 item 2: the movement component watches the speed and lock tags.
    if(UAwakenMovementComponent* movement = getAwakenMovement()){
        movement->bindAbilitySystem(abilitySystem);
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
    // Doc R07 guide Step 13: the host keeps the last hit and writes the death presentation.
    UMessageFanOutSubsystem* fanOut = UMessageFanOutSubsystem::get(this);
    if(HasAuthority() && fanOut != nullptr){
        // FIX-9: one router listener per channel; only this character's entries run for a hit on it.
        const FS_FanOutKey self = FS_FanOutKey::ofObject(this);
        damageAppliedHandle = fanOut->listen<FS_DamageEvent>(T_Combat_DamageApplied.GetTag(), self, this, &AAwakenCharacter::onCombatDamageApplied,
            [](const FS_DamageEvent& damage){ return FS_FanOutKey::ofObject(damage.victim); });
        deathHandle = fanOut->listen<FS_DeathMessage>(T_Combat_Death.GetTag(), self, this, &AAwakenCharacter::onCombatDeath,
            [](const FS_DeathMessage& death){ return FS_FanOutKey::ofObject(death.victim); });
    }
    // FIX-10 (D6): every machine registers every player body. Another player's pose slows with distance (never stops); the local body
    // runs at full rate (NotifyControllerChanged re-applies once the controller is known).
    if(URelevanceSubsystem* relevance = URelevanceSubsystem::get(this)){
        relevance->registerActor(this, E_RelevanceKind::Player);
    }
    CHARACTER_LOG(Verbose, this, "%s BeginPlay, movement %s", *GetName(), *GetNameSafe(GetCharacterMovement() != nullptr ? GetCharacterMovement()->GetClass() : nullptr));
}

void AAwakenCharacter::EndPlay(const EEndPlayReason::Type endPlayReason){
    damageAppliedHandle.Unregister();
    deathHandle.Unregister();
    if(URelevanceSubsystem* relevance = URelevanceSubsystem::get(this)){
        relevance->unregisterActor(this);
    }
    Super::EndPlay(endPlayReason);
}

// ---- Doc R07 guide Step 4: the cosmetic mesh ----

void AAwakenCharacter::refreshCosmeticMesh(){
    const AAwakenPlayerState* state = GetPlayerState<AAwakenPlayerState>();
    if(state == nullptr || appliedMeshIndex == state->cosmeticMeshIndex){
        return;
    }
    const UDA_CharacterMeshPool* pool = UCharacterAnimationSettings::get()->loadMeshPool();
    if(pool == nullptr || !pool->meshes.IsValidIndex(state->cosmeticMeshIndex)){
        return;
    }
    appliedMeshIndex = state->cosmeticMeshIndex;
    const TSoftObjectPtr<USkeletalMesh> soft = pool->meshes[state->cosmeticMeshIndex];
    auto onLoaded = [this, soft](){
        GetMesh()->SetSkeletalMesh(soft.Get());
        if(visuals != nullptr){
            visuals->onBodyMeshChanged();
        }
    };
    UAssetManager::GetStreamableManager().RequestAsyncLoad(soft.ToSoftObjectPath(), FStreamableDelegate::CreateWeakLambda(this, onLoaded));
}

// ---- Doc R07 guide Step 13: death presentation and the ragdoll ----

void AAwakenCharacter::onCombatDamageApplied(FGameplayTag channel, const FS_DamageEvent& damage){
    if(!HasAuthority() || damage.victim != this){
        return;
    }
    lastHitDirection = damage.hitDirection;   // zero when there was no attacker
    lastHitStrength = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(damage.amount), 0, 255));   // after mitigation
    lastHitBone = damage.hitBone;
}

void AAwakenCharacter::onCombatDeath(FGameplayTag channel, const FS_DeathMessage& death){
    if(!HasAuthority() || death.victim != this){
        return;
    }
    FS_DeathPresentation presentation;
    presentation.isDead = true;
    presentation.impulseDirection = lastHitDirection.GetSafeNormal();
    presentation.impulseStrength = lastHitStrength;
    presentation.hitBone = lastHitBone;
    deathPresentation = presentation;
    OnRep_deathPresentation();   // the host does not receive the repnotify
}

void AAwakenCharacter::OnRep_deathPresentation(){
    if(deathPresentation.isDead){
        startRagdoll();
    }
}

void AAwakenCharacter::startRagdoll(){
    if(isRagdolling){
        return;
    }
    isRagdolling = true;
    // Never delays death or respawn (3.11): visual only, each machine simulates its own copy of a player.
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if(UAwakenMovementComponent* movement = getAwakenMovement()){
        movement->DisableMovement();
    }
    USkeletalMeshComponent* body = GetMesh();
    if(body == nullptr || body->GetSkinnedAsset() == nullptr){
        CHARACTER_LOG(Log, this, "%s ragdoll started (no body mesh to simulate)", *GetName());
        return;
    }
    body->SetCollisionProfileName(TEXT("Ragdoll"));
    body->SetAllBodiesSimulatePhysics(true);
    body->SetSimulatePhysics(true);
    body->WakeAllRigidBodies();
    const UDA_MovementTuning* tuning = UCharacterAnimationSettings::get()->loadMovementTuning();
    const float impulseScale = tuning != nullptr ? tuning->deathImpulseScale : 0.0f;
    const FVector impulse = FVector(deathPresentation.impulseDirection) * deathPresentation.impulseStrength * impulseScale;
    if(!impulse.IsNearlyZero()){
        body->AddImpulse(impulse, deathPresentation.hitBone, true);
    }
    // FIX-15 (OPT-ANI-008, OPT-CLS-004): the animation graph stops under the simulating body, and the bodies are put to sleep after a while,
    // so a ragdoll that keeps twitching does not simulate for its whole linger time. Visual only, never delays death or respawn (R07 3.11).
    body->bPauseAnims = true;
    const float sleepAfter = tuning != nullptr ? tuning->ragdollSleepAfterSeconds : 0.0f;
    if(sleepAfter > 0.0f && GetWorld() != nullptr){
        FTimerHandle sleepTimer;
        GetWorld()->GetTimerManager().SetTimer(sleepTimer, FTimerDelegate::CreateWeakLambda(this, [this](){
            if(USkeletalMeshComponent* mesh = GetMesh()){
                mesh->PutAllRigidBodiesToSleep();
            }
        }), sleepAfter, false);
    }
    CHARACTER_LOG(Log, this, "%s ragdoll started", *GetName());
}


void AAwakenCharacter::NotifyControllerChanged(){
    Super::NotifyControllerChanged();
    // FIX-10: local control changed, so the pose row changes. OPT-ANI-001: the local player's own body always animates (AlwaysTickPose, full
    // rate); every other body follows its relevance row. Before the camera check, which may return.
    if(URelevanceSubsystem* relevance = URelevanceSubsystem::get(this)){
        relevance->reapply(this);
    }else if(GetMesh() != nullptr && IsLocallyControlled()){
        URelevanceSubsystem::applyFullRatePose(GetMesh());
    }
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

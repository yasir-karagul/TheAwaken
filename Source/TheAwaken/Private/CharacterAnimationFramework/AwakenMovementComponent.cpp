#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/AwakenRideMovement.h"
#include "CharacterAnimationFramework/CharacterAnimationLog.h"
#include "CharacterAnimationFramework/CharacterAnimationMath.h"
#include "CharacterAnimationFramework/DA_ClimbKind.h"
#include "CharacterAnimationFramework/DA_MovementTuning.h"
#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CharacterAnimationFramework/02Tags/T_CharacterAnimationFramework.h"
#include "CharacterAnimationFramework/03Interfaces/BPI_Climbable.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/CombatServices.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/AwakenWaterBody.h"
#include "CosmeticEventsEnvironmentPresentationFramework/WaterRegistrySubsystem.h"
#include "WeatherFramework/WeatherSubsystem.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "StatsFramework/02Tags/T_StatsFramework.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace AwakenMovementLocal{
    const FName swimVolumeTag = TEXT("SwimVolume");

    double serverNow(const UWorld* world){
        if(world == nullptr){
            return 0.0;
        }
        const AGameStateBase* gameState = world->GetGameState();
        return gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : world->GetTimeSeconds();
    }

    // The route frame: X = where the climber faces (flattened), Z = up.
    FVector toRouteFrame(const FS_ClimbRoute& route, const FVector& localOffset){
        FVector forward = route.facing;
        forward.Z = 0.0f;
        forward = forward.GetSafeNormal();
        if(forward.IsNearlyZero()){
            forward = FVector::ForwardVector;
        }
        const FVector right = FVector::CrossProduct(FVector::UpVector, forward);
        return forward * localOffset.X + right * localOffset.Y + FVector::UpVector * localOffset.Z;
    }

    bool isLoudState(E_LocomotionState state){
        return state == E_LocomotionState::Climb || state == E_LocomotionState::Swim || state == E_LocomotionState::Dive || state == E_LocomotionState::Squeeze || state == E_LocomotionState::Dodge || state == E_LocomotionState::RopeRide;
    }
}

// ================================================================ network move data (Step 6)

void FAwakenNetworkMoveData::ClientFillNetworkMoveData(const FSavedMove_Character& clientMove, ENetworkMoveType moveType){
    FCharacterNetworkMoveData::ClientFillNetworkMoveData(clientMove, moveType);
    const FAwakenSavedMove& awakenMove = static_cast<const FAwakenSavedMove&>(clientMove);
    climbRequest = awakenMove.climbRequest;
    climbTarget = awakenMove.climbTarget;
}

bool FAwakenNetworkMoveData::Serialize(UCharacterMovementComponent& movement, FArchive& archive, UPackageMap* packageMap, ENetworkMoveType moveType){
    const bool isBaseOk = FCharacterNetworkMoveData::Serialize(movement, archive, packageMap, moveType);
    uint8 request = static_cast<uint8>(climbRequest);
    archive.SerializeBits(&request, 2);
    climbRequest = static_cast<E_ClimbRequest>(FMath::Min<uint8>(request, static_cast<uint8>(E_ClimbRequest::Release)));
    if(climbRequest == E_ClimbRequest::Begin){
        // An object reference, so the host finds the piece without a search.
        UObject* target = climbTarget.Get();
        if(packageMap != nullptr){
            packageMap->SerializeObject(archive, AActor::StaticClass(), target);
        }
        if(archive.IsLoading()){
            climbTarget = Cast<AActor>(target);
        }
    }else if(archive.IsLoading()){
        climbTarget = nullptr;
    }
    return isBaseOk && !archive.IsError();
}

FAwakenNetworkMoveDataContainer::FAwakenNetworkMoveDataContainer(){
    NewMoveData = &moves[0];
    PendingMoveData = &moves[1];
    OldMoveData = &moves[2];
}

void FAwakenSavedMove::Clear(){
    FSavedMove_Character::Clear();
    climbRequest = E_ClimbRequest::None;
    climbTarget = nullptr;
    savedSprint = false;
    savedSqueezing = false;
}

void FAwakenSavedMove::SetMoveFor(ACharacter* character, float deltaTime, const FVector& newAccel, FNetworkPredictionData_Client_Character& clientData){
    FSavedMove_Character::SetMoveFor(character, deltaTime, newAccel, clientData);
    if(const UAwakenMovementComponent* movement = character != nullptr ? Cast<UAwakenMovementComponent>(character->GetCharacterMovement()) : nullptr){
        climbRequest = movement->pendingClimbRequest;
        climbTarget = movement->pendingClimbTarget;
        savedSprint = movement->hasTag(T_Action_Sprint);   // the owner's own tag, which is current on the owner
        savedSqueezing = movement->squeezing;              // SetMoveFor runs before the move, so this is the state it starts from
    }
}

void FAwakenSavedMove::PrepMoveFor(ACharacter* character){
    FSavedMove_Character::PrepMoveFor(character);
    if(UAwakenMovementComponent* movement = character != nullptr ? Cast<UAwakenMovementComponent>(character->GetCharacterMovement()) : nullptr){
        movement->pendingClimbRequest = climbRequest;
        movement->pendingClimbTarget = climbTarget;
        movement->applySqueezeHeight(savedSqueezing);   // a replay starts from the squeeze the live move started from
    }
}

bool FAwakenSavedMove::CanCombineWith(const FSavedMovePtr& newMove, ACharacter* character, float maxDelta) const{
    const FAwakenSavedMove* other = static_cast<const FAwakenSavedMove*>(newMove.Get());
    if(climbRequest != E_ClimbRequest::None || (other != nullptr && other->climbRequest != E_ClimbRequest::None)){
        return false;
    }
    if(other != nullptr && (savedSprint != other->savedSprint || savedSqueezing != other->savedSqueezing)){
        return false;
    }
    return FSavedMove_Character::CanCombineWith(newMove, character, maxDelta);
}

uint8 FAwakenSavedMove::GetCompressedFlags() const{
    uint8 flags = FSavedMove_Character::GetCompressedFlags();
    if(savedSprint){
        flags |= FLAG_Custom_0;   // Step 6 fallback: the host reads the owner's sprint in the same move
    }
    return flags;
}

FAwakenPredictionData::FAwakenPredictionData(const UCharacterMovementComponent& movement)
    : FNetworkPredictionData_Client_Character(movement){
}

FSavedMovePtr FAwakenPredictionData::AllocateNewMove(){
    return FSavedMovePtr(new FAwakenSavedMove());
}

// ================================================================ lifecycle

UAwakenMovementComponent::UAwakenMovementComponent(){
    SetIsReplicatedByDefault(true);
    NavAgentProps.bCanCrouch = true;   // the engine refuses Crouch() without it (problem 35)
    bOrientRotationToMovement = false; // the body yaw is ours (Step 11)
    SetNetworkMoveDataContainer(moveDataContainer);
}

void UAwakenMovementComponent::BeginPlay(){
    Super::BeginPlay();
    tuning = const_cast<UDA_MovementTuning*>(UCharacterAnimationSettings::get()->loadMovementTuning());
    if(tuning == nullptr && CharacterOwner != nullptr){
        CHARACTER_LOG(Warning, CharacterOwner, "no DA_MovementTuning in Project Settings > Awaken Character Animation: engine speeds are used");
    }
    if(CharacterOwner != nullptr){
        carry = CharacterOwner->FindComponentByClass<UCarryComponent>();
        combat = CharacterOwner->FindComponentByClass<UCombatComponent>();
        defaultCrouchedHalfHeight = GetCrouchedHalfHeight();
        if(UCapsuleComponent* capsule = CharacterOwner->GetCapsuleComponent()){
            capsule->OnComponentBeginOverlap.AddUniqueDynamic(this, &UAwakenMovementComponent::onCapsuleBeginOverlap);
            capsule->OnComponentEndOverlap.AddUniqueDynamic(this, &UAwakenMovementComponent::onCapsuleEndOverlap);
        }
    }
    waterRegistry = UWaterRegistrySubsystem::get(this);
    ensureListeners();
    UAwakenRideMovement::ensureRegistered(this);   // R07's RopeRide replaces B09's TEMPORARY mover (one registration)
    speedCacheDirty = true;
}

void UAwakenMovementComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(isClimbing() && CharacterOwner != nullptr && CharacterOwner->HasAuthority()){
        if(AActor* target = climbTarget.Get()){
            IBPI_Climbable::Execute_clearOccupant(target);
        }
    }
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(noiseTimer);
    }
    damageHandle.Unregister();
    depletedHandle.Unregister();
    collapsedHandle.Unregister();
    destroyedHandle.Unregister();
    // The mirror tag goes with the pawn (Step 5 item 6); the ability system on the PlayerState outlives it.
    syncMirrorTag(locomotionState, E_LocomotionState::Idle);
    if(UAbilitySystemComponent* ability = abilitySystem.Get()){
        if(CharacterOwner != nullptr && CharacterOwner->HasAuthority()){
            ability->SetLooseGameplayTagCount(mirrorTagFor(E_LocomotionState::Idle), 0, EGameplayTagReplicationState::TagOnly);
        }
    }
    unbindAbilitySystem();
    Super::EndPlay(endPlayReason);
}

void UAwakenMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, locomotionState, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, climbKind, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, climbAlphaByte, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, isStrugglingInCurrent, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, lookYawOffsetByte, COND_SkipOwner);
}

FNetworkPredictionData_Client* UAwakenMovementComponent::GetPredictionData_Client() const{
    if(ClientPredictionData == nullptr){
        UAwakenMovementComponent* mutableThis = const_cast<UAwakenMovementComponent*>(this);
        mutableThis->ClientPredictionData = new FAwakenPredictionData(*this);
    }
    return ClientPredictionData;
}

const UDA_MovementTuning* UAwakenMovementComponent::getTuning() const{
    return tuning;
}

void UAwakenMovementComponent::setTuningForTest(UDA_MovementTuning* newTuning){
    tuning = newTuning;
    speedCacheDirty = true;
}

// ================================================================ ability system, tags, speed (Step 5)

void UAwakenMovementComponent::bindAbilitySystem(UAbilitySystemComponent* newAbilitySystem){
    if(newAbilitySystem == abilitySystem.Get()){
        return;
    }
    unbindAbilitySystem();
    abilitySystem = newAbilitySystem;
    if(newAbilitySystem == nullptr){
        return;
    }
    TArray<FGameplayTag> watched = {T_Action_Sprint.GetTag(), T_Action_Crouch.GetTag(), T_Action_Dodge.GetTag(), T_Action_WeaponCharge.GetTag(),
        T_Carry_State_Active.GetTag(), T_Stats_State_LowHealth.GetTag(), T_Dialogue_State_Active.GetTag(), T_Player_State_Incapacitated.GetTag()};
    if(tuning != nullptr){
        for(const FS_SpeedRule& rule : tuning->speedRules){
            if(rule.tag.IsValid()){
                watched.AddUnique(rule.tag);
            }
        }
    }
    for(const FGameplayTag& tag : watched){
        tagEventHandles.Add(tag, newAbilitySystem->RegisterGameplayTagEvent(tag, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &UAwakenMovementComponent::onWatchedTagChanged));
    }
    bWantsToCrouch = newAbilitySystem->HasMatchingGameplayTag(T_Action_Crouch);
    speedCacheDirty = true;
    // The state that is already set gets its mirror tag on the host (a new pawn on an existing PlayerState).
    syncMirrorTag(locomotionState, locomotionState);
}

void UAwakenMovementComponent::unbindAbilitySystem(){
    if(UAbilitySystemComponent* ability = abilitySystem.Get()){
        for(const TPair<FGameplayTag, FDelegateHandle>& pair : tagEventHandles){
            ability->RegisterGameplayTagEvent(pair.Key, EGameplayTagEventType::NewOrRemoved).Remove(pair.Value);
        }
    }
    tagEventHandles.Reset();
    abilitySystem.Reset();
}

void UAwakenMovementComponent::onWatchedTagChanged(const FGameplayTag tag, int32 newCount){
    speedCacheDirty = true;
    if(tag == T_Action_Crouch && !squeezing){
        bWantsToCrouch = newCount > 0;   // the engine resizes the capsule, never the ability (Step 5 item 4); a squeeze holds its own crouch
    }
    if(tag == T_Player_State_Incapacitated && newCount > 0 && CharacterOwner != nullptr && CharacterOwner->HasAuthority()){
        endClimb(E_ClimbEndReason::HealthZero);   // Downed, Restrained: the climb ends first, then B02 runs (S4-F10)
    }
}

bool UAwakenMovementComponent::hasTag(const FGameplayTag& tag) const{
    const UAbilitySystemComponent* ability = abilitySystem.Get();
    return ability != nullptr && tag.IsValid() && ability->HasMatchingGameplayTag(tag);
}

bool UAwakenMovementComponent::isSprintActive() const{
    if(CharacterOwner != nullptr && CharacterOwner->HasAuthority() && CharacterOwner->GetRemoteRole() == ROLE_AutonomousProxy){
        // The host, for a remote player: the owner's flag, but only while the host's own tag is there, or briefly after the flag rose
        // (the tag comes a round trip late). A flag without the ability (no stamina, blocked) is refused once the grace is over.
        if(!moveSprintFlag){
            return false;
        }
        if(hasTag(T_Action_Sprint)){
            return true;
        }
        const UWorld* world = GetWorld();
        const float grace = tuning != nullptr ? tuning->sprintFlagGraceSeconds : 0.0f;
        return world != nullptr && world->GetTimeSeconds() - sprintFlagRoseAt <= grace;
    }
    if(isReplayingMoves){
        return moveSprintFlag;   // the owner's replay runs the sprint the live move ran
    }
    return hasTag(T_Action_Sprint);
}

void UAwakenMovementComponent::UpdateFromCompressedFlags(uint8 flags){
    Super::UpdateFromCompressedFlags(flags);
    // Runs on the host for every move of a remote owner, and on the owner for every replayed move.
    const bool isFlagSet = (flags & FSavedMove_Character::FLAG_Custom_0) != 0;
    if(isFlagSet && !moveSprintFlag){
        const UWorld* world = GetWorld();
        sprintFlagRoseAt = world != nullptr ? world->GetTimeSeconds() : 0.0;
    }
    moveSprintFlag = isFlagSet;
}

bool UAwakenMovementComponent::ClientUpdatePositionAfterServerUpdate(){
    isReplayingMoves = true;
    const bool result = Super::ClientUpdatePositionAfterServerUpdate();
    isReplayingMoves = false;
    // The replay changed no state message; the state is settled once, from where the replay left the owner.
    if(CharacterOwner != nullptr && CharacterOwner->GetLocalRole() == ROLE_AutonomousProxy){
        setLocomotionState(computeLocomotionState());
    }
    return result;
}

bool UAwakenMovementComponent::isInputLocked() const{
    // Index A87 (dialogue) and Doc B02 3.5 (Downed cannot move at all).
    return hasTag(T_Dialogue_State_Active) || hasTag(T_Player_State_Incapacitated);
}

float UAwakenMovementComponent::getSpeedMultiplier() const{
    if(!speedCacheDirty){
        return cachedSpeedMultiplier;
    }
    const float carryMultiplier = carry != nullptr ? carry->getSpeedMultiplier() : 1.0f;   // Doc B07: 1 when nothing is carried
    FGameplayTagContainer owned;
    if(const UAbilitySystemComponent* ability = abilitySystem.Get()){
        ability->GetOwnedGameplayTags(owned);
    }
    const TArray<FS_SpeedRule> noRules;
    cachedSpeedMultiplier = FCharacterAnimationMath::speedMultiplier(carryMultiplier, tuning != nullptr ? tuning->speedRules : noRules, owned,
        isStrugglingInCurrent, tuning != nullptr ? tuning->strongCurrentSpeedFactor : 1.0f);
    speedCacheDirty = false;
    return cachedSpeedMultiplier;
}

float UAwakenMovementComponent::GetMaxSpeed() const{
    if(isInputLocked()){
        return 0.0f;
    }
    float base = Super::GetMaxSpeed();
    if(MovementMode == MOVE_Walking && tuning != nullptr){
        if(squeezing){
            base = tuning->squeezeSpeed;
        }else if(isSprintActive()){
            base = tuning->sprintSpeed;
        }else if(IsCrouching()){
            base = tuning->crouchSpeed;
        }else{
            base = tuning->walkSpeed;
        }
    }
    return base * getSpeedMultiplier();
}

float UAwakenMovementComponent::GetMaxAcceleration() const{
    return isInputLocked() ? 0.0f : Super::GetMaxAcceleration();
}

bool UAwakenMovementComponent::CanAttemptJump() const{
    // No jump while locked; on a climb or a ride the jump key lets go instead (handled in the move).
    if(isInputLocked() || isClimbing() || isRopeRiding() || isSqueezing()){
        return false;
    }
    return Super::CanAttemptJump();
}

// ================================================================ the locomotion state (Step 5)

E_LocomotionState UAwakenMovementComponent::getLocomotionState() const{
    return locomotionState;
}

E_LocomotionState UAwakenMovementComponent::stateOfCustomMode(E_CustomMoveMode mode){
    switch(mode){
        case E_CustomMoveMode::Climb:
            return E_LocomotionState::Climb;
        case E_CustomMoveMode::Squeeze:
            return E_LocomotionState::Squeeze;
        case E_CustomMoveMode::RopeRide:
            return E_LocomotionState::RopeRide;
        case E_CustomMoveMode::Dodge:
            return E_LocomotionState::Dodge;
        default:
            return E_LocomotionState::Idle;
    }
}

FGameplayTag UAwakenMovementComponent::mirrorTagFor(E_LocomotionState state){
    switch(state){
        case E_LocomotionState::Walk:
            return T_Locomotion_State_Walk;
        case E_LocomotionState::Sprint:
            return T_Locomotion_State_Sprint;
        case E_LocomotionState::Crouch:
            return T_Locomotion_State_Crouch;
        case E_LocomotionState::Jump:
            return T_Locomotion_State_Jump;
        case E_LocomotionState::Dodge:
            return T_Locomotion_State_Dodge;
        case E_LocomotionState::Climb:
            return T_Locomotion_State_Climb;
        case E_LocomotionState::Swim:
            return T_Locomotion_State_Swim;
        case E_LocomotionState::Dive:
            return T_Locomotion_State_Dive;
        case E_LocomotionState::Squeeze:
            return T_Locomotion_State_Squeeze;
        case E_LocomotionState::RopeRide:
            return T_Locomotion_State_RopeRide;
        default:
            return T_Locomotion_State_Idle;
    }
}

E_LocomotionState UAwakenMovementComponent::computeLocomotionState() const{
    if(MovementMode == MOVE_Swimming){
        return isDiving ? E_LocomotionState::Dive : E_LocomotionState::Swim;
    }
    if(MovementMode == MOVE_Falling){
        return E_LocomotionState::Jump;
    }
    if(MovementMode == MOVE_Custom){
        return stateOfCustomMode(static_cast<E_CustomMoveMode>(CustomMovementMode));
    }
    if(squeezing){
        return E_LocomotionState::Squeeze;   // Walking on the squeezed crouch capsule
    }
    if(IsCrouching()){
        return E_LocomotionState::Crouch;
    }
    const float threshold = tuning != nullptr ? tuning->movingSpeedThreshold : 10.0f;
    const bool isMoving = Velocity.Size2D() > threshold;
    if(isSprintActive() && isMoving){
        return E_LocomotionState::Sprint;
    }
    return isMoving ? E_LocomotionState::Walk : E_LocomotionState::Idle;
}

void UAwakenMovementComponent::setLocomotionState(E_LocomotionState newState){
    if(newState == locomotionState){
        return;
    }
    const E_LocomotionState oldState = locomotionState;
    locomotionState = newState;
    onLocomotionStateApplied(oldState, newState);
}

void UAwakenMovementComponent::OnRep_locomotionState(E_LocomotionState oldState){
    onLocomotionStateApplied(oldState, locomotionState);
}

void UAwakenMovementComponent::onLocomotionStateApplied(E_LocomotionState oldState, E_LocomotionState newState){
    if(oldState == newState){
        return;
    }
    syncMirrorTag(oldState, newState);   // host only
    onStateChanged.Broadcast(oldState, newState);
    if(AwakenMovementLocal::isLoudState(oldState) || AwakenMovementLocal::isLoudState(newState)){
        CHARACTER_LOG(Log, CharacterOwner, "%s locomotion %s -> %s", *GetNameSafe(CharacterOwner), *UEnum::GetValueAsString(oldState), *UEnum::GetValueAsString(newState));
    }else{
        CHARACTER_LOG(Verbose, CharacterOwner, "%s locomotion %s -> %s", *GetNameSafe(CharacterOwner), *UEnum::GetValueAsString(oldState), *UEnum::GetValueAsString(newState));
    }
    UWorld* world = GetWorld();
    if(world != nullptr && UGameplayMessageSubsystem::HasInstance(world)){
        FS_LocomotionStateChanged payload;
        payload.character = CharacterOwner;
        payload.oldState = oldState;
        payload.newState = newState;
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Locomotion_StateChanged, payload);
    }
    if(CharacterOwner != nullptr && CharacterOwner->HasAuthority()){
        restartNoiseTimer();
    }
}

void UAwakenMovementComponent::syncMirrorTag(E_LocomotionState oldState, E_LocomotionState newState){
    UAbilitySystemComponent* ability = abilitySystem.Get();
    if(ability == nullptr || CharacterOwner == nullptr || !CharacterOwner->HasAuthority()){
        return;
    }
    // 5.8 has no AddReplicatedLooseGameplayTag. One call counts on the host and replicates the tag. A count cannot stack (problem 30).
    ability->SetLooseGameplayTagCount(mirrorTagFor(oldState), 0, EGameplayTagReplicationState::TagOnly);
    ability->SetLooseGameplayTagCount(mirrorTagFor(newState), 1, EGameplayTagReplicationState::TagOnly);
}

// ================================================================ the move (Step 6)

void UAwakenMovementComponent::MoveAutonomous(float clientTimeStamp, float deltaTime, uint8 compressedFlags, const FVector& newAccel){
    // The host reads the request that rode in this move (Step 6 item 1).
    if(const FAwakenNetworkMoveData* data = static_cast<const FAwakenNetworkMoveData*>(GetCurrentNetworkMoveData())){
        pendingClimbRequest = data->climbRequest;
        pendingClimbTarget = data->climbTarget;
    }
    Super::MoveAutonomous(clientTimeStamp, deltaTime, compressedFlags, newAccel);
}

void UAwakenMovementComponent::UpdateCharacterStateBeforeMovement(float deltaSeconds){
    if(CharacterOwner != nullptr && CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy){
        const bool isLockedNow = isInputLocked();
        if(isLockedNow && !wasInputLocked){
            Velocity = FVector::ZeroVector;   // once, when the lock begins
        }
        wasInputLocked = isLockedNow;
        consumeClimbRequest();
        // The jump key lets go of a climb (Jumped, predicted: the jump flag rides in the move) or a rope ride (B09 ends it on the host).
        if(CharacterOwner->bPressedJump){
            if(isClimbing()){
                endClimb(E_ClimbEndReason::Jumped);
            }else if(isRopeRiding() && CharacterOwner->HasAuthority()){
                if(UTransportSubsystem* transport = UTransportSubsystem::get(this)){
                    transport->releaseRide(CharacterOwner);
                }
            }
        }
        updateWaterState();
        updateSqueezeState();
    }
    Super::UpdateCharacterStateBeforeMovement(deltaSeconds);
}

void UAwakenMovementComponent::OnMovementUpdated(float deltaSeconds, const FVector& oldLocation, const FVector& oldVelocity){
    Super::OnMovementUpdated(deltaSeconds, oldLocation, oldVelocity);
    if(MovementMode == MOVE_Falling){
        fallApexZ = FMath::Max(fallApexZ, UpdatedComponent->GetComponentLocation().Z);
        lastFallVelocityZ = Velocity.Z;
    }
    if(CharacterOwner != nullptr && CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy && !isReplayingMoves){
        setLocomotionState(computeLocomotionState());   // the owner and the host; a proxy takes the replicated value; a replay settles once after
    }
}

void UAwakenMovementComponent::OnMovementModeChanged(EMovementMode previousMovementMode, uint8 previousCustomMode){
    Super::OnMovementModeChanged(previousMovementMode, previousCustomMode);
    speedCacheDirty = true;
    if(MovementMode == MOVE_Falling && UpdatedComponent != nullptr){
        fallApexZ = UpdatedComponent->GetComponentLocation().Z;
        lastFallVelocityZ = 0.0f;
    }
    const bool wasClimbing = previousMovementMode == MOVE_Custom && previousCustomMode == static_cast<uint8>(E_CustomMoveMode::Climb);
    if(wasClimbing && !isClimbing()){
        // Owner cleanup (Step 6 item 11): a correction took the owner out of Climb.
        climbTarget = nullptr;
        climbKind = FGameplayTag();
        if(CharacterOwner != nullptr && CharacterOwner->IsLocallyControlled()){
            if(UFirstPersonCameraComponent* camera = CharacterOwner->FindComponentByClass<UFirstPersonCameraComponent>()){
                camera->clearLookLimit();
            }
        }
    }
}

void UAwakenMovementComponent::PhysCustom(float deltaTime, int32 iterations){
    if(CharacterOwner == nullptr || CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy){
        return;   // a proxy shows what the host replicates and never runs a custom mode itself (Step 6 item 8)
    }
    switch(static_cast<E_CustomMoveMode>(CustomMovementMode)){
        case E_CustomMoveMode::Climb:
            physClimb(deltaTime);
            break;
        case E_CustomMoveMode::Dodge:
            physDodge(deltaTime);
            break;
        case E_CustomMoveMode::RopeRide:
            physRopeRide(deltaTime);
            break;
        default:
            break;
    }
}

// ================================================================ climbing (Step 9)

bool UAwakenMovementComponent::isClimbing() const{
    return MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(E_CustomMoveMode::Climb);
}

FGameplayTag UAwakenMovementComponent::canBeginClimb(AActor* target) const{
    if(target == nullptr || !target->Implements<UBPI_Climbable>() || CharacterOwner == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    if(hasTag(T_Player_State_Incapacitated) || hasTag(T_Dialogue_State_Active)){
        return T_Interaction_FailReason_NotAllowedInState;   // 1, 2
    }
    if(isClimbing() || isRopeRiding()){
        return T_Interaction_FailReason_NotAllowedInState;   // 3
    }
    if((carry != nullptr && carry->isCarryActive()) || hasTag(T_Carry_State_Active)){
        return T_Interaction_FailReason_HandsFull;           // 4
    }
    const FS_ClimbRoute route = IBPI_Climbable::Execute_getClimbRoute(target);
    if(!route.isValid() || UCharacterAnimationSettings::findClimbKind(route.climbKind) == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    if(route.requiresUnlock){
        const UProgressionComponent* progression = UProgressionComponent::findProgression(this);
        if(progression == nullptr || !progression->isUnlocked(T_Progression_Ability_Climbing)){
            return T_Interaction_FailReason_NotAllowedInState;   // 5
        }
    }
    // A replay re-runs the move that began this climb, and by then the piece's replicated occupant may already be this character.
    if(!isReplayingMoves && IBPI_Climbable::Execute_isOccupied(target)){
        return T_Interaction_FailReason_InUse;                // 6: someone is already on it
    }
    // The request rides in the move, past B18's range check, so the reach is checked here too (distance from the capsule to the route).
    if(tuning != nullptr && tuning->climbReachDistance > 0.0f
        && FMath::PointDistToSegment(UpdatedComponent->GetComponentLocation(), route.bottomPoint, route.topPoint) > tuning->climbReachDistance){
        return T_Interaction_FailReason_OutOfRange;
    }
    return FGameplayTag();
}

void UAwakenMovementComponent::handleClimbPress(AActor* climbable, AActor* instigator){
    const ACharacter* character = Cast<ACharacter>(instigator);
    UAwakenMovementComponent* climber = character != nullptr ? Cast<UAwakenMovementComponent>(character->GetCharacterMovement()) : nullptr;
    if(climber == nullptr || climbable == nullptr){
        return;
    }
    if(character->IsLocallyControlled()){
        climber->requestBeginClimb(climbable);       // the host's own pawn: its next move carries the request
    }else if(Cast<APlayerController>(character->GetController()) != nullptr){
        climber->clientRequestClimb(climbable);      // the owner writes it into its own move (predicted from there)
    }else{
        climber->beginClimbNow(climbable);           // no owning client
    }
}

bool UAwakenMovementComponent::canClimbFor(AActor* climbable, AActor* instigator, FGameplayTag& failReason){
    const ACharacter* character = Cast<ACharacter>(instigator);
    const UAwakenMovementComponent* climber = character != nullptr ? Cast<UAwakenMovementComponent>(character->GetCharacterMovement()) : nullptr;
    failReason = climber != nullptr ? climber->canBeginClimb(climbable) : T_Interaction_FailReason_NotAllowedInState.GetTag();
    return !failReason.IsValid();
}

void UAwakenMovementComponent::requestBeginClimb(AActor* target){
    pendingClimbRequest = E_ClimbRequest::Begin;
    pendingClimbTarget = target;
}

void UAwakenMovementComponent::requestReleaseClimb(){
    pendingClimbRequest = E_ClimbRequest::Release;
    pendingClimbTarget = nullptr;
}

void UAwakenMovementComponent::clientRequestClimb_Implementation(AActor* target){
    requestBeginClimb(target);
}

void UAwakenMovementComponent::clientClimbRefused_Implementation(FGameplayTag reason){
    CHARACTER_LOG(Log, CharacterOwner, "climb refused by the host: %s", *reason.ToString());
}

void UAwakenMovementComponent::consumeClimbRequest(){
    const E_ClimbRequest request = pendingClimbRequest;
    AActor* target = pendingClimbTarget.Get();
    pendingClimbRequest = E_ClimbRequest::None;
    pendingClimbTarget = nullptr;
    if(request == E_ClimbRequest::Begin){
        const FGameplayTag reason = beginClimbNow(target);
        if(reason.IsValid() && CharacterOwner->HasAuthority() && !CharacterOwner->IsLocallyControlled()){
            clientClimbRefused(reason);
        }
    }else if(request == E_ClimbRequest::Release){
        endClimb(E_ClimbEndReason::Jumped);
    }
}

FGameplayTag UAwakenMovementComponent::beginClimbNow(AActor* target){
    // Validate everything first and change state last (Doc02 6).
    const FGameplayTag reason = canBeginClimb(target);
    if(reason.IsValid()){
        if(!isReplayingMoves){   // a replay must not repeat a refusal
            CHARACTER_LOG(Log, CharacterOwner, "climb on %s refused: %s", *GetNameSafe(target), *reason.ToString());
        }
        return reason;
    }
    const FS_ClimbRoute route = IBPI_Climbable::Execute_getClimbRoute(target);
    climbKindAsset = const_cast<UDA_ClimbKind*>(UCharacterAnimationSettings::findClimbKind(route.climbKind));
    // The entry end: the bottom if the character is below the middle of the route, otherwise the top.
    const float entryAlpha = FCharacterAnimationMath::routeAlpha(route, getFeetLocation()) < 0.5f ? 0.0f : 1.0f;
    climbTarget = target;
    climbKind = route.climbKind;
    climbAlpha = entryAlpha;
    const FRotator facing = FRotationMatrix::MakeFromX(FVector(route.facing.X, route.facing.Y, 0.0f)).Rotator();
    UpdatedComponent->SetWorldLocationAndRotation(pointOnRoute(route, entryAlpha), facing, false, nullptr, ETeleportType::TeleportPhysics);
    Velocity = FVector::ZeroVector;
    SetMovementMode(MOVE_Custom, static_cast<uint8>(E_CustomMoveMode::Climb));
    if(CharacterOwner->HasAuthority()){
        ensureListeners();   // lazily: a pawn that began play before the message router existed still hears what ends the climb
        listenForClimbedPiece(Cast<AActor>(target));
        IBPI_Climbable::Execute_setOccupant(target, CharacterOwner);
        climbAlphaByte = static_cast<uint8>(FMath::RoundToInt(entryAlpha * 255.0f));
    }
    if(CharacterOwner->IsLocallyControlled() && climbKindAsset != nullptr){
        if(UFirstPersonCameraComponent* camera = CharacterOwner->FindComponentByClass<UFirstPersonCameraComponent>()){
            camera->setLookLimit(facing.Yaw, climbKindAsset->climbLookLimit);   // Doc B04 owns the clamp
        }
    }
    CHARACTER_LOG(Log, CharacterOwner, "%s climbs %s (%s) from the %s", *GetNameSafe(CharacterOwner), *GetNameSafe(target), *route.climbKind.ToString(), entryAlpha < 0.5f ? TEXT("bottom") : TEXT("top"));
    return FGameplayTag();
}

FVector UAwakenMovementComponent::pointOnRoute(const FS_ClimbRoute& route, float alpha) const{
    const FVector base = FMath::Lerp(route.bottomPoint, route.topPoint, FMath::Clamp(alpha, 0.0f, 1.0f));
    const FVector localOffset = climbKindAsset != nullptr ? FMath::Lerp(climbKindAsset->mountBottomOffset, climbKindAsset->mountTopOffset, alpha) : FVector::ZeroVector;
    const float halfHeight = CharacterOwner != nullptr ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
    // The offset is where the feet are; the capsule centre is half a capsule above them.
    return base + AwakenMovementLocal::toRouteFrame(route, localOffset) + FVector(0.0f, 0.0f, halfHeight);
}

void UAwakenMovementComponent::physClimb(float deltaTime){
    AActor* targetActor = climbTarget.Get();
    if(targetActor == nullptr || climbKindAsset == nullptr || deltaTime <= 0.0f){
        endClimb(E_ClimbEndReason::PieceLost);
        return;
    }
    const FS_ClimbRoute route = IBPI_Climbable::Execute_getClimbRoute(targetActor);
    const FVector line = route.topPoint - route.bottomPoint;
    const float length = line.Size();
    if(length < KINDA_SMALL_NUMBER){
        endClimb(E_ClimbEndReason::PieceLost);
        return;
    }
    // Recomputed from position (the point minus the offset at the last alpha), so a correction never leaves the alpha wrong.
    const FVector here = UpdatedComponent->GetComponentLocation();
    const FVector routePointNow = here - (pointOnRoute(route, climbAlpha) - FMath::Lerp(route.bottomPoint, route.topPoint, climbAlpha));
    const float alpha = FCharacterAnimationMath::routeAlpha(route, routePointNow);
    // Up and down only, on the forward axis of the control yaw, so a turned head does not slow the climb (3.17).
    const FRotator yawOnly(0.0f, CharacterOwner->GetControlRotation().Yaw, 0.0f);
    const float axis = FMath::Clamp(static_cast<float>(FVector::DotProduct(Acceleration.GetSafeNormal2D(), yawOnly.Vector())), -1.0f, 1.0f);
    const float speed = (axis >= 0.0f ? climbKindAsset->climbSpeedUp : climbKindAsset->climbSpeedDown) * getSpeedMultiplier();
    const float nextAlpha = FMath::Clamp(alpha + axis * speed * deltaTime / length, 0.0f, 1.0f);
    const FVector nextPoint = pointOnRoute(route, nextAlpha);
    const FRotator facing = FRotationMatrix::MakeFromX(FVector(route.facing.X, route.facing.Y, 0.0f)).Rotator();
    FHitResult hit;
    SafeMoveUpdatedComponent(nextPoint - here, facing, false, hit);
    Velocity = (nextPoint - here) / deltaTime;
    climbAlpha = nextAlpha;
    if(CharacterOwner->HasAuthority()){
        climbAlphaByte = static_cast<uint8>(FMath::RoundToInt(nextAlpha * 255.0f));   // replicated to the other machines
    }
    if(nextAlpha >= 1.0f && axis > 0.0f){
        endClimb(E_ClimbEndReason::ReachedTop);
    }else if(nextAlpha <= 0.0f && axis < 0.0f){
        endClimb(E_ClimbEndReason::ReachedBottom);
    }
}

void UAwakenMovementComponent::endClimb(E_ClimbEndReason reason){
    if(!isClimbing()){
        return;   // the first reason wins; later calls do nothing
    }
    AActor* targetActor = climbTarget.Get();
    const FVector here = UpdatedComponent->GetComponentLocation();
    switch(reason){
        case E_ClimbEndReason::ReachedTop:
            placeOnLanding(targetActor, true);
            break;
        case E_ClimbEndReason::ReachedBottom:
        case E_ClimbEndReason::Disconnected:
            placeOnLanding(targetActor, false);
            break;
        default:
            beginFall(here);   // Jumped, Hit, PieceLost, HealthZero: fall from where the character is (Step 8 rules apply)
            break;
    }
    if(targetActor != nullptr && CharacterOwner->HasAuthority()){
        IBPI_Climbable::Execute_clearOccupant(targetActor);
    }
    stopListeningForClimbedPiece();
    climbTarget = nullptr;
    climbKind = FGameplayTag();
    if(CharacterOwner->IsLocallyControlled()){
        if(UFirstPersonCameraComponent* camera = CharacterOwner->FindComponentByClass<UFirstPersonCameraComponent>()){
            camera->clearLookLimit();
        }
    }
    CHARACTER_LOG(Log, CharacterOwner, "%s climb ended: %s", *GetNameSafe(CharacterOwner), *UEnum::GetValueAsString(reason));
}

void UAwakenMovementComponent::placeOnLanding(AActor* target, bool atTop){
    if(target != nullptr && target->Implements<UBPI_Climbable>()){
        const FS_ClimbRoute route = IBPI_Climbable::Execute_getClimbRoute(target);
        const FVector localOffset = climbKindAsset != nullptr ? (atTop ? climbKindAsset->landingTopOffset : climbKindAsset->landingBottomOffset) : FVector::ZeroVector;
        const float halfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FVector location = (atTop ? route.topPoint : route.bottomPoint) + AwakenMovementLocal::toRouteFrame(route, localOffset) + FVector(0.0f, 0.0f, halfHeight + 2.0f);
        UpdatedComponent->SetWorldLocation(location, false, nullptr, ETeleportType::TeleportPhysics);
    }
    Velocity = FVector::ZeroVector;
    SetMovementMode(MOVE_Walking);   // on the feet; the engine starts a fall if there is no floor
}

void UAwakenMovementComponent::beginFall(const FVector& from){
    Velocity = FVector::ZeroVector;
    SetMovementMode(MOVE_Falling);
    fallApexZ = from.Z;   // the fall is measured from where the character let go (Step 8 item 5)
}

float UAwakenMovementComponent::getClimbAlpha() const{
    if(CharacterOwner != nullptr && CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy){
        return static_cast<float>(climbAlphaByte) / 255.0f;
    }
    return climbAlpha;
}

void UAwakenMovementComponent::handleOwnerLeft(){
    if(CharacterOwner != nullptr && CharacterOwner->HasAuthority()){
        endClimb(E_ClimbEndReason::Disconnected);
    }
}

// ================================================================ host listeners (Step 9.5)

void UAwakenMovementComponent::ensureListeners(){
    UMessageFanOutSubsystem* fanOut = UMessageFanOutSubsystem::get(this);
    if(CharacterOwner == nullptr || !CharacterOwner->HasAuthority() || fanOut == nullptr || damageHandle.IsValid()){
        return;
    }
    // FIX-9: keyed by the victim, so a hit on another character calls nothing here. The key rule of each channel is the same
    // wherever it is used (AAwakenCharacter keys Combat.DamageApplied by victim too).
    const FS_FanOutKey self = FS_FanOutKey::ofObject(CharacterOwner);
    damageHandle = fanOut->listen<FS_DamageEvent>(T_Combat_DamageApplied.GetTag(), self, this, &UAwakenMovementComponent::onDamageApplied,
        [](const FS_DamageEvent& damage){ return FS_FanOutKey::ofObject(damage.victim); });
    depletedHandle = fanOut->listen<FS_HPDepletedMessage>(T_Combat_HPDepleted.GetTag(), self, this, &UAwakenMovementComponent::onHealthDepleted,
        [](const FS_HPDepletedMessage& message){ return FS_FanOutKey::ofObject(message.victim); });
}

void UAwakenMovementComponent::listenForClimbedPiece(const AActor* target){
    stopListeningForClimbedPiece();
    const ABuildingPieceActor* piece = Cast<ABuildingPieceActor>(target);
    UMessageFanOutSubsystem* fanOut = UMessageFanOutSubsystem::get(this);
    if(piece == nullptr || fanOut == nullptr || CharacterOwner == nullptr || !CharacterOwner->HasAuthority()){
        return;   // a rope or a ladder that is not a building piece is never collapsed
    }
    // FIX-9: only the climber of THIS piece hears its collapse (a 300-piece collapse used to run every character per piece).
    const FS_FanOutKey key = FS_FanOutKey::ofId(piece->getPieceId());
    auto pieceKey = [](const FS_BuildPieceMessage& message){ return FS_FanOutKey::ofId(message.pieceId); };
    collapsedHandle = fanOut->listen<FS_BuildPieceMessage>(T_Building_Piece_Collapsed.GetTag(), key, this, &UAwakenMovementComponent::onPieceLost, pieceKey);
    destroyedHandle = fanOut->listen<FS_BuildPieceMessage>(T_Building_Piece_Destroyed.GetTag(), key, this, &UAwakenMovementComponent::onPieceLost, pieceKey);
}

void UAwakenMovementComponent::stopListeningForClimbedPiece(){
    collapsedHandle.Unregister();
    destroyedHandle.Unregister();
}

void UAwakenMovementComponent::onDamageApplied(FGameplayTag channel, const FS_DamageEvent& damage){
    if(CharacterOwner == nullptr || !CharacterOwner->HasAuthority() || !isClimbing() || damage.victim != CharacterOwner || tuning == nullptr){
        return;
    }
    // Only attack damage that was really applied ends a climb (A117): a blocked or dodged attack applies 0.
    if(damage.amount > 0.0f && tuning->climbEndingDamageTypes.HasTag(damage.damageTypeTag)){
        endClimb(E_ClimbEndReason::Hit);
    }
}

void UAwakenMovementComponent::onHealthDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message){
    if(CharacterOwner != nullptr && CharacterOwner->HasAuthority() && message.victim == CharacterOwner){
        endClimb(E_ClimbEndReason::HealthZero);
    }
}

void UAwakenMovementComponent::onPieceLost(FGameplayTag channel, const FS_BuildPieceMessage& message){
    const ABuildingPieceActor* piece = Cast<ABuildingPieceActor>(climbTarget.Get());
    if(CharacterOwner != nullptr && CharacterOwner->HasAuthority() && piece != nullptr && piece->getPieceId() == message.pieceId){
        endClimb(E_ClimbEndReason::PieceLost);   // a collapse is never refused: the climber falls
    }
}

// ================================================================ water (Step 7)

bool UAwakenMovementComponent::IsInWater() const{
    // AAwakenWaterBody is not an engine water volume: the registry decides (Doc B21 C.2).
    return isInWaterNow;
}

float UAwakenMovementComponent::ImmersionDepth() const{
    if(!isInWaterNow){
        return 0.0f;
    }
    return isDiving ? 1.0f : 0.6f;
}

void UAwakenMovementComponent::onCapsuleBeginOverlap(UPrimitiveComponent* overlapped, AActor* otherActor, UPrimitiveComponent* otherComponent, int32 bodyIndex, bool isFromSweep, const FHitResult& sweep){
    if(otherComponent != nullptr && otherComponent->ComponentHasTag(AwakenMovementLocal::swimVolumeTag)){
        overlappingWaterCount++;
    }
}

void UAwakenMovementComponent::onCapsuleEndOverlap(UPrimitiveComponent* overlapped, AActor* otherActor, UPrimitiveComponent* otherComponent, int32 bodyIndex){
    if(otherComponent != nullptr && otherComponent->ComponentHasTag(AwakenMovementLocal::swimVolumeTag)){
        overlappingWaterCount = FMath::Max(0, overlappingWaterCount - 1);
    }
}

FVector UAwakenMovementComponent::getFeetLocation() const{
    if(UpdatedComponent == nullptr){
        return FVector::ZeroVector;
    }
    const float halfHeight = CharacterOwner != nullptr ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
    return UpdatedComponent->GetComponentLocation() - FVector(0.0f, 0.0f, halfHeight);
}

FVector UAwakenMovementComponent::getEyeLocation() const{
    return CharacterOwner != nullptr ? CharacterOwner->GetPawnViewLocation() : FVector::ZeroVector;
}

void UAwakenMovementComponent::updateWaterState(){
    UWaterRegistrySubsystem* registry = waterRegistry.Get();
    if(overlappingWaterCount <= 0 || registry == nullptr || isClimbing() || isRopeRiding()){
        if(isInWaterNow && MovementMode == MOVE_Swimming){
            isInWaterNow = false;
            isDiving = false;
            endSwim();
        }
        isInWaterNow = false;
        return;
    }
    const FVector feet = getFeetLocation();
    // The ice rule (B21-IG-8): solid ice under the feet is walked on.
    const bool isOnSolidIce = registry->isFrozenWalkable(feet);
    const bool isFeetInWater = registry->isLocationInWater(feet + FVector(0.0f, 0.0f, 20.0f)) && !isOnSolidIce;
    isInWaterNow = isFeetInWater;
    isDiving = isFeetInWater && registry->isLocationInWater(getEyeLocation());
    if(isFeetInWater && MovementMode != MOVE_Swimming){
        beginSwim();
    }else if(!isFeetInWater && MovementMode == MOVE_Swimming){
        endSwim();
    }
}

void UAwakenMovementComponent::beginSwim(){
    SetMovementMode(MOVE_Swimming);
}

void UAwakenMovementComponent::endSwim(){
    SetMovementMode(MOVE_Falling);
}

void UAwakenMovementComponent::applyIceLift(const FVector& targetLocation){
    if(CharacterOwner == nullptr || !CharacterOwner->HasAuthority()){
        return;
    }
    // Host only; the engine corrects the owner on the next move. Not predicted (Step 7 item 3).
    CharacterOwner->SetActorLocation(targetLocation, false, nullptr, ETeleportType::TeleportPhysics);
    isInWaterNow = false;
    isDiving = false;
    SetMovementMode(MOVE_Falling);
    CHARACTER_LOG(Log, CharacterOwner, "%s ice lift to %s", *GetNameSafe(CharacterOwner), *targetLocation.ToCompactString());
}

void UAwakenMovementComponent::CalcVelocity(float deltaTime, float friction, bool isFluid, float brakingDeceleration){
    Super::CalcVelocity(deltaTime, friction, isFluid, brakingDeceleration);
    if(MovementMode != MOVE_Swimming || tuning == nullptr || !waterRegistry.IsValid()){
        if(isStrugglingInCurrent){
            isStrugglingInCurrent = false;
            speedCacheDirty = true;
        }
        lastFlow = FVector::ZeroVector;
        return;
    }
    // 3.15: always pushed; at or above the threshold also slowed and struggling, while there is move input (A100).
    const FVector location = UpdatedComponent->GetComponentLocation();
    lastFlow = waterRegistry->getFlowAt(location);
    Velocity += lastFlow * tuning->currentPushScale;
    // The strength and the threshold are Weather's (Doc B14 3.7), replicated, so the host and the owner agree.
    bool isStrongCurrent = false;
    const AAwakenWaterBody* body = waterRegistry->findBodyAt(location);
    if(body != nullptr && body->hasCurrent()){
        if(const UWeatherSubsystem* weather = UWeatherSubsystem::get(this)){
            const float threshold = weather->getStrongCurrentThreshold();
            isStrongCurrent = threshold > 0.0f && weather->getRiverStrength(body->bodyId) >= threshold;
        }
    }
    const bool isStrugglingNow = isStrongCurrent && !Acceleration.IsNearlyZero();
    if(isStrugglingNow != isStrugglingInCurrent){
        isStrugglingInCurrent = isStrugglingNow;
        speedCacheDirty = true;
    }
}

// ================================================================ squeeze (Step 10)

// Squeeze runs inside Walking on the engine's crouch, not as a custom mode: while it lasts the crouch height is the squeezed height from data,
// bWantsToCrouch is held and the speed is squeezeSpeed. The engine then owns the capsule resize, the mesh offset, its prediction (the crouch
// flag rides in every move), floor finding, steps and the refusal to stand where there is no room. The locomotion state is still Squeeze.
// E_CustomMoveMode::Squeeze stays declared for the guide's table and is unused.

bool UAwakenMovementComponent::isSqueezing() const{
    return squeezing;
}

bool UAwakenMovementComponent::doesCapsuleFitAt(const FVector& feet, float unscaledHalfHeight) const{
    const UWorld* world = GetWorld();
    if(world == nullptr || CharacterOwner == nullptr){
        return true;
    }
    const UCapsuleComponent* capsule = CharacterOwner->GetCapsuleComponent();
    const float scale = capsule->GetShapeScale();
    const float halfHeight = unscaledHalfHeight * scale;
    FCollisionQueryParams params(SCENE_QUERY_STAT(AwakenSqueeze), false, CharacterOwner);
    FCollisionResponseParams response;
    InitCollisionParams(params, response);
    // One centimetre of air under the probe, so touching the floor is not counted as overlapping it.
    return !world->OverlapBlockingTestByChannel(feet + FVector(0.0f, 0.0f, halfHeight + 1.0f), FQuat::Identity, UpdatedComponent->GetCollisionObjectType(),
        FCollisionShape::MakeCapsule(capsule->GetScaledCapsuleRadius(), halfHeight), params, response);
}

bool UAwakenMovementComponent::traceNarrowGap() const{
    if(tuning == nullptr || CharacterOwner == nullptr){
        return false;
    }
    FVector direction = Acceleration.GetSafeNormal2D();
    if(direction.IsNearlyZero()){
        direction = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
    }
    const FVector ahead = getFeetLocation() + direction * tuning->squeezeTraceDistance;
    // Too low to stand, wide and high enough for the squeezed capsule.
    return !doesCapsuleFitAt(ahead, CharacterOwner->GetDefaultHalfHeight()) && doesCapsuleFitAt(ahead, tuning->squeezeCapsuleHalfHeight);
}

bool UAwakenMovementComponent::hasRoomToStand() const{
    return CharacterOwner == nullptr || doesCapsuleFitAt(getFeetLocation(), CharacterOwner->GetDefaultHalfHeight());
}

void UAwakenMovementComponent::updateSqueezeState(){
    if(tuning == nullptr || CharacterOwner == nullptr){
        return;
    }
    if(squeezing){
        bWantsToCrouch = true;   // the engine keeps the squeezed capsule until there is room, whatever the Crouch tag does
    }
    // Starts on the ground only; no trace without move input unless already squeezing.
    if(!squeezing && (!IsMovingOnGround() || Acceleration.IsNearlyZero())){
        return;
    }
    if(!squeezing && !hasTag(T_Carry_State_Active) && (carry == nullptr || !carry->isCarryActive()) && traceNarrowGap()){
        beginSqueeze();   // never while carrying (3.6, Index A93)
    }else if(squeezing && hasRoomToStand() && !traceNarrowGap()){
        endSqueeze();
    }
}

void UAwakenMovementComponent::applySqueezeHeight(bool isSqueezed){
    squeezing = isSqueezed && tuning != nullptr;
    SetCrouchedHalfHeight(squeezing ? tuning->squeezeCapsuleHalfHeight : defaultCrouchedHalfHeight);
}

void UAwakenMovementComponent::beginSqueeze(){
    if(IsCrouching()){
        UnCrouch(false);   // crouched at the normal height: stand first, so the engine crouches again at the squeezed height
    }
    applySqueezeHeight(true);
    bWantsToCrouch = true;
}

void UAwakenMovementComponent::endSqueeze(){
    applySqueezeHeight(false);
    if(IsCrouching()){
        UnCrouch(false);   // the engine re-crouches at the normal height next move if the Crouch tag still asks for it
    }
    // Back to what the Crouch tag asks for. On the host for a remote player the owner's flag in the next move decides.
    bWantsToCrouch = hasTag(T_Action_Crouch);
}

// ================================================================ rope ride (Step 10, through Doc B09's IBPI_RideMovement)

bool UAwakenMovementComponent::isRopeRiding() const{
    return MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(E_CustomMoveMode::RopeRide);
}

void UAwakenMovementComponent::beginRopeRide(float travelYaw){
    rideYaw = travelYaw;
    hasRideTarget = false;
    Velocity = FVector::ZeroVector;
    StopMovementImmediately();
    SetMovementMode(MOVE_Custom, static_cast<uint8>(E_CustomMoveMode::RopeRide));
    if(CharacterOwner->HasAuthority()){
        // Step 6 item 9 (PROPOSED, verify): the host does not correct the owner's copy of the same computed position.
        bIgnoreClientMovementErrorChecksAndCorrection = true;
    }
    if(CharacterOwner->IsLocallyControlled()){
        if(AController* controller = CharacterOwner->GetController()){
            controller->SetControlRotation(FRotator(controller->GetControlRotation().Pitch, travelYaw, 0.0f));
        }
        if(UFirstPersonCameraComponent* camera = CharacterOwner->FindComponentByClass<UFirstPersonCameraComponent>()){
            camera->setLookLimit(travelYaw, tuning != nullptr ? tuning->ropeRideLookLimit : 90.0f);   // RopeRideLookLimit (3.14)
        }
    }
}

void UAwakenMovementComponent::setRopeRideTarget(const FVector& location, float travelYaw){
    rideTargetLocation = location;
    rideYaw = travelYaw;
    hasRideTarget = true;
}

void UAwakenMovementComponent::physRopeRide(float deltaTime){
    if(!hasRideTarget || deltaTime <= 0.0f){
        Velocity = FVector::ZeroVector;
        return;
    }
    const FVector here = UpdatedComponent->GetComponentLocation();
    const FVector delta = rideTargetLocation - here;
    FHitResult hit;
    SafeMoveUpdatedComponent(delta, FRotator(0.0f, rideYaw, 0.0f), false, hit);
    Velocity = delta / deltaTime;
}

void UAwakenMovementComponent::endRopeRide(bool falls, const FVector& placeAt){
    if(CharacterOwner->HasAuthority()){
        bIgnoreClientMovementErrorChecksAndCorrection = false;   // first, so the ending is an ordinary correction
    }
    hasRideTarget = false;
    if(falls){
        beginFall(UpdatedComponent->GetComponentLocation());
    }else{
        UpdatedComponent->SetWorldLocation(placeAt, false, nullptr, ETeleportType::TeleportPhysics);
        Velocity = FVector::ZeroVector;
        SetMovementMode(MOVE_Walking);
    }
    if(CharacterOwner->IsLocallyControlled()){
        if(UFirstPersonCameraComponent* camera = CharacterOwner->FindComponentByClass<UFirstPersonCameraComponent>()){
            camera->clearLookLimit();
        }
    }
}

// ================================================================ dodge (Step 10)

void UAwakenMovementComponent::beginDodge(const FVector& direction, float dashDistance, float durationSeconds){
    if(CharacterOwner == nullptr || !CharacterOwner->HasAuthority() || durationSeconds <= KINDA_SMALL_NUMBER){
        return;
    }
    FVector resolved = direction.GetSafeNormal2D();
    if(resolved.IsNearlyZero()){
        resolved = Acceleration.GetSafeNormal2D();
    }
    if(resolved.IsNearlyZero()){
        resolved = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
    }
    dodgeDirection = resolved;
    dodgeDistance = dashDistance;
    dodgeDuration = durationSeconds;
    dodgeStartTime = AwakenMovementLocal::serverNow(GetWorld());
    SetMovementMode(MOVE_Custom, static_cast<uint8>(E_CustomMoveMode::Dodge));
}

void UAwakenMovementComponent::physDodge(float deltaTime){
    if(AwakenMovementLocal::serverNow(GetWorld()) - dodgeStartTime >= dodgeDuration){
        endDodge();
        return;
    }
    // Velocity-driven, not input-driven, so an AI move request cannot overwrite it.
    Velocity = dodgeDirection * (dodgeDistance / dodgeDuration);
    const FVector delta = Velocity * deltaTime;
    FHitResult hit;
    SafeMoveUpdatedComponent(delta, UpdatedComponent->GetComponentQuat(), true, hit);
    if(hit.IsValidBlockingHit()){
        SlideAlongSurface(delta, 1.0f - hit.Time, hit.Normal, hit, true);
    }
}

void UAwakenMovementComponent::endDodge(){
    Velocity = FVector::ZeroVector;
    SetMovementMode(MOVE_Falling);   // lands on the next move
}

// ================================================================ falling (Step 8)

void UAwakenMovementComponent::ProcessLanded(const FHitResult& hit, float remainingTime, int32 iterations){
    FS_FallInfo info;
    info.fallDistance = fallApexZ - UpdatedComponent->GetComponentLocation().Z;
    info.fallSpeed = -lastFallVelocityZ;
    Super::ProcessLanded(hit, remainingTime, iterations);
    onLanded(info);
}

float UAwakenMovementComponent::computeFallDamage(const FS_FallInfo& info) const{
    return tuning != nullptr ? FCharacterAnimationMath::fallDamage(info, tuning->safeFallDistance, tuning->safeFallSpeed, tuning->fallDamageBySeverity) : 0.0f;
}

void UAwakenMovementComponent::onLanded(const FS_FallInfo& info){
    if(CharacterOwner == nullptr || !CharacterOwner->HasAuthority() || combat == nullptr){
        return;
    }
    const float amount = computeFallDamage(info);
    if(amount <= 0.0f){
        return;
    }
    // Body and environment damage: Combat skips armor, clothes, Block and Dodge (Doc R03 3.9).
    FS_DamageEvent damage;
    damage.victim = CharacterOwner;
    damage.amount = amount;
    damage.amountBefore = amount;
    damage.damageTypeTag = T_DamageType_Fall;
    // FIX-15 (OPT-ANI-007): the damage, and a possible death, respawn and ragdoll after it, no longer run inside this movement tick (one
    // 66.6 ms frame measured). They run on the next tick, once per landing. A weak lambda: nothing runs if the component or its world is gone.
    UWorld* world = GetWorld();
    if(world == nullptr || world->bIsTearingDown){
        return;
    }
    world->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, damage](){
        const UWorld* current = GetWorld();
        if(current == nullptr || current->bIsTearingDown || combat == nullptr || !IsValid(CharacterOwner)){
            return;
        }
        combat->applyDamage(damage);
    }));
    CHARACTER_LOG(Log, CharacterOwner, "%s fall damage %.1f after %.0f cm at %.0f cm/s", *GetNameSafe(CharacterOwner), amount, info.fallDistance, info.fallSpeed);
}

bool UAwakenMovementComponent::isDropAhead(float distance, float depth) const{
    const UWorld* world = GetWorld();
    if(world == nullptr || CharacterOwner == nullptr){
        return false;
    }
    const FVector origin = getFeetLocation() + CharacterOwner->GetActorForwardVector() * distance + FVector(0.0f, 0.0f, 10.0f);
    FHitResult hit;
    FCollisionQueryParams params(SCENE_QUERY_STAT(AwakenDropAhead), false, CharacterOwner);
    return !world->LineTraceSingleByChannel(hit, origin, origin - FVector(0.0f, 0.0f, depth + 10.0f), ECC_Visibility, params);
}

// ================================================================ look and turn (Step 11)

bool UAwakenMovementComponent::isBodyLocked() const{
    // A squeezer can still turn; a climber, a rider and a dasher cannot.
    return isClimbing() || isRopeRiding() || (MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(E_CustomMoveMode::Dodge));
}

void UAwakenMovementComponent::PhysicsRotation(float deltaTime){
    if(CharacterOwner == nullptr || CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy){
        return;   // a proxy shows the host's replicated rotation
    }
    if(tuning == nullptr){
        Super::PhysicsRotation(deltaTime);
        return;
    }
    const float controlYaw = CharacterOwner->GetControlRotation().Yaw;
    if(!isBodyLocked()){
        updateBodyYaw(controlYaw, deltaTime);
    }
    lookYawOffset = FRotator::NormalizeAxis(controlYaw - UpdatedComponent->GetComponentRotation().Yaw);
    if(CharacterOwner->HasAuthority()){
        lookYawOffsetByte = FRotator::CompressAxisToByte(lookYawOffset);   // replicated to the other machines
    }
}

void UAwakenMovementComponent::updateBodyYaw(float controlYaw, float deltaTime){
    const float offset = FRotator::NormalizeAxis(controlYaw - UpdatedComponent->GetComponentRotation().Yaw);
    const bool isMoving = !Acceleration.IsNearlyZero() || Velocity.Size2D() > tuning->movingSpeedThreshold;
    if(isMoving){
        // Forward is camera forward: the body follows the camera, so walking backward keeps facing forward.
        turningInPlace = false;
        applyYaw(controlYaw, deltaTime, tuning->movingTurnRate);
    }else if(turningInPlace || FMath::Abs(offset) > tuning->turnInPlaceAngle){
        turningInPlace = true;
        applyYaw(controlYaw, deltaTime, tuning->turnInPlaceRate);
        if(FMath::Abs(FRotator::NormalizeAxis(controlYaw - UpdatedComponent->GetComponentRotation().Yaw)) < tuning->turnInPlaceDoneAngle){
            turningInPlace = false;
        }
    }
}

void UAwakenMovementComponent::applyYaw(float targetYaw, float deltaTime, float degreesPerSecond){
    const FRotator current = UpdatedComponent->GetComponentRotation();
    const float remaining = FRotator::NormalizeAxis(targetYaw - current.Yaw);
    const float maxStep = degreesPerSecond * deltaTime;
    const float step = FMath::Clamp(remaining, -maxStep, maxStep);
    if(!FMath::IsNearlyZero(step)){
        MoveUpdatedComponent(FVector::ZeroVector, FRotator(0.0f, current.Yaw + step, 0.0f), false);
    }
}

float UAwakenMovementComponent::getLookYawOffset() const{
    if(CharacterOwner != nullptr && CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy){
        return FRotator::NormalizeAxis(FRotator::DecompressAxisFromByte(lookYawOffsetByte));
    }
    return lookYawOffset;
}

FS_LookConstraint UAwakenMovementComponent::getLookConstraint() const{
    FS_LookConstraint constraint;
    if(isClimbing() && climbKindAsset != nullptr && climbTarget.IsValid()){
        const FS_ClimbRoute route = IBPI_Climbable::Execute_getClimbRoute(climbTarget.Get());
        constraint.active = true;
        constraint.centerYaw = route.facing.Rotation().Yaw;
        constraint.limitDegrees = climbKindAsset->climbLookLimit;
    }else if(isRopeRiding()){
        constraint.active = true;
        constraint.centerYaw = rideYaw;
        constraint.limitDegrees = tuning != nullptr ? tuning->ropeRideLookLimit : 90.0f;
    }
    return constraint;
}

// ================================================================ save (Step 9.6)

FVector UAwakenMovementComponent::getSaveLocation() const{
    if(isClimbing() && climbTarget.IsValid()){
        const FS_ClimbRoute route = IBPI_Climbable::Execute_getClimbRoute(climbTarget.Get());
        const float halfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FVector localOffset = climbKindAsset != nullptr ? climbKindAsset->landingBottomOffset : FVector::ZeroVector;
        return route.bottomPoint + AwakenMovementLocal::toRouteFrame(route, localOffset) + FVector(0.0f, 0.0f, halfHeight + 2.0f);
    }
    // A rider: Doc B09's getSavePositionFor already writes the end the ride heads to (B06 patch).
    return CharacterOwner != nullptr ? CharacterOwner->GetActorLocation() : FVector::ZeroVector;
}

// ================================================================ noise (Step 15.3)

void UAwakenMovementComponent::restartNoiseTimer(){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    world->GetTimerManager().ClearTimer(noiseTimer);
    const FS_MovementNoise* row = tuning != nullptr ? tuning->findNoise(locomotionState) : nullptr;
    if(row == nullptr || locomotionState == E_LocomotionState::Idle){
        return;   // short-lived, and only while something moves (Doc02 5)
    }
    world->GetTimerManager().SetTimer(noiseTimer, FTimerDelegate::CreateWeakLambda(this, [this](){
        reportMovementNoise();
    }), row->intervalSeconds, true);
}

void UAwakenMovementComponent::reportMovementNoise() const{
    // Doc B12 guide problem 54: AI movement makes no hearing stimulus in version one (A87 lists only the noise a player makes).
    if(tuning == nullptr || CharacterOwner == nullptr || !CharacterOwner->HasAuthority() || !CharacterOwner->IsPlayerControlled()){
        return;
    }
    const FS_MovementNoise* row = tuning->findNoise(locomotionState);
    if(row == nullptr){
        return;
    }
    // The noise seam is final: Combat's IBPI_CombatNoise, answered by Doc B12.
    if(const UCombatServices* services = UCombatServices::get(this)){
        services->reportNoise(CharacterOwner->GetActorLocation(), row->loudness, row->noiseTag, CharacterOwner);
    }
}

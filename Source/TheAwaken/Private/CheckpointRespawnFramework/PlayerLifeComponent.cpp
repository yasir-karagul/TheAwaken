#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UPlayerLifeComponent::UPlayerLifeComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UPlayerLifeComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UPlayerLifeComponent, lifeState);   // COND_None (§11)
    DOREPLIFETIME(UPlayerLifeComponent, lastOtherActor);
    DOREPLIFETIME(UPlayerLifeComponent, restrainedCheckpointId);
}

void UPlayerLifeComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(immunityTimer);
    }
    Super::EndPlay(endPlayReason);
}

UPlayerLifeComponent* UPlayerLifeComponent::findFor(const APlayerState* player){
    return player != nullptr ? player->FindComponentByClass<UPlayerLifeComponent>() : nullptr;
}

E_PlayerLifeState UPlayerLifeComponent::getLifeStateOf(const APlayerState* player){
    const UPlayerLifeComponent* life = findFor(player);
    return life != nullptr ? life->getLifeState() : E_PlayerLifeState::Healthy;
}

E_PlayerLifeState UPlayerLifeComponent::getLifeState() const{
    return lifeState;
}

FGuid UPlayerLifeComponent::getRestrainedCheckpointId() const{
    return restrainedCheckpointId;
}

void UPlayerLifeComponent::setIncapacitatedTag(bool wanted, bool& heldFlag) const{
    if(wanted == heldFlag){
        return;
    }
    UAbilitySystemComponent* abilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if(abilitySystem == nullptr){
        return;   // tests of other frameworks: no ASC, nothing to tag
    }
    if(wanted){
        abilitySystem->AddLooseGameplayTag(T_Player_State_Incapacitated);
        abilitySystem->AddMinimalReplicationGameplayTag(T_Player_State_Incapacitated);
    }else{
        abilitySystem->RemoveLooseGameplayTag(T_Player_State_Incapacitated);
        abilitySystem->RemoveMinimalReplicationGameplayTag(T_Player_State_Incapacitated);
    }
    heldFlag = wanted;
}

void UPlayerLifeComponent::applyMovementLock() const{
    const APlayerState* player = Cast<APlayerState>(GetOwner());
    const ACharacter* character = player != nullptr ? Cast<ACharacter>(player->GetPawn()) : nullptr;
    UCharacterMovementComponent* movement = character != nullptr ? character->GetCharacterMovement() : nullptr;
    if(movement == nullptr){
        return;
    }
    // 3.5 "the player cannot move at all"; Restrained and Arriving are frozen (4.5, 3.6). The mode replicates to the owner.
    if(lifeState == E_PlayerLifeState::Healthy){
        if(movement->MovementMode == MOVE_None){
            movement->SetMovementMode(MOVE_Walking);
        }
    }else{
        movement->StopMovementImmediately();
        movement->DisableMovement();
    }
}

void UPlayerLifeComponent::setLifeState(E_PlayerLifeState newState, AActor* otherActor, const FGuid& checkpointId){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;   // the host decides (§11)
    }
    const E_PlayerLifeState previous = lifeState;
    lifeState = newState;
    lastOtherActor = otherActor;
    restrainedCheckpointId = newState == E_PlayerLifeState::Restrained ? checkpointId : FGuid();
    // 3.5 / 3.6 / 4.5: Downed, Restrained, Arriving (and Dead until the respawn) grant Player.State.Incapacitated:
    // no combat ability, no crouch, no damage (R03 3.7), no interaction except the escape (B18 3.5).
    setIncapacitatedTag(newState != E_PlayerLifeState::Healthy, holdsStateTag);
    applyMovementLock();
    CHECKPOINT_LOG(Log, this, "%s life state %s -> %s", *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(previous), *UEnum::GetValueAsString(newState));
    if(previous != newState){
        raiseTransitionMessage(previous, newState);   // the host is a machine too
        onLifeStateChanged.Broadcast(previous, newState);
    }
}

void UPlayerLifeComponent::grantTemporaryImmunity(float seconds){
    UWorld* world = GetWorld();
    if(world == nullptr || seconds <= 0.0f){
        return;
    }
    setIncapacitatedTag(true, holdsImmunityTag);
    world->GetTimerManager().SetTimer(immunityTimer, FTimerDelegate::CreateWeakLambda(this, [this](){
        setIncapacitatedTag(false, holdsImmunityTag);
    }), seconds, false);
}

void UPlayerLifeComponent::OnRep_lifeState(E_PlayerLifeState previousState){
    raiseTransitionMessage(previousState, lifeState);
    onLifeStateChanged.Broadcast(previousState, lifeState);
}

template<typename MessageType>
void UPlayerLifeComponent::broadcastLocal(const FGameplayTag& channel, const MessageType& message) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;   // never HasInstance without a world (the integration crash)
    }
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}

void UPlayerLifeComponent::raiseTransitionMessage(E_PlayerLifeState previousState, E_PlayerLifeState newState) const{
    APlayerState* player = Cast<APlayerState>(GetOwner());
    FS_CheckpointLifeMessage message;
    message.player = player;
    message.pawn = player != nullptr ? player->GetPawn() : nullptr;
    message.otherActor = lastOtherActor;
    message.checkpointId = restrainedCheckpointId;
    if(newState == E_PlayerLifeState::Downed){
        broadcastLocal(T_Checkpoint_PlayerDowned, message);
    }else if(newState == E_PlayerLifeState::Restrained){
        broadcastLocal(T_Checkpoint_PlayerRestrained, message);
    }else if(newState == E_PlayerLifeState::Healthy && previousState == E_PlayerLifeState::Downed){
        broadcastLocal(T_Checkpoint_PlayerRevived, message);
    }else if(newState == E_PlayerLifeState::Healthy && previousState == E_PlayerLifeState::Restrained){
        broadcastLocal(T_Checkpoint_EscapeCompleted, message);
    }
}

void UPlayerLifeComponent::clientRespawnResolved_Implementation(const FS_DeathResolutionResult& result){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        return;   // the host's own player: the host already raised it (no message twice)
    }
    FS_RespawnResolvedMessage message;
    message.player = Cast<APlayerState>(GetOwner());
    message.result = result;
    broadcastLocal(T_Checkpoint_RespawnResolved, message);
}

void UPlayerLifeComponent::clientVibeSequenceStarted_Implementation(FGameplayTag vibeTag){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        return;
    }
    FS_VibeSequenceMessage message;
    message.player = Cast<APlayerState>(GetOwner());
    message.vibeTag = vibeTag;
    broadcastLocal(T_Checkpoint_VibeSequenceStarted, message);
}

void UPlayerLifeComponent::clientDeathBagSpawned_Implementation(FGuid bagId, FGuid ownerCharacterId, FVector_NetQuantize10 location){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        return;
    }
    FS_DeathBagSpawnedMessage message;
    message.bagId = bagId;
    message.ownerCharacterId = ownerCharacterId;
    message.location = location;
    broadcastLocal(T_Checkpoint_DeathBagSpawned, message);
}

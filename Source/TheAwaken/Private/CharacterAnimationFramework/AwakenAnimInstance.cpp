#include "CharacterAnimationFramework/AwakenAnimInstance.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/CharacterAnimationLog.h"
#include "CharacterAnimationFramework/DA_ClimbAnimSet.h"
#include "CharacterAnimationFramework/DA_ClimbKind.h"
#include "CharacterAnimationFramework/DA_ContextMontageMapping.h"
#include "CharacterAnimationFramework/DA_WeaponAnimSet.h"
#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CharacterAnimationFramework/03Interfaces/BPI_LookTargetSource.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CombatFramework/CombatComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "InteractionCoreFramework/01Structs/S_InteractionCoreFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "Animation/AnimMontage.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"

void UAwakenAnimInstance::NativeInitializeAnimation(){
    Super::NativeInitializeAnimation();
    const ACharacter* character = Cast<ACharacter>(TryGetPawnOwner());
    if(character == nullptr){
        return;
    }
    movement = Cast<UAwakenMovementComponent>(character->GetCharacterMovement());
    if(movement.IsValid()){
        stateHandle = movement->onStateChanged.AddUObject(this, &UAwakenAnimInstance::handleStateChanged);
        locomotionState = movement->getLocomotionState();
    }
    if(UHeldItemComponent* held = character->FindComponentByClass<UHeldItemComponent>()){
        held->onHeldItemChanged.AddUniqueDynamic(this, &UAwakenAnimInstance::onHeldItemChanged);   // dynamic: AddDynamic (problem 39)
    }
    combat = character->FindComponentByClass<UCombatComponent>();
    cachedCarry = character->FindComponentByClass<UCarryComponent>();   // FIX-11
    hasLookTargetSource = character->GetClass()->ImplementsInterface(UBPI_LookTargetSource::StaticClass());
    if(combat.IsValid()){
        combat->onAttackStarted.AddUniqueDynamic(this, &UAwakenAnimInstance::onAttackStarted);   // the owner's attack montage
    }
    UWorld* world = GetWorld();
    if(world != nullptr && world->IsGameWorld() && UGameplayMessageSubsystem::HasInstance(world)){
        if(UMessageFanOutSubsystem* fanOut = UMessageFanOutSubsystem::get(world)){
            // FIX-9 / OPT-CEV-001: the instigator is resolved ONCE per event (UCosmeticEventSubsystem's id cache), then only this
            // pawn's instance runs. Before, every anim instance built and compared an id for every event.
            const FS_FanOutKey self = FS_FanOutKey::ofObject(character);
            TWeakObjectPtr<UWorld> weakWorld(world);
            fanOutHandles.Add(fanOut->listen<FS_CosmeticEvent>(T_Cosmetic_Received.GetTag(), self, this, &UAwakenAnimInstance::onCosmeticReceived,
                [weakWorld](const FS_CosmeticEvent& event){
                    const UCosmeticEventSubsystem* cosmetic = weakWorld.IsValid() ? UCosmeticEventSubsystem::get(weakWorld.Get()) : nullptr;
                    return FS_FanOutKey::ofObject(cosmetic != nullptr ? cosmetic->findInstigatorActor(event) : nullptr);
                }));
            auto holdKey = [](const FS_InteractionHoldMessage& message){ return FS_FanOutKey::ofObject(message.player); };
            fanOutHandles.Add(fanOut->listen<FS_InteractionHoldMessage>(T_Interaction_HoldStarted.GetTag(), self, this, &UAwakenAnimInstance::onHoldMessage, holdKey));
            fanOutHandles.Add(fanOut->listen<FS_InteractionHoldMessage>(T_Interaction_HoldCancelled.GetTag(), self, this, &UAwakenAnimInstance::onHoldMessage, holdKey));
        }
        subscribeContextMontages();
    }
    refreshWeaponSet();
}

void UAwakenAnimInstance::NativeUninitializeAnimation(){
    if(movement.IsValid()){
        movement->onStateChanged.Remove(stateHandle);
    }
    for(FGameplayMessageListenerHandle& handle : listenerHandles){
        handle.Unregister();
    }
    listenerHandles.Reset();
    for(FAwakenFanOutHandle& handle : fanOutHandles){
        handle.Unregister();
    }
    fanOutHandles.Reset();
    Super::NativeUninitializeAnimation();
}

void UAwakenAnimInstance::NativeUpdateAnimation(float deltaSeconds){
    Super::NativeUpdateAnimation(deltaSeconds);
    const UAwakenMovementComponent* move = movement.Get();
    const APawn* pawn = TryGetPawnOwner();
    updateLookTarget(pawn, deltaSeconds);
    if(move == nullptr || pawn == nullptr){
        return;
    }
    // Continuous values only; every decision arrived as state (Step 12 item 1).
    groundSpeed = move->Velocity.Size2D();
    const FRotator bodyRotation = pawn->GetActorRotation();
    moveDirection = groundSpeed > 1.0f ? FRotator::NormalizeAxis(move->Velocity.Rotation().Yaw - bodyRotation.Yaw) : 0.0f;
    yawRate = deltaSeconds > KINDA_SMALL_NUMBER ? FRotator::NormalizeAxis(bodyRotation.Yaw - lastBodyYaw) / deltaSeconds : 0.0f;
    lastBodyYaw = bodyRotation.Yaw;
    lookYawOffset = move->getLookYawOffset();
    climbAlpha = move->getClimbAlpha();
    isStruggling = move->getIsStrugglingInCurrent();
    chargeFraction = combat.IsValid() && combat->isCharging() ? combat->getChargeFraction() : 0.0f;
    const UCarryComponent* carry = cachedCarry.Get();
    isCarrying = carry != nullptr && carry->isCarryActive();
    lifeState = UPlayerLifeComponent::getLifeStateOf(pawn->GetPlayerState());
    const FGameplayTag climbKind = move->getClimbKind();
    if(climbKind.IsValid() && (climbKind != lastClimbKind || climbSet == nullptr)){
        refreshClimbSet();   // OPT-ANI-003: only when the kind changes (or the set is still missing)
    }
    lastClimbKind = climbKind;
    climbPlayRate = computeClimbPlayRate();
    if(isWaitingForMount && climbSet != nullptr && locomotionState == E_LocomotionState::Climb){
        // The state change came before the kind (another machine): play the mount from the first update that has both.
        isWaitingForMount = false;
        playMontage(climbAlpha >= 0.5f ? climbSet->mountTop.LoadSynchronous() : climbSet->mountBottom.LoadSynchronous());
    }
}

void UAwakenAnimInstance::updateLookTarget(const APawn* pawn, float deltaSeconds){
    const AActor* target = nullptr;
    if(pawn != nullptr && hasLookTargetSource){
        target = IBPI_LookTargetSource::Execute_getLookTarget(pawn);
    }
    float wantedAlpha = 0.0f;
    if(target != nullptr){
        const FVector eyes = pawn->GetActorLocation() + FVector(0.0f, 0.0f, pawn->BaseEyeHeight);
        const FRotator toTarget = (target->GetActorLocation() - eyes).Rotation();
        const float yaw = FRotator::NormalizeAxis(toTarget.Yaw - pawn->GetActorRotation().Yaw);
        if(FMath::Abs(yaw) <= lookTargetYawLimitDegrees + 30.0f){   // far behind: do not twist, let the aim offset fade out
            lookTargetYaw = FMath::Clamp(yaw, -lookTargetYawLimitDegrees, lookTargetYawLimitDegrees);
            lookTargetPitch = FMath::Clamp(FRotator::NormalizeAxis(toTarget.Pitch), -45.0f, 45.0f);
            wantedAlpha = 1.0f;
        }
    }
    lookTargetAlpha = FMath::FInterpTo(lookTargetAlpha, wantedAlpha, deltaSeconds, lookTargetBlendSpeed);
}

void UAwakenAnimInstance::refreshClimbSet(){
    const UAwakenMovementComponent* move = movement.Get();
    const UDA_ClimbKind* kind = move != nullptr ? UCharacterAnimationSettings::findClimbKind(move->getClimbKind()) : nullptr;
    UDA_ClimbAnimSet* set = kind != nullptr ? kind->animSet.LoadSynchronous() : nullptr;
    if(set != nullptr){
        climbSet = set;   // kept after the climb ends until the dismount has started
    }
}

float UAwakenAnimInstance::computeClimbPlayRate() const{
    const UAwakenMovementComponent* move = movement.Get();
    if(climbSet == nullptr || move == nullptr){
        return 1.0f;
    }
    // The loops follow the actual speed, so hands and feet do not slide.
    const float actual = move->Velocity.Z;
    const float authored = actual >= 0.0f ? climbSet->authoredSpeedUp : climbSet->authoredSpeedDown;
    return authored > KINDA_SMALL_NUMBER ? FMath::Abs(actual) / authored : 1.0f;
}

void UAwakenAnimInstance::handleStateChanged(E_LocomotionState oldState, E_LocomotionState newState){
    locomotionState = newState;
    const UAwakenMovementComponent* move = movement.Get();
    if(move == nullptr){
        return;
    }
    const bool isHighEnd = move->getClimbAlpha() >= 0.5f;
    if(newState == E_LocomotionState::Climb){
        refreshClimbSet();
        if(climbSet == nullptr){
            isWaitingForMount = true;
            return;
        }
        playMontage(isHighEnd ? climbSet->mountTop.LoadSynchronous() : climbSet->mountBottom.LoadSynchronous());
    }else if(oldState == E_LocomotionState::Climb && climbSet != nullptr){
        // Into the air (Jumped, Hit, PieceLost, HealthZero): nothing plays, the character simply falls (3.17).
        if(newState != E_LocomotionState::Jump){
            playMontage(isHighEnd ? climbSet->dismountTop.LoadSynchronous() : climbSet->dismountBottom.LoadSynchronous());
        }
        climbSet = nullptr;
    }
}

void UAwakenAnimInstance::onHeldItemChanged(){
    refreshWeaponSet();
}

void UAwakenAnimInstance::refreshWeaponSet(){
    const APawn* pawn = TryGetPawnOwner();
    const UHeldItemComponent* held = pawn != nullptr ? pawn->FindComponentByClass<UHeldItemComponent>() : nullptr;
    const UDA_ItemDefinition* definition = held != nullptr ? held->getHeldDefinition() : nullptr;
    // Nothing wielded, or not a weapon, resolves to Unarmed, which is a Melee weapon (R01 3.10).
    const E_WeaponType resolved = (definition == nullptr || definition->weaponType == E_WeaponType::None) ? E_WeaponType::Melee : definition->weaponType;
    if(resolved == weaponType && weaponSet != nullptr){
        return;
    }
    weaponType = resolved;
    weaponSet = const_cast<UDA_WeaponAnimSet*>(UCharacterAnimationSettings::findWeaponAnimSet(resolved));
    if(weaponSet != nullptr){
        if(UClass* layer = weaponSet->animLayer.LoadSynchronous()){
            LinkAnimClassLayers(layer);   // sets are keyed by weapon type, not by item (3.2)
        }
    }
}

void UAwakenAnimInstance::onAttackStarted(E_WeaponType attackWeaponType){
    const UDA_WeaponAnimSet* set = UCharacterAnimationSettings::findWeaponAnimSet(attackWeaponType);
    if(set != nullptr && set->attackMontages.Num() > 0){
        playMontage(set->attackMontages[FMath::RandRange(0, set->attackMontages.Num() - 1)].LoadSynchronous());
    }
}

void UAwakenAnimInstance::onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event){
    const APawn* pawn = TryGetPawnOwner();
    if(pawn == nullptr || event.instigator != UCosmeticEventSubsystem::makeInstigatorId(pawn)){
        return;
    }
    // Other machines: a shot and a weapon break come through the cosmetic channel (Doc B21). The owner plays its own from Combat.
    if(!pawn->IsLocallyControlled() && weaponSet != nullptr){
        if(event.eventTag == T_Cosmetic_Event_Combat_Shot){
            playMontage(weaponSet->shotMontage.LoadSynchronous());
        }else if(event.eventTag == T_Cosmetic_Event_Combat_WeaponBroke){
            playMontage(weaponSet->breakMontage.LoadSynchronous());
        }else if(event.eventTag == T_Cosmetic_Event_Combat_Swing){
            onAttackStarted(E_WeaponType::Melee);   // R03 v1.4: the same random attack montage the owner played
        }
    }
    if(contextMapping != nullptr){
        for(const FS_ContextMontageRow& row : contextMapping->rows){
            if(row.sourceMessageTag == T_Cosmetic_Received && row.matchEventTag == event.eventTag && (row.playOnAllMachines || pawn->IsLocallyControlled())){
                playMontage(row.montage.LoadSynchronous());
            }
        }
    }
}

void UAwakenAnimInstance::onHoldMessage(FGameplayTag channel, const FS_InteractionHoldMessage& message){
    const APawn* pawn = TryGetPawnOwner();
    if(pawn == nullptr || message.player != pawn || contextMapping == nullptr){
        return;
    }
    // A hold row matches the target's own interaction tag (Interaction.Harvest, Interaction.Escape, ...).
    const FGameplayTag interactionTag = (message.target != nullptr && message.target->Implements<UBPI_Interactable>()) ? IBPI_Interactable::Execute_getInteractionTag(message.target) : FGameplayTag();
    for(const FS_ContextMontageRow& row : contextMapping->rows){
        if(row.matchEventTag.IsValid() && row.matchEventTag != interactionTag){
            continue;
        }
        UAnimMontage* montage = row.montage.LoadSynchronous();
        if(row.sourceMessageTag == channel){
            playMontage(montage);
        }else if(row.stopMessageTag == channel && montage != nullptr){
            Montage_Stop(0.2f, montage);
        }
    }
}

void UAwakenAnimInstance::subscribeContextMontages(){
    contextMapping = const_cast<UDA_ContextMontageMapping*>(UCharacterAnimationSettings::get()->loadContextMontageMapping());
    if(contextMapping == nullptr){
        return;
    }
    for(const FS_ContextMontageRow& row : contextMapping->rows){
        const bool isSupported = row.sourceMessageTag == T_Cosmetic_Received || row.sourceMessageTag == T_Interaction_HoldStarted || row.sourceMessageTag == T_Interaction_HoldCancelled;
        if(!isSupported){
            // The message router has no untyped listener for us: only payloads R07 knows can start a montage (deviation).
            CHARACTER_LOG(Warning, GetOwningActor(), "context montage row for %s is not supported yet (only Cosmetic.Received and Interaction.Hold*)", *row.sourceMessageTag.ToString());
        }
    }
}

void UAwakenAnimInstance::playAbilityCue(const FGameplayTag& cueTag, bool isActive){
    if(weaponSet == nullptr){
        return;
    }
    UAnimMontage* montage = nullptr;
    if(cueTag.MatchesTagExact(T_GameplayCue_Action_Reload)){
        montage = weaponSet->reloadMontage.LoadSynchronous();
    }else if(cueTag.MatchesTagExact(T_GameplayCue_Action_WeaponCharge)){
        montage = weaponSet->drawMontage.LoadSynchronous();
    }
    if(montage == nullptr){
        return;   // Dodge and Block are driven by the locomotion state and the upper-body layer in the graph
    }
    if(isActive){
        playMontage(montage);
    }else{
        Montage_Stop(0.2f, montage);
    }
}

void UAwakenAnimInstance::playMontage(UAnimMontage* montage){
    if(montage != nullptr){
        Montage_Play(montage);
    }
}

void UAwakenAnimInstance::playLocalMontage(UAnimMontage* montage){
    const APawn* pawn = TryGetPawnOwner();
    if(montage == nullptr || pawn == nullptr || !pawn->IsLocallyControlled()){
        return;   // never started for a remote copy
    }
    Montage_Play(montage);   // not replicated
}

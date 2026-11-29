// Private/InteractionFrameworkExtension/Testing/TestExtensionInteractables.cpp (TEMPORARY, TEST ONLY)
#include "InteractionFrameworkExtension/Testing/TestExtensionInteractables.h"
#include "InteractionFrameworkExtension/InteractionExtension.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "InteractionCoreFramework/InteractionLockComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Net/UnrealNetwork.h"

// ---- Toggle ----

ATestToggle::ATestToggle(){
    toggleTag = T_Interaction_Door;
}

void ATestToggle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    // COND_None: every player must see the state, and a late joiner receives it (Doc02 8).
    DOREPLIFETIME(ATestToggle, isActive);
}

FGameplayTag ATestToggle::getInteractionTag_Implementation() const{
    return toggleTag.IsValid() ? toggleTag : T_Interaction_Door.GetTag();
}

E_InteractionKind ATestToggle::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

E_InteractionLockPolicy ATestToggle::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;
}

bool ATestToggle::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(!Super::canInteract_Implementation(instigator, failReason)){
        return false;
    }
    // A one-way object that has changed offers no prompt (B11 3.2).
    if(isOneWay && isActive){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return true;
}

void ATestToggle::interact_Implementation(AActor* instigator){
    // The Core never calls the Toggle interface: the object's own interact does (Press kind).
    FGameplayTag failReason;
    if(!IBPI_InteractableToggle::Execute_requestToggle(this, instigator, failReason)){
        UE_LOG(LogAwakenInteraction, Log, TEXT("TEST %s refused toggle: %s"), *GetNameSafe(this), *failReason.ToString());
    }
}

bool ATestToggle::getCurrentState_Implementation() const{
    return isActive;
}

bool ATestToggle::requestToggle_Implementation(AActor* instigator, FGameplayTag& failReason){
    if(!HasAuthority() || (isOneWay && isActive)){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    // Every check is done: apply last (Doc02 6).
    applyState(!isActive, instigator);
    return true;
}

void ATestToggle::applyState(bool newState, AActor* instigator){
    isActive = newState;
    // Unreal does not run an OnRep on the machine that sets the value, so the host calls it by hand. Clients get it from replication.
    OnRep_isActive();
    const FGameplayTag cosmeticTag = getInteractionTag_Implementation() == T_Interaction_Door ? T_Cosmetic_Event_Interaction_Door.GetTag() : T_Cosmetic_Event_Interaction_ToggleChanged.GetTag();
    FInteractionExtension::raiseToggleCosmetic(this, instigator, cosmeticTag, newState);
}

void ATestToggle::OnRep_isActive(){
    // Local message on every machine, raised from replicated state (B11 4). An empty id: this test actor has no stable id.
    FInteractionExtension::raiseToggleChanged(this, FGuid(), isActive);
}

// ---- Grab ----

ATestGrabbable::ATestGrabbable(){
    lock = CreateDefaultSubobject<UInteractionLockComponent>(TEXT("InteractionLock"));
    // Tick only while held (Doc02 5): enabled in beginGrab, disabled in endGrab.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    // The host simulates, clients receive the replicated position (Doc02 19.7). The UE5 setter is SetReplicateMovement: verify against 5.8.
    SetReplicateMovement(true);
}

FGameplayTag ATestGrabbable::getInteractionTag_Implementation() const{
    return T_Interaction_Furniture;
}

E_InteractionKind ATestGrabbable::getInteractionKind_Implementation() const{
    return E_InteractionKind::Grab;
}

E_InteractionLockPolicy ATestGrabbable::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::Exclusive;
}

void ATestGrabbable::beginGrab_Implementation(AActor* instigator){
    targetLocation = GetActorLocation();
    isHeld = true;
    SetActorTickEnabled(true);
    UE_LOG(LogAwakenInteraction, Log, TEXT("TEST %s grabbed by %s"), *GetNameSafe(this), *GetNameSafe(instigator));
}

void ATestGrabbable::updateGrabPosition_Implementation(const FVector& newLocation){
    targetLocation = newLocation;
}

void ATestGrabbable::endGrab_Implementation(){
    isHeld = false;
    SetActorTickEnabled(false);
    ++grabEndings;
    // A real piece writes its record transform and re-checks support here (Doc B01 3.6, Index A103 S4-F21).
    UE_LOG(LogAwakenInteraction, Log, TEXT("TEST %s released (ending %d)"), *GetNameSafe(this), grabEndings);
}

void ATestGrabbable::Tick(float deltaSeconds){
    Super::Tick(deltaSeconds);
    if(!HasAuthority() || !isHeld){
        return;
    }
    // Chase the target; never teleport to it (B11 3.3). A real piece also sweeps so it cannot be pushed through a wall.
    SetActorLocation(FMath::VInterpConstantTo(GetActorLocation(), targetLocation, deltaSeconds, followSpeed));
}

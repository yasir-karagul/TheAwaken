#include "CheckpointRespawnFramework/DeathBagActor.h"
#include "GameFrameworkClassTable/AwakenNetRestComponent.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

namespace{
    FGuid characterIdOf(const AActor* actor){
        const APawn* pawn = Cast<APawn>(actor);
        const APlayerState* player = pawn != nullptr ? pawn->GetPlayerState() : Cast<APlayerState>(actor);
        const UPlayerInventoryComponent* inventory = player != nullptr ? UPlayerInventoryComponent::findFor(player) : nullptr;
        return inventory != nullptr ? inventory->getCharacterId() : FGuid();
    }
}

ADeathBagActor::ADeathBagActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicatingMovement(true);   // a settle moves it (rare); the place replicates (§11)
    mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(mesh);
    // Static (S2-F17): no physics. Focusable by Doc B18 (interactionChannel), blocks nothing else.
    mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    mesh->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);   // "interactables must OVERLAP it" (DA_InteractionSettings)
    netRest = CreateDefaultSubobject<UAwakenNetRestComponent>(TEXT("NetRest"));
}

void ADeathBagActor::BeginPlay(){
    Super::BeginPlay();
    if(HasAuthority()){
        // FIX-4 / OPT-CHK-001: a bag only moves when resettled (rare), so it sleeps from the start (D2).
        const UDA_CheckpointRules* rules = UDA_CheckpointRules::get();
        netRest->configure(rules != nullptr ? rules->bagRestMode : E_NetRestMode::Sleep, 10.0f, rules != nullptr ? rules->bagLowRateHz : 2.0f,
            rules != nullptr ? rules->bagCullDistanceCm : 0.0f, false);
        netRest->notifyRested();
    }
}

void ADeathBagActor::wakeAndMove(const FVector& newLocation){
    netRest->notifyMoving();
    SetActorLocation(newLocation);
    netRest->notifyRested();   // the new place goes out, then it sleeps again
}

void ADeathBagActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ADeathBagActor, bagId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ADeathBagActor, ownerCharacterId, COND_InitialOnly);
}

void ADeathBagActor::setup(const FGuid& newBagId, const FGuid& newOwnerCharacterId){
    bagId = newBagId;
    ownerCharacterId = newOwnerCharacterId;
}

FGuid ADeathBagActor::getBagId() const{
    return bagId;
}

FGuid ADeathBagActor::getOwnerCharacterId() const{
    return ownerCharacterId;
}

bool ADeathBagActor::isOwnedBy(const AActor* instigator) const{
    const FGuid characterId = characterIdOf(instigator);
    return characterId.IsValid() && characterId == ownerCharacterId;   // a bag belongs to a CHARACTER (A93, EX7)
}

bool ADeathBagActor::isOwnedByLocalPlayer() const{
    const UWorld* world = GetWorld();
    const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
    return controller != nullptr && isOwnedBy(controller->PlayerState);
}

FGameplayTag ADeathBagActor::getInteractionTag_Implementation() const{
    return T_Interaction_WorldObject;   // B11's generic pick-up tag (Appendix C: a dedicated tag if B11 wants one)
}

E_InteractionKind ADeathBagActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;   // "by holding the interact key" (Q1-Q21)
}

bool ADeathBagActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(!isOwnedBy(instigator)){
        failReason = T_Checkpoint_FailReason_NotOwner;
        return false;
    }
    return true;
}

FS_InteractionPrompt ADeathBagActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Checkpoint.Prompt.PickUpBag");   // a text key (R10 3.3)
    prompt.isHold = true;
    return prompt;
}

void ADeathBagActor::interact_Implementation(AActor* instigator){
    // A Hold object completes through onActivationComplete.
}

E_InteractionLockPolicy ADeathBagActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // only one character can ever hold it
}

bool ADeathBagActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ADeathBagActor::getInteractionPriority_Implementation() const{
    return 50;
}

bool ADeathBagActor::isInteractableBy_Implementation(AActor* instigator) const{
    return isOwnedBy(instigator);   // no prompt for anybody else (4.3, Doc B18)
}

float ADeathBagActor::getHoldDuration_Implementation(AActor* instigator) const{
    return UDA_CheckpointRules::get()->bagPickupHoldSeconds;
}

bool ADeathBagActor::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return canInteract_Implementation(instigator, failReason);
}

void ADeathBagActor::onActivationComplete_Implementation(AActor* instigator){
    const APawn* pawn = Cast<APawn>(instigator);
    APlayerState* player = pawn != nullptr ? pawn->GetPlayerState() : nullptr;
    if(player == nullptr || !HasAuthority()){
        return;
    }
    // R01 does the whole recovery atomically (inventory, gear re-equipped in its slots, hotbar), then calls deleteBag,
    // which destroys this actor. A lethal hit in the same step cancelled the hold before this (Q-S2-03).
    const FS_InventoryResult result = UBFL_InventoryBag::reattachBag(player, bagId);
    if(!result.succeeded()){
        CHECKPOINT_LOG(Warning, this, "Bag %s pick-up refused: %s", *bagId.ToString(), *result.failReason.ToString());
    }
}

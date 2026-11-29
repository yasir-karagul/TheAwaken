#include "CheckpointRespawnFramework/CheckpointActor.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "CheckpointRespawnFramework/DA_CheckpointVibeDefinition.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

ACheckpointActor::ACheckpointActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = false;   // static content: every machine loads it from the level
    escapeTarget = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EscapeTarget"));
    SetRootComponent(escapeTarget);
    // Focusable by Doc B18's sweep (DA_InteractionSettings::interactionChannel, ECC_GameTraceChannel1 by default), blocks nothing.
    escapeTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    escapeTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
    escapeTarget->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);   // "interactables must OVERLAP it" (DA_InteractionSettings)
}

#if WITH_EDITOR
void ACheckpointActor::PostActorCreated(){
    Super::PostActorCreated();
    if(!checkpointId.IsValid()){
        checkpointId = FGuid::NewGuid();
    }
}

void ACheckpointActor::PostEditImport(){
    Super::PostEditImport();
    checkpointId = FGuid::NewGuid();   // a pasted or duplicated checkpoint is a new checkpoint
}
#endif

void ACheckpointActor::BeginPlay(){
    Super::BeginPlay();
    if(UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this)){
        checkpoints->registerCheckpointActor(this);   // CD6: fills in a map that has no list
    }
}

void ACheckpointActor::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this)){
        checkpoints->unregisterCheckpointActor(this);   // the record stays (3.6): only the view goes
    }
    Super::EndPlay(endPlayReason);
}

FS_CheckpointRecord ACheckpointActor::makeRecord() const{
    FS_CheckpointRecord record;
    record.checkpointId = checkpointId;
    record.checkpointType = checkpointType;
    record.transform = GetActorTransform();
    record.dungeonId = dungeonId;
    record.vibe = vibe;
    record.zoneId = zoneId;
    record.isGameStartCheckpoint = isGameStartCheckpoint;
    record.placementOrder = placementOrder;
    return record;
}

bool ACheckpointActor::isRestrainedHere(const AActor* instigator) const{
    const APawn* pawn = Cast<APawn>(instigator);
    const UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(pawn != nullptr ? pawn->GetPlayerState() : nullptr);
    return life != nullptr && life->getLifeState() == E_PlayerLifeState::Restrained && life->getRestrainedCheckpointId() == checkpointId;
}

FGameplayTag ACheckpointActor::getInteractionTag_Implementation() const{
    return T_Interaction_Escape;   // exempt from the Incapacitated block (Doc B18 3.5)
}

E_InteractionKind ACheckpointActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;   // a HOLD, letting go keeps no progress (4.5, S2-F08)
}

bool ACheckpointActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(!isRestrainedHere(instigator)){
        failReason = T_Checkpoint_FailReason_NotRestrainedHere;
        return false;
    }
    return true;
}

FS_InteractionPrompt ACheckpointActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Checkpoint.Prompt.Escape");   // a text key (R10 3.3); E is the designer's example key
    prompt.isHold = true;
    return prompt;
}

void ACheckpointActor::interact_Implementation(AActor* instigator){
    // A Hold object completes through onActivationComplete.
}

E_InteractionLockPolicy ACheckpointActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // several players may be tied at one checkpoint; each escapes for themselves
}

bool ACheckpointActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;   // "AI aware of the escape, if wanted" (§9): a later choice; B12 can listen to Checkpoint.EscapeCompleted
}

int32 ACheckpointActor::getInteractionPriority_Implementation() const{
    return 100;   // the only thing a Restrained player can do
}

bool ACheckpointActor::isInteractableBy_Implementation(AActor* instigator) const{
    return isRestrainedHere(instigator);   // invisible to everybody else
}

float ACheckpointActor::getHoldDuration_Implementation(AActor* instigator) const{
    const UDA_CheckpointVibeDefinition* definition = vibe.LoadSynchronous();
    return definition != nullptr ? definition->escapeHoldSeconds : 3.0f;   // designer-confirmed 3 s
}

bool ACheckpointActor::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return canInteract_Implementation(instigator, failReason);
}

void ACheckpointActor::onActivationComplete_Implementation(AActor* instigator){
    const APawn* pawn = Cast<APawn>(instigator);
    UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(pawn != nullptr ? pawn->GetPlayerState() : nullptr);
    if(life != nullptr && isRestrainedHere(instigator)){
        life->setLifeState(E_PlayerLifeState::Healthy);   // 4.5: Healthy again; Checkpoint.EscapeCompleted on every machine
    }
}

// Private/DialogueFramework/Testing/DialogueTestNpc.cpp (TEMPORARY, TEST ONLY)
#include "DialogueFramework/Testing/DialogueTestNpc.h"
#include "DialogueFramework/DialogueComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerState.h"
#include "UObject/ConstructorHelpers.h"

ADialogueTestNpc::ADialogueTestNpc(){
    bReplicates = true;
    box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
    SetRootComponent(box);
    box->SetBoxExtent(FVector(50.0f, 50.0f, 90.0f));
    // The focus sweep finds interactables on the Interaction channel: overlap every channel explicitly (same as TestInteractables).
    box->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
    box->SetCollisionResponseToAllChannels(ECR_Overlap);

    cube = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cube"));
    cube->SetupAttachment(box);
    cube->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> cubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(cubeMesh.Succeeded()){
        cube->SetStaticMesh(cubeMesh.Object);
        cube->SetWorldScale3D(FVector(0.6f, 0.6f, 1.8f));
    }
}

void ADialogueTestNpc::PostActorCreated(){
    Super::PostActorCreated();
    if(!npcId.IsValid()){
        npcId = FGuid::NewGuid();
    }
}

#if WITH_EDITOR
void ADialogueTestNpc::PostEditImport(){
    Super::PostEditImport();
    npcId = FGuid::NewGuid();   // a pasted actor gets its own id
}
#endif

void ADialogueTestNpc::BeginPlay(){
    Super::BeginPlay();
    if(HasAuthority()){
        loadedTree = tree.LoadSynchronous();   // G12
    }
}

// ---- IBPI_Interactable ----

FGameplayTag ADialogueTestNpc::getInteractionTag_Implementation() const{
    return T_Interaction_WorldObject;   // PLACEHOLDER: R16/B18 own a real Interaction.Talk tag (Q8)
}

E_InteractionKind ADialogueTestNpc::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

// Check 6 of B18 (the object's own say). It runs on the client for the prompt and on the host for the request.
bool ADialogueTestNpc::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    const UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(instigator);
    if(dialogue == nullptr){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return dialogue->canStartDialogue(this, failReason);
}

FS_InteractionPrompt ADialogueTestNpc::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Interaction.Test.Verb");     // PLACEHOLDER keys, like the other test actors
    prompt.objectName = TEXT("Interaction.Test.Object");
    return prompt;
}

// Runs on the host only, after the six checks passed (B18). The Talk interaction is a press that calls startDialogue.
void ADialogueTestNpc::interact_Implementation(AActor* instigator){
    UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(instigator);
    if(dialogue != nullptr){
        dialogue->startDialogue(this);
    }
}

E_InteractionLockPolicy ADialogueTestNpc::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // the dialogue lock (Busy) is its own: B18's lock must not double it
}

bool ADialogueTestNpc::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ADialogueTestNpc::getInteractionPriority_Implementation() const{
    return 0;
}

bool ADialogueTestNpc::isInteractableBy_Implementation(AActor* instigator) const{
    return !tree.IsNull();   // no tree, no Talk option (R16 3.3)
}

// ---- IBPI_DialogueNpc ----

FGuid ADialogueTestNpc::getNpcId_Implementation() const{
    return npcId;
}

TSoftObjectPtr<UDA_DialogueTree> ADialogueTestNpc::getDialogueTree_Implementation() const{
    return tree;
}

bool ADialogueTestNpc::isNpcAlive_Implementation() const{
    return isAlive;
}

APlayerState* ADialogueTestNpc::getTalkingPlayer_Implementation() const{
    return HasAuthority() ? talkingPlayer.Get() : nullptr;
}

bool ADialogueTestNpc::tryTakeTalkLock_Implementation(APlayerState* player){
    if(!HasAuthority() || player == nullptr){
        return false;
    }
    if(talkingPlayer.IsValid() && talkingPlayer.Get() != player){
        return false;
    }
    talkingPlayer = player;
    return true;
}

void ADialogueTestNpc::releaseTalkLock_Implementation(APlayerState* player){
    if(talkingPlayer.Get() == player){
        talkingPlayer.Reset();
    }
}

void ADialogueTestNpc::killForTest(){
    isAlive = false;
    UDialogueComponent::endConversationOfNpc(this, E_DialogueEndReason::NPCDied);
}

#include "CharacterAnimationFramework/ClimbPointActor.h"
#include "GameFrameworkClassTable/AwakenNetWake.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/02Tags/T_CharacterAnimationFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"

AClimbPointActor::AClimbPointActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    USceneComponent* root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(root);
    bottomAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("BottomAnchor"));
    bottomAnchor->SetupAttachment(root);
    topAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("TopAnchor"));
    topAnchor->SetupAttachment(root);
    topAnchor->SetRelativeLocation(FVector(0.0f, 0.0f, 400.0f));
    visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
    visual->SetupAttachment(root);
    visual->SetCollisionProfileName(TEXT("BlockAllDynamic"));
}

void AClimbPointActor::OnConstruction(const FTransform& transform){
    Super::OnConstruction(transform);
    if(!climbPointId.IsValid()){
        climbPointId = FGuid::NewGuid();
    }
}

void AClimbPointActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AClimbPointActor, occupant);
}

FS_ClimbRoute AClimbPointActor::getClimbRoute_Implementation() const{
    FS_ClimbRoute route;
    route.bottomPoint = bottomAnchor->GetComponentLocation();
    route.topPoint = topAnchor->GetComponentLocation();
    // The climbing side is +X of the actor; the climber faces the route (toward -X).
    route.facing = -GetActorForwardVector();
    route.climbKind = climbKind;
    route.requiresUnlock = requiresUnlock;
    return route;
}

bool AClimbPointActor::isOccupied_Implementation() const{
    return occupant != nullptr;
}

void AClimbPointActor::setOccupant_Implementation(ACharacter* character){
    if(HasAuthority()){
        AwakenNet::wakeForWrite(this);   // FIX-5
        occupant = character;
    }
}

void AClimbPointActor::clearOccupant_Implementation(){
    if(HasAuthority()){
        AwakenNet::wakeForWrite(this);   // FIX-5
        occupant = nullptr;
    }
}

void AClimbPointActor::BeginPlay(){
    Super::BeginPlay();
    AwakenNet::goDormantSoon(this);   // FIX-4: a climb point only changes when someone mounts or leaves it
}

FGameplayTag AClimbPointActor::getInteractionTag_Implementation() const{
    return T_Interaction_Climb;
}

E_InteractionKind AClimbPointActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

bool AClimbPointActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return UAwakenMovementComponent::canClimbFor(const_cast<AClimbPointActor*>(this), instigator, failReason);
}

FS_InteractionPrompt AClimbPointActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Character.Prompt.Climb");   // a text key (R10 3.3), PLACEHOLDER
    return prompt;
}

void AClimbPointActor::interact_Implementation(AActor* instigator){
    UAwakenMovementComponent::handleClimbPress(this, instigator);
}

E_InteractionLockPolicy AClimbPointActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // one climber at a time is the climb gate's InUse, not a B18 lock
}

bool AClimbPointActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 AClimbPointActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool AClimbPointActor::isInteractableBy_Implementation(AActor* instigator) const{
    // PROPOSED (guide, 9.2 row 5): a locked free-climb surface shows no prompt at all.
    if(!requiresUnlock){
        return true;
    }
    const UProgressionComponent* progression = UProgressionComponent::findProgression(this);
    return progression != nullptr && progression->isUnlocked(T_Progression_Ability_Climbing);
}

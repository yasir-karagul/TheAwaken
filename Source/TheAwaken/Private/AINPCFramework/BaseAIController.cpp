// Private/AINPCFramework/BaseAIController.cpp
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/PerceptionComponent.h"
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AwarenessRegistry.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "Components/StateTreeAIComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "StateTree.h"

ABaseAIController::ABaseAIController(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    enginePerception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("EnginePerception"));
    SetPerceptionComponent(*enginePerception);
    stateTree = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTree"));
    stateTree->SetStartLogicAutomatically(false);   // started by startBehavior, after the profile is read
    BrainComponent = stateTree;
    awakenPerception = CreateDefaultSubobject<UPerceptionComponent>(TEXT("Perception"));
    memory = CreateDefaultSubobject<UAIMemoryComponent>(TEXT("Memory"));
    bWantsPlayerState = false;
    bStartAILogicOnPossess = false;
}

void ABaseAIController::OnPossess(APawn* inPawn){
    Super::OnPossess(inPawn);
    aiCharacter = Cast<ABaseAICharacter>(inPawn);   // runs before the pawn's BeginPlay: nothing is started here
}

void ABaseAIController::OnUnPossess(){
    stopBehavior(TEXT("Unpossessed"));
    if(aiCharacter != nullptr){
        if(UAwarenessRegistry* registry = UAwarenessRegistry::get(this)){
            registry->removeNpc(aiCharacter);
        }
    }
    aiCharacter = nullptr;
    Super::OnUnPossess();
}

void ABaseAIController::startBehavior(){
    const UDA_NPCProfile* profile = aiCharacter != nullptr ? aiCharacter->getProfile() : nullptr;
    if(behaviorStarted || profile == nullptr){
        return;
    }
    behaviorStarted = true;   // exactly once, even when the tree is missing (the senses still run)
    awakenPerception->configureFromProfile(*profile, *enginePerception);   // Step 6
    UStateTree* tree = profile->behaviorStateTree.LoadSynchronous();
    if(tree == nullptr){
        AI_LOG(Error, this, "%s: profile %s has no behaviorStateTree", *GetNameSafe(aiCharacter), *profile->GetName());
        return;
    }
    stateTree->SetStateTree(tree);
    stateTree->StartLogic();
    treeRunning = true;
    if(holdReasons.Num() > 0){
        stateTree->PauseLogic(TEXT("Hold"));   // a hold that arrived before the tree started
    }
    AI_LOG(Log, this, "%s: StateTree %s started", *GetNameSafe(aiCharacter), *tree->GetName());
}

void ABaseAIController::stopBehavior(const FString& reason){
    if(treeRunning){
        stateTree->StopLogic(reason);
        treeRunning = false;
    }
    if(memory != nullptr){
        memory->clearAwareness();
    }
}

ETeamAttitude::Type ABaseAIController::GetTeamAttitudeTowards(const AActor& other) const{
    const E_FactionRelationship relation = UAINPCLibrary::getRelation(GetPawn(), &other);
    if(UAINPCLibrary::isHostileRelation(relation)){
        return ETeamAttitude::Hostile;
    }
    if(UAINPCLibrary::isFriendlyRelation(relation)){
        return ETeamAttitude::Friendly;
    }
    return ETeamAttitude::Neutral;
}

// ---- the hold set (problems 37, 57) ----

void ABaseAIController::addHold(const FGameplayTag& reasonTag){
    if(!reasonTag.IsValid() || holdReasons.Contains(reasonTag)){
        return;
    }
    const bool wasHeld = holdReasons.Num() > 0;
    holdReasons.Add(reasonTag);
    if(!wasHeld){
        if(treeRunning){
            stateTree->PauseLogic(TEXT("Hold"));   // engine name (UBrainComponent); the only pause in B12
        }
        StopMovement();
        if(aiCharacter != nullptr){
            aiCharacter->setStateTag(T_AI_State_Frozen, true);
        }
    }
    if(aiCharacter != nullptr){
        aiCharacter->setStateTag(reasonTag, true);
    }
    // No movement, no damage while frozen by these three.
    if(reasonTag == T_AI_State_Frozen_Unattended || reasonTag == T_AI_State_Frozen_SleepSkip || reasonTag == T_AI_State_Frozen_Dev){
        if(aiCharacter != nullptr){
            if(UAbilitySystemComponent* asc = aiCharacter->GetAbilitySystemComponent()){
                asc->CancelAllAbilities();
            }
            if(aiCharacter->GetCharacterMovement() != nullptr){
                aiCharacter->GetCharacterMovement()->StopMovementImmediately();
                aiCharacter->GetCharacterMovement()->SetComponentTickEnabled(false);
            }
        }
    }
    AI_LOG(Log, this, "%s held (%s)", *GetNameSafe(aiCharacter), *reasonTag.ToString());
}

void ABaseAIController::removeHold(const FGameplayTag& reasonTag){
    if(holdReasons.Remove(reasonTag) == 0){
        return;
    }
    if(aiCharacter != nullptr){
        aiCharacter->setStateTag(reasonTag, false);
    }
    const bool stillFrozen = holdReasons.Contains(T_AI_State_Frozen_Unattended) || holdReasons.Contains(T_AI_State_Frozen_SleepSkip)
        || holdReasons.Contains(T_AI_State_Frozen_Dev);
    if(!stillFrozen && aiCharacter != nullptr && aiCharacter->GetCharacterMovement() != nullptr){
        aiCharacter->GetCharacterMovement()->SetComponentTickEnabled(true);
    }
    if(holdReasons.Num() == 0){
        if(treeRunning){
            stateTree->ResumeLogic(TEXT("Hold"));
        }
        if(aiCharacter != nullptr){
            aiCharacter->setStateTag(T_AI_State_Frozen, false);
        }
        sendEvent(T_AI_Event_Unfreeze);
    }
    AI_LOG(Log, this, "%s released (%s)", *GetNameSafe(aiCharacter), *reasonTag.ToString());
}

// ---- the StateTree ----

void ABaseAIController::sendEvent(const FGameplayTag& eventTag, FConstStructView payload){
    if(treeRunning && eventTag.IsValid()){
        stateTree->SendStateTreeEvent(eventTag, payload);
    }
}

void ABaseAIController::linkSubtree(const FGameplayTag& stateTag, const FStateTreeReference& subtree){
    if(!stateTag.IsValid() || !subtree.IsValid()){
        return;
    }
    // Overrides are accepted before the tree starts too; the linked state reads them when it is (re)entered.
    stateTree->AddLinkedStateTreeOverrides(stateTag, subtree);
}

void ABaseAIController::setTreeTickInterval(float seconds){
    stateTree->SetComponentTickInterval(FMath::Max(0.0f, seconds));
}

void ABaseAIController::replanPath(){
    UPathFollowingComponent* pathFollowing = GetPathFollowingComponent();
    if(pathFollowing != nullptr && pathFollowing->GetStatus() == EPathFollowingStatus::Moving){
        // Re-issuing the same move makes the path following plan again against the changed nav mesh.
        const FAIMoveRequest request(pathFollowing->GetCurrentTargetLocation());
        MoveTo(request);
    }
}

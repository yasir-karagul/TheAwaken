#include "CinematicFramework/CinematicRelayComponent.h"
#include "CinematicFramework/CinematicSubsystem.h"

#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

UCinematicRelayComponent::UCinematicRelayComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);   // a component RPC needs a replicated component
}

// _Implementation is the suffix Unreal generates, an exception to Doc02 20.1 that 20.5 allows.
void UCinematicRelayComponent::clientPlayScene_Implementation(FGameplayTag sceneTag, FGameplayTag sourceTag){
    APlayerController* controller = Cast<APlayerController>(GetOwner());
    UCinematicSubsystem* subsystem = UCinematicSubsystem::get(this);
    if(controller == nullptr || subsystem == nullptr){
        return;
    }
    // A joining client may not have its PlayerState yet (decision 20), so the controller is passed and the subsystem waits for the PlayerState.
    subsystem->playLocalScene(sceneTag, sourceTag, controller);
}

void UCinematicRelayComponent::clientStopScene_Implementation(){
    if(UCinematicSubsystem* subsystem = UCinematicSubsystem::get(this)){
        subsystem->stopLocalScene();
    }
}

void UCinematicRelayComponent::serverReportScenePlaying_Implementation(FGameplayTag sceneTag){
    const APlayerController* controller = Cast<APlayerController>(GetOwner());
    UCinematicSubsystem* subsystem = UCinematicSubsystem::get(this);
    if(controller == nullptr || subsystem == nullptr){
        return;
    }
    subsystem->handleClientPlaying(controller->PlayerState.Get(), sceneTag);
}

void UCinematicRelayComponent::serverReportSceneEnded_Implementation(FGameplayTag sceneTag, bool failed){
    const APlayerController* controller = Cast<APlayerController>(GetOwner());
    UCinematicSubsystem* subsystem = UCinematicSubsystem::get(this);
    if(controller == nullptr || subsystem == nullptr){
        return;
    }
    subsystem->handleClientReport(controller->PlayerState.Get(), sceneTag, failed);
}

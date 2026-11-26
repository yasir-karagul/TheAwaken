#include "GameFlowSaveSlotFramework/AwakenMainMenuGameMode.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

AAwakenMainMenuGameMode::AAwakenMainMenuGameMode(){
    DefaultPawnClass = nullptr;   // the menu has no body
}

void AAwakenMainMenuGameMode::BeginPlay(){
    Super::BeginPlay();
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    if(UGameFlowSubsystem* gameFlow = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr){
        gameFlow->notifyMainMenuReady();   // matters after returnToMainMenu or a failed load: the state stays Loading until the menu says it is up
    }
}

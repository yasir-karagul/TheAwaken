#include "GameFrameworkClassTable/DifficultyCarrierComponent.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/DifficultyLog.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UDifficultyCarrierComponent::UDifficultyCarrierComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UDifficultyCarrierComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION(UDifficultyCarrierComponent, initialized, COND_None);
    DOREPLIFETIME_CONDITION(UDifficultyCarrierComponent, difficulty, COND_None);
    DOREPLIFETIME_CONDITION(UDifficultyCarrierComponent, peacefulOptions, COND_None);
}

void UDifficultyCarrierComponent::BeginPlay(){
    Super::BeginPlay();

    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        initialized = true;   // G7: the host (and the offline player) always has its state
    }

    UDifficultySubsystem* subsystem = findSubsystem();
    if(subsystem == nullptr){
        UE_LOG(LogAwakenDifficulty, Error, TEXT("Difficulty carrier has no UDifficultySubsystem."));
        return;
    }

    subsystem->registerCarrier(this);

    if(GetOwner()->HasAuthority()){
        // The server (or the offline player) starts the carrier from the subsystem.
        // This also covers applyChosenDifficulty, which runs before any GameState exists.
        setState(subsystem->getDifficulty(), subsystem->getPeacefulOptions());
    }else{
        // A client takes whatever the host sent as the initial value: no message.
        hasInitialValue = true;
        pushToSubsystem(false);
    }
}

void UDifficultyCarrierComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    UDifficultySubsystem* subsystem = findSubsystem();
    if(subsystem != nullptr){
        subsystem->unregisterCarrier(this);
    }

    Super::EndPlay(endPlayReason);
}

E_Difficulty UDifficultyCarrierComponent::getDifficulty() const{
    return difficulty;
}

FS_PeacefulOptions UDifficultyCarrierComponent::getPeacefulOptions() const{
    return peacefulOptions;
}

void UDifficultyCarrierComponent::setState(E_Difficulty newDifficulty, const FS_PeacefulOptions& newPeacefulOptions){
    if(!GetOwner()->HasAuthority()){
        return;
    }

    difficulty = newDifficulty;
    peacefulOptions = newPeacefulOptions;
}

void UDifficultyCarrierComponent::OnRep_difficulty(){
    pushToSubsystem(hasInitialValue);
}

void UDifficultyCarrierComponent::OnRep_peacefulOptions(){
    pushToSubsystem(hasInitialValue);
}

UDifficultySubsystem* UDifficultyCarrierComponent::findSubsystem() const{
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UDifficultySubsystem>() : nullptr;
}

// Client only. Updates the local subsystem from the carrier. The subsystem raises
// Difficulty.Changed only when raiseMessage is true AND the difficulty really differs from
// what it held, so a join raises nothing and a host switch raises exactly one message
// even though both OnRep functions run.
void UDifficultyCarrierComponent::pushToSubsystem(bool raiseMessage){
    if(GetOwner() == nullptr || GetOwner()->HasAuthority()){
        return;
    }

    UDifficultySubsystem* subsystem = findSubsystem();
    if(subsystem == nullptr){
        return;
    }

    subsystem->receiveCarrierState(difficulty, peacefulOptions, raiseMessage);
}

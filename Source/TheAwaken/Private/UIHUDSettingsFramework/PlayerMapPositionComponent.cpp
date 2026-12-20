#include "UIHUDSettingsFramework/PlayerMapPositionComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

UPlayerMapPositionComponent::UPlayerMapPositionComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UPlayerMapPositionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UPlayerMapPositionComponent, mapLocation);
    DOREPLIFETIME(UPlayerMapPositionComponent, located);
}

void UPlayerMapPositionComponent::BeginPlay(){
    Super::BeginPlay();
    // Host only. A guest receives the value through replication.
    AActor* owner = GetOwner();
    if(owner != nullptr && owner->HasAuthority() && GetWorld() != nullptr){
        GetWorld()->GetTimerManager().SetTimer(updateHandle, this, &UPlayerMapPositionComponent::updateFromPawn, updateSeconds, true);
        updateFromPawn();
    }
}

void UPlayerMapPositionComponent::EndPlay(const EEndPlayReason::Type reason){
    if(GetWorld() != nullptr){
        GetWorld()->GetTimerManager().ClearTimer(updateHandle);
    }
    Super::EndPlay(reason);
}

void UPlayerMapPositionComponent::updateFromPawn(){
    const APlayerState* playerState = Cast<APlayerState>(GetOwner());
    const APawn* pawn = (playerState != nullptr) ? playerState->GetPawn() : nullptr;
    if(pawn == nullptr){
        return;
    }
    const FVector current = pawn->GetActorLocation();
    if(!located || FVector::DistSquared(current, mapLocation) >= FMath::Square(minMoveCentimeters)){
        mapLocation = current;
        located = true;
    }
}

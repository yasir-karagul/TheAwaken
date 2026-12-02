// Private/AINPCFramework/EnemyZoneCarrierComponent.cpp
#include "AINPCFramework/EnemyZoneCarrierComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

UEnemyZoneCarrierComponent::UEnemyZoneCarrierComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UEnemyZoneCarrierComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UEnemyZoneCarrierComponent, clearedZoneIds);   // COND_None
}

UEnemyZoneCarrierComponent* UEnemyZoneCarrierComponent::find(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    return gameState != nullptr ? gameState->FindComponentByClass<UEnemyZoneCarrierComponent>() : nullptr;
}

void UEnemyZoneCarrierComponent::setCleared(FName zoneId, bool isCleared){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority() || zoneId.IsNone()){
        return;
    }
    bool changed = false;
    if(isCleared && !clearedZoneIds.Contains(zoneId)){
        clearedZoneIds.Add(zoneId);
        changed = true;
    }else if(!isCleared){
        changed = clearedZoneIds.Remove(zoneId) > 0;
    }
    if(changed){
        onClearedZonesChanged.Broadcast();   // the listen-server host gets no OnRep
    }
}

void UEnemyZoneCarrierComponent::setAll(const TArray<FName>& zoneIds){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;
    }
    clearedZoneIds = zoneIds;
    onClearedZonesChanged.Broadcast();
}

void UEnemyZoneCarrierComponent::OnRep_clearedZoneIds(){
    onClearedZonesChanged.Broadcast();
}

// TEMPORARY STUBS: see CombatStubs.h for the owner of each.
#include "CombatFramework/Stubs/CombatStubs.h"
#include "CombatFramework/CombatLibrary.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

bool UStubCombatFaction::isFriendlyNpc_Implementation(AActor* actor){
    return actor != nullptr && actor->ActorHasTag(FName(TEXT("Awaken.FriendlyNpc")));
}

bool UStubCombatFaction::isEnemy_Implementation(AActor* actor){
    const APawn* pawn = Cast<APawn>(actor);
    return pawn != nullptr && pawn->GetPlayerState() == nullptr && !actor->ActorHasTag(FName(TEXT("Awaken.FriendlyNpc")));
}

void UStubCombatNoise::reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator){
    UE_LOG(LogAwakenCombat, Log, TEXT("hearing stimulus (stub, Doc B12 not registered): %s at %s, loudness %.2f, tag %s"), *GetNameSafe(instigator), *location.ToCompactString(), loudness, *noiseTag.ToString());
}

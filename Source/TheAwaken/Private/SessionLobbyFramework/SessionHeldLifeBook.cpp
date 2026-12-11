#include "SessionLobbyFramework/SessionHeldLifeBook.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformTime.h"

void USessionHeldLifeBook::noteLeave(const FString& id, const FS_HeldLifeState& lifeState, double holdSeconds){
    purgeExpired();
    FS_HeldLifeEntry entry;
    entry.lifeState = lifeState;
    entry.expiresAtRealTime = FPlatformTime::Seconds() + holdSeconds;
    entries.Add(USessionHandshakeSubsystem::normalizePeerId(id), entry);   // a newer leave of the same id replaces the old one
}

bool USessionHeldLifeBook::applyOnReturn(const FString& id, APlayerState* player){
    purgeExpired();
    FS_HeldLifeEntry entry;
    if(player == nullptr || !entries.RemoveAndCopyValue(USessionHandshakeSubsystem::normalizePeerId(id), entry)){
        return false;
    }
    UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(player);
    if(checkpoints == nullptr){
        UE_LOG(LogAwakenSession, Error, TEXT("Held life state of %s not applied: no Checkpoint subsystem."), *id);
        return false;
    }
    // The kept pawn's outcome wins: it is what happened after the capture (a revive, or the end of the bleed-out).
    if(entry.hasOutcome){
        UE_LOG(LogAwakenSession, Log, TEXT("Held life state of %s: away outcome %s applied on the return."), *id, entry.outcome.wasRevived ? TEXT("revived") : TEXT("bled out"));
        checkpoints->resolveReturnedPlayer(player, entry.outcome);
        return true;
    }
    if(entry.lifeState.lifeState == E_PlayerLifeState::Healthy){
        return false;   // left Healthy: B06's restore is the whole return
    }
    UE_LOG(LogAwakenSession, Log, TEXT("Held life state of %s: %s restored on the return."), *id, *UEnum::GetValueAsString(entry.lifeState.lifeState));
    checkpoints->restoreHeldLifeState(player, entry.lifeState);
    return true;
}

void USessionHeldLifeBook::forget(const FString& id){
    entries.Remove(USessionHandshakeSubsystem::normalizePeerId(id));
}

void USessionHeldLifeBook::reset(){
    entries.Reset();
}

bool USessionHeldLifeBook::isHeld(const FString& id) const{
    const FS_HeldLifeEntry* entry = find(id);
    return entry != nullptr;
}

const FS_HeldLifeEntry* USessionHeldLifeBook::find(const FString& id) const{
    const FS_HeldLifeEntry* entry = entries.Find(USessionHandshakeSubsystem::normalizePeerId(id));
    return entry != nullptr && FPlatformTime::Seconds() < entry->expiresAtRealTime ? entry : nullptr;
}

void USessionHeldLifeBook::storeAwayOutcome_Implementation(const FS_PendingAwayDeath& outcome){
    purgeExpired();
    const FString id = USessionHandshakeSubsystem::normalizePeerId(outcome.playerIdentity);
    FS_HeldLifeEntry* entry = entries.Find(id);
    if(entry == nullptr){
        // No hold for this player (it ended, or none was stored): nothing comes back, so there is nothing to resolve on.
        UE_LOG(LogAwakenSession, Warning, TEXT("Away outcome for %s dropped: no held state."), *id);
        return;
    }
    entry->hasOutcome = true;
    entry->outcome = outcome;
    UE_LOG(LogAwakenSession, Log, TEXT("Away outcome for %s stored: %s."), *id, outcome.wasRevived ? TEXT("revived") : TEXT("bled out"));
}

bool USessionHeldLifeBook::detachHeldBag_Implementation(const FString& playerIdentity, FVector location){
    return false;
}

void USessionHeldLifeBook::purgeExpired(){
    const double now = FPlatformTime::Seconds();
    for(auto it = entries.CreateIterator(); it; ++it){
        if(now >= it.Value().expiresAtRealTime){
            it.RemoveCurrent();
        }
    }
}

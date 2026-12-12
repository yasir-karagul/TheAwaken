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
    if(player == nullptr){
        return false;
    }
    const FString key = USessionHandshakeSubsystem::normalizePeerId(id);
    FS_HeldLifeEntry entry;
    if(!entries.RemoveAndCopyValue(key, entry)){
        // K34 gap: the hold ran out after a bleed-out. The player came back from their previous Character file, bag included:
        // the death resolves now, and the bag is detached from that inventory at the stored death spot (S2-F07, once only).
        FS_PendingAwayDeath pending;
        if(!pendingDeaths.RemoveAndCopyValue(key, pending)){
            return false;
        }
        UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(player);
        if(checkpoints == nullptr){
            pendingDeaths.Add(key, pending);   // kept for the next return
            UE_LOG(LogAwakenSession, Error, TEXT("Pending death of %s not applied: no Checkpoint subsystem."), *id);
            return false;
        }
        pending.bagDetached = false;   // the bag is in the restored inventory: resolveReturnedPlayer detaches it at the stored spot
        UE_LOG(LogAwakenSession, Log, TEXT("Pending death of %s applied on the return (the hold had run out)."), *id);
        checkpoints->resolveReturnedPlayer(player, pending);
        return true;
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

void USessionHeldLifeBook::endHold(const FString& id){
    const FString key = USessionHandshakeSubsystem::normalizePeerId(id);
    FS_HeldLifeEntry entry;
    if(entries.RemoveAndCopyValue(key, entry)){
        promoteOutcome(key, entry);
    }
}

void USessionHeldLifeBook::forget(const FString& id){
    entries.Remove(USessionHandshakeSubsystem::normalizePeerId(id));
}

void USessionHeldLifeBook::reset(){
    entries.Reset();
    pendingDeaths.Reset();   // the session ends; the world file keeps them, and the next host's restore reads them back
}

TArray<FS_PendingAwayDeath> USessionHeldLifeBook::getPendingDeaths() const{
    TArray<FS_PendingAwayDeath> deaths;
    for(const TPair<FString, FS_PendingAwayDeath>& pair : pendingDeaths){
        FS_PendingAwayDeath death = pair.Value;
        death.playerIdentity = pair.Key;   // saved under the slot id it is looked up by
        deaths.Add(death);
    }
    // Entries still inside their hold that already bled out: a save now must not lose them if the host quits before the hold ends.
    for(const TPair<FString, FS_HeldLifeEntry>& pair : entries){
        if(pair.Value.hasOutcome && !pair.Value.outcome.wasRevived && !pendingDeaths.Contains(pair.Key)){
            FS_PendingAwayDeath death = pair.Value.outcome;
            death.playerIdentity = pair.Key;
            death.bagDetached = false;
            deaths.Add(death);
        }
    }
    return deaths;
}

void USessionHeldLifeBook::setPendingDeaths(const TArray<FS_PendingAwayDeath>& deaths){
    pendingDeaths.Reset();
    for(const FS_PendingAwayDeath& death : deaths){
        const FString key = USessionHandshakeSubsystem::normalizePeerId(death.playerIdentity);
        if(!death.wasRevived){
            pendingDeaths.Add(key, death);
        }
    }
}

void USessionHeldLifeBook::clearPendingDeaths(){
    pendingDeaths.Reset();
}

bool USessionHeldLifeBook::hasPendingDeath(const FString& id) const{
    return pendingDeaths.Contains(USessionHandshakeSubsystem::normalizePeerId(id));
}

void USessionHeldLifeBook::promoteOutcome(const FString& id, const FS_HeldLifeEntry& entry){
    if(!entry.hasOutcome || entry.outcome.wasRevived){
        return;   // no death happened while away (or a teammate revived the pawn): nothing to carry past the hold
    }
    FS_PendingAwayDeath death = entry.outcome;
    death.bagDetached = false;
    pendingDeaths.Add(id, death);
    UE_LOG(LogAwakenSession, Log, TEXT("Hold of %s ended after a bleed-out: the death is pending until the next return."), *id);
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
            promoteOutcome(it.Key(), it.Value());
            it.RemoveCurrent();
        }
    }
}

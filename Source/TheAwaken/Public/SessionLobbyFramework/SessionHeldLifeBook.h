#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "SessionHeldLifeBook.generated.h"

class APlayerState;

// K34: one away player's life state, kept by Doc B20 next to Save's held character (R13 3.3) for the length of the hold.
USTRUCT()
struct THEAWAKEN_API FS_HeldLifeEntry{
    GENERATED_BODY()

    // UCheckpointSubsystem::captureHeldLifeState at the leave (B02 CP9.6).
    UPROPERTY() FS_HeldLifeState lifeState;
    // The kept pawn's outcome while the player was away (IBPI_AwayDeathResolver::storeAwayOutcome): bled out, or revived.
    UPROPERTY() bool hasOutcome = false;
    UPROPERTY() FS_PendingAwayDeath outcome;
    // Real time, the same rule as Save's held state (awayHoldSeconds). An expired entry is never applied.
    UPROPERTY() double expiresAtRealTime = 0.0;
};

// K34 / CD16: Doc B20's half of the held life state. B20 owns one of these and registers it as B02's IBPI_AwayDeathResolver.
// Leave: noteLeave stores the captured life state. Away: the kept Downed pawn reports its outcome here. Return (after B06's
// player restore): applyOnReturn hands the outcome to resolveReturnedPlayer, or the held state to restoreHeldLifeState.
// Keys are B20 slot ids (USessionHandshakeSubsystem::normalizePeerId); outcome identities are normalized on the way in.
UCLASS()
class THEAWAKEN_API USessionHeldLifeBook : public UObject, public IBPI_AwayDeathResolver{
    GENERATED_BODY()

public:
    /** Host. At the leave, once Save stored the held character. Replaces an older entry of the same id. */
    void noteLeave(const FString& id, const FS_HeldLifeState& lifeState, double holdSeconds);
    /** Host. After B06 restored the returning player (P6). True when a held life state or an away outcome was applied. The entry goes either way. */
    bool applyOnReturn(const FString& id, APlayerState* player);
    /** The hold ended without a return (expired, or an Away player removed or banned). A bled-out outcome is not lost: it becomes a pending
     *  death, saved with the world, and applied when the player next returns (K34 gap, decision 2026-12-11). Any other entry is dropped. */
    void endHold(const FString& id);
    /** Drops the entry only (Start Again, a leave without a hold). A pending death stays. */
    void forget(const FString& id);
    void reset();

    // ---- pending deaths (a bleed-out whose hold ran out). Saved in FS_SessionSaveRecord. ----
    TArray<FS_PendingAwayDeath> getPendingDeaths() const;
    /** Host, world restore (B20 restore step 2b): replaces the pending deaths with the file's. */
    void setPendingDeaths(const TArray<FS_PendingAwayDeath>& deaths);
    /** Start Again: the world and its bags start over, so no old death is applied. */
    void clearPendingDeaths();
    bool hasPendingDeath(const FString& id) const;

    bool isHeld(const FString& id) const;
    const FS_HeldLifeEntry* find(const FString& id) const;

    // IBPI_AwayDeathResolver (B02 CD16)
    virtual void storeAwayOutcome_Implementation(const FS_PendingAwayDeath& outcome) override;
    // The held inventory is a Character snapshot inside Save's held state, which B20 cannot edit: false, so B02 detaches the bag
    // on the return, from the restored inventory, at the stored death spot (the contract's documented fallback).
    // Not built on purpose (decision 2026-12-11): a bag made now would exist twice once the hold runs out, because the player then
    // returns from the previous Character file, which still holds it. endHold keeps the death pending instead.
    virtual bool detachHeldBag_Implementation(const FString& playerIdentity, FVector location) override;

private:
    void purgeExpired();
    // A held entry whose hold ended: keeps its bled-out outcome as a pending death.
    void promoteOutcome(const FString& id, const FS_HeldLifeEntry& entry);

    UPROPERTY() TMap<FString, FS_HeldLifeEntry> entries;
    // By B20 slot id (normalized). The outcome is never a revive (a revive after the hold changes nothing on the return).
    UPROPERTY() TMap<FString, FS_PendingAwayDeath> pendingDeaths;
};

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "GameplayTagContainer.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "PlayerLifeComponent.generated.h"

class APlayerState;

// CD1: the one owner of E_PlayerLifeState, on the PlayerState (B19's getLifeState forwards here).
// Replicated to everyone (COND_None, §11): every co-op player must see a teammate go down or be restrained.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UPlayerLifeComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UPlayerLifeComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    static UPlayerLifeComponent* findFor(const APlayerState* player);
    // Healthy for a player without the component (tests of other frameworks, NPCs).
    static E_PlayerLifeState getLifeStateOf(const APlayerState* player);

    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") E_PlayerLifeState getLifeState() const;
    // The checkpoint a Restrained player is tied at (CD13). Invalid otherwise.
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") FGuid getRestrainedCheckpointId() const;

    // ---- host: the one writer (CD2) ----
    // otherActor: the reviver for Downed -> Healthy. checkpointId: the checkpoint for Restrained.
    void setLifeState(E_PlayerLifeState newState, AActor* otherActor = nullptr, const FGuid& checkpointId = FGuid());
    // Freezes or frees the CURRENT pawn's movement to match the state. Called again after a respawn spawned a new pawn.
    void applyMovementLock() const;
    // 3.6: released free after the last rung, but immune (the Incapacitated tag) for a short data time.
    void grantTemporaryImmunity(float seconds);

    // ---- to the owning player only (A89: "Server, then local to the owning player") ----
    UFUNCTION(Client, Reliable) void clientRespawnResolved(const FS_DeathResolutionResult& result);
    UFUNCTION(Client, Reliable) void clientVibeSequenceStarted(FGameplayTag vibeTag);
    UFUNCTION(Client, Reliable) void clientDeathBagSpawned(FGuid bagId, FGuid ownerCharacterId, FVector_NetQuantize10 location);

    // Raised on every machine after a change (the host from setLifeState, clients from OnRep).
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Checkpoint") FD_LifeStateChanged onLifeStateChanged;

protected:
    UFUNCTION()
    void OnRep_lifeState(E_PlayerLifeState previousState);

    // The counted loose tag Player.State.Incapacitated on the ASC, the way Doc R17 adds it, so a scene lock and this state never clear each other.
    void setIncapacitatedTag(bool wanted, bool& heldFlag) const;
    // Every machine: the four life messages of §9 (A89: local on every machine from replicated state).
    void raiseTransitionMessage(E_PlayerLifeState previousState, E_PlayerLifeState newState) const;
    template<typename MessageType>
    void broadcastLocal(const FGameplayTag& channel, const MessageType& message) const;

    UPROPERTY(ReplicatedUsing = OnRep_lifeState) E_PlayerLifeState lifeState = E_PlayerLifeState::Healthy;
    UPROPERTY(Replicated) TObjectPtr<AActor> lastOtherActor;
    UPROPERTY(Replicated) FGuid restrainedCheckpointId;

    // Host only.
    mutable bool holdsStateTag = false;
    mutable bool holdsImmunityTag = false;
    FTimerHandle immunityTimer;
};

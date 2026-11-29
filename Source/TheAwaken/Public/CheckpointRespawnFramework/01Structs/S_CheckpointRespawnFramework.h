#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "S_CheckpointRespawnFramework.generated.h"

class APlayerState;
class UDA_CheckpointVibeDefinition;

// Declared here (UHT reads only headers with a USTRUCT / UCLASS).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FD_LifeStateChanged, E_PlayerLifeState, previousState, E_PlayerLifeState, newState);

// DT_DungeonDefinition (4.2, CD7): one row per dungeon. The row name is not used: dungeonId is the id.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DungeonDefinitionRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName dungeonId;
    // The streamed area. Not used to decide "inside" (4.2): the region boxes do that.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UWorld> sublevel;
    // World-space boxes that make up the dungeon (Index A102, ST-14: a region, not a loaded level).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FBox> regionBoxes;
    // Doc B12 3.19: some dungeons respawn their enemies. Read by B12; recorded here because the row is shared.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool respawnsEnemies = true;
};

// One checkpoint as data (3.6). Built by the editor into UDA_CheckpointList, or from a loaded actor.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CheckpointRecord{
    GENERATED_BODY()

    // Doc02 19.3 kind 1: designer-placed, editor-assigned.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGuid checkpointId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FTransform transform;
    // None = the main world; otherwise a dungeonId of DT_DungeonDefinition (CD7).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName dungeonId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UDA_CheckpointVibeDefinition> vibe;
    // A main-world Enemy checkpoint: its enemy zone (Doc B12 3.19).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName zoneId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool isGameStartCheckpoint = false;
    // The tie-break of 3.4: the earliest placed (the lowest number) wins.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 placementOrder = 0;
};

// B02 §7. A point-in-time answer.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DeathResolutionResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool isSinglePlayerReload = false;
    UPROPERTY(BlueprintReadOnly) E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    // Invalid when no checkpoint of the type exists (the ladder of 3.4 then starts at the game start).
    UPROPERTY(BlueprintReadOnly) FGuid targetCheckpointId;
    UPROPERTY(BlueprintReadOnly) bool spawnDeathBag = false;
    UPROPERTY(BlueprintReadOnly) FVector deathLocation = FVector::ZeroVector;
    // Guide additions: the level context of the death, and where the player finally arrived.
    UPROPERTY(BlueprintReadOnly) FName dungeonId;
    UPROPERTY(BlueprintReadOnly) E_ArrivalRung arrivalRung = E_ArrivalRung::Checkpoint;
    UPROPERTY(BlueprintReadOnly) FVector respawnLocation = FVector::ZeroVector;
};

// B02 §7 S_DownedState, as a query result (the replicated truth is on UDownedComponent).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DownedState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool isDowned = false;
    UPROPERTY(BlueprintReadOnly) float bleedOutTimeRemaining = 0.0f;
    UPROPERTY(BlueprintReadOnly) float downedRevivePercent = 0.0f;
};

// CD16: a death of a pawn whose player was away, waiting for the player's return (held by Doc B20).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PendingAwayDeath{
    GENERATED_BODY()

    // IBPI_SavePlayerSubject::getPlayerIdentity of the player who left.
    UPROPERTY(BlueprintReadWrite) FString playerIdentity;
    UPROPERTY(BlueprintReadWrite) FVector deathLocation = FVector::ZeroVector;
    UPROPERTY(BlueprintReadWrite) E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    UPROPERTY(BlueprintReadWrite) FName dungeonId;
    // True = a teammate revived the pawn instead (no death).
    UPROPERTY(BlueprintReadWrite) bool wasRevived = false;
    // True = the bag already lies at the death spot (S2-F07); the return only runs the arrival.
    UPROPERTY(BlueprintReadWrite) bool bagDetached = false;
};

// ---- Gameplay Message payloads (§9). Delivery per CD22. ----

// Checkpoint.PlayerDowned, .PlayerRevived, .PlayerRestrained, .EscapeCompleted.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CheckpointLifeMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APlayerState> player = nullptr;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> pawn = nullptr;
    // PlayerRevived: the reviver. Otherwise empty.
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> otherActor = nullptr;
    // PlayerRestrained: the checkpoint.
    UPROPERTY(BlueprintReadOnly) FGuid checkpointId;
};

// Checkpoint.RespawnResolved.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_RespawnResolvedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APlayerState> player = nullptr;
    UPROPERTY(BlueprintReadOnly) FS_DeathResolutionResult result;
};

// Checkpoint.VibeSequenceStarted.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_VibeSequenceMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APlayerState> player = nullptr;
    UPROPERTY(BlueprintReadOnly) FGameplayTag vibeTag;
};

// Checkpoint.DeathBagSpawned (the spec's "PieceLocation, ContainerID" = the bag's place and id).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DeathBagSpawnedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid bagId;
    UPROPERTY(BlueprintReadOnly) FGuid ownerCharacterId;
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
};

// CD16 / §12 case 1: what Doc B20 keeps with a leaver's held state, and hands back on the return inside the hold.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HeldLifeState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) E_PlayerLifeState lifeState = E_PlayerLifeState::Healthy;
    UPROPERTY(BlueprintReadWrite) FGuid restrainedCheckpointId;
    // Downed only: the ABSOLUTE end of the bleed-out (server world time), so it keeps running while the player is away (3.5).
    UPROPERTY(BlueprintReadWrite) double bleedOutEndServerSeconds = 0.0;
    UPROPERTY(BlueprintReadWrite) FGameplayTag lethalDamageType;
    // Downed / Dead / Arriving: the classification made at the lethal moment (a value, never a pointer to the killer).
    UPROPERTY(BlueprintReadWrite) bool hasClassification = false;
    UPROPERTY(BlueprintReadWrite) E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    UPROPERTY(BlueprintReadWrite) FName dungeonId;
    // Dead / Arriving: the respawn that was under way, restarted on the return.
    UPROPERTY(BlueprintReadWrite) bool hasPendingRespawn = false;
    UPROPERTY(BlueprintReadWrite) FS_DeathResolutionResult pendingRespawn;
    UPROPERTY(BlueprintReadWrite) FVector location = FVector::ZeroVector;
};

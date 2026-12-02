// Public/SpawnFramework/01Structs/S_SpawnFramework.h
// Doc R14 §5 and the guide's Step 2. Spec structs S_X are FS_X here (Doc02 20.2).
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataTable.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "SpawnFramework/00Enums/E_SpawnFramework.h"
#include "S_SpawnFramework.generated.h"

class ABaseAICharacter;
class AActor;
class UDA_NPCProfile;
class UDA_SpawnWaveDefinition;

// PROPOSED (guide, problem 11): what one spawned "type" is: an AI character class and its B12 profile.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnUnit{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame) TSoftClassPtr<ABaseAICharacter> actorClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame) TSoftObjectPtr<UDA_NPCProfile> profile;

    bool isValid() const{
        return !actorClass.IsNull() && !profile.IsNull();
    }
};

// §5. sourceTagOverride and minDaysPassed as written; unit replaces ActorClass (problem 11).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnWaveEntry{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FS_SpawnUnit unit;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1")) int32 count = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float delaySeconds = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Spawn.Source")) FGameplayTag sourceTagOverride;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) int32 minDaysPassed = 0;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GarrisonEntry{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FS_SpawnUnit unit;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1")) int32 count = 1;   // at full strength, before EnemyCountMultiplier
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool excludeFromGuards = false;             // bosses (S2-F18)
};

// PROPOSED (guide, problem 12): a garrison composition from a day onward.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GarrisonStage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) int32 minDaysPassed = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FS_GarrisonEntry> entries;
};

// §5 S_SpawnRequest.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnRequest{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, meta = (Categories = "Spawn.Source")) FGameplayTag sourceTag;
    UPROPERTY(BlueprintReadWrite) TObjectPtr<UDA_SpawnWaveDefinition> wave = nullptr;   // either a wave ...
    UPROPERTY(BlueprintReadWrite) FS_SpawnUnit unit;                                    // ... or one explicit unit
    UPROPERTY(BlueprintReadWrite) int32 count = 1;
    UPROPERTY(BlueprintReadWrite, meta = (Categories = "Spawn.Group")) FGameplayTag populationGroupTag;
    UPROPERTY(BlueprintReadWrite) bool hasTransform = false;
    UPROPERTY(BlueprintReadWrite) FTransform transform;           // optional: a fixed place (friendly NPCs, dev)
    UPROPERTY(BlueprintReadWrite) FS_NPCSpawnContext contextData;  // §5 ContextData: B12's context (problem 32)
    // PROPOSED (guide): dev commands only. Skips count scaling, budget and cap, and is never trimmed. Difficulty and canSpawnAt still run.
    UPROPERTY(BlueprintReadWrite) bool isDevRequest = false;
};

// §5 S_SpawnResult.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReason;   // empty = accepted
    UPROPERTY(BlueprintReadOnly) FGameplayTag ruleTag;      // Spawn.Rule.* that decided (problem 37)
    UPROPERTY(BlueprintReadOnly) int32 acceptedCount = 0;   // creation is spread over frames (3.14)
    UPROPERTY(BlueprintReadOnly) TArray<FGuid> assignedIds; // the ids given at acceptance (problem 33)

    bool succeeded() const{
        return !failReason.IsValid();
    }
};

// PROPOSED (guide): one queued actor.
USTRUCT()
struct THEAWAKEN_API FS_PendingCreation{
    GENERATED_BODY()

    UPROPERTY() FS_SpawnUnit unit;
    UPROPERTY() FTransform transform;
    UPROPERTY() FS_NPCSpawnContext context;
    UPROPERTY() FGameplayTag groupTag;
    UPROPERTY() FGuid spawnPointId;
    UPROPERTY() double notBeforeTime = 0.0;
    UPROPERTY() bool isDev = false;
    UPROPERTY() float minPlayerDistanceCm = 0.0f;
    UPROPERTY() E_SpawnCreationOwner owner = E_SpawnCreationOwner::Plain;
};

// PROPOSED (guide): a guard position.
USTRUCT()
struct THEAWAKEN_API FS_GuardPlace{
    GENERATED_BODY()

    UPROPERTY() FTransform transform;
    UPROPERTY() FGuid spawnPointId;
    UPROPERTY() int32 guardPointIndex = INDEX_NONE;
    UPROPERTY() bool isOnPoint = false;
};

// §5 S_RegarrisonTimer. dayCleared and regarrisonDay are absolute day counts (Doc02 19.4).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_RegarrisonTimer{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FName zoneId;
    UPROPERTY(SaveGame) int64 dayCleared = 0;
    UPROPERTY(SaveGame) int64 regarrisonDay = 0;
    UPROPERTY(SaveGame) bool waitingForPlayers = false;   // due, but a player is near: the wait timer retries
    UPROPERTY(SaveGame) bool failedPlacement = false;     // CanSpawnAt failed or nothing may garrison yet: retried on DayPassed (S5-F03)
};

// §5 S_NPCRespawnRecord. sleepsRemaining is a counter, never a timer (Doc R12 3.6).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NPCRespawnRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FGuid npcId;
    UPROPERTY(SaveGame) FTransform foundTransform;
    UPROPERTY(SaveGame) int32 sleepsRemaining = 0;
    UPROPERTY(SaveGame) bool never = false;   // Survival (3.6)
};

// PROPOSED (guide, problem 14): one resident R14 created, enough to re-create it at its post.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnedResident{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FGuid npcId;
    UPROPERTY(SaveGame) FName zoneId;
    UPROPERTY(SaveGame) FGameplayTag sourceTag;   // EnemyZone, Dungeon or Guard
    UPROPERTY(SaveGame) FS_SpawnUnit unit;
    UPROPERTY(SaveGame) FGuid spawnPointId;       // its post; for a ring guard the zone's nearest Guard point (problem 50)
    UPROPERTY(SaveGame) FTransform freeTransform; // the exact place of a ring guard or of a second resident on one post
    UPROPERTY(SaveGame) bool hasFreeTransform = false;
    UPROPERTY(SaveGame) int32 guardPointIndex = INDEX_NONE;
    TWeakObjectPtr<ABaseAICharacter> actor;       // the loaded view; never saved
};

// PROPOSED (guide, problem 16): a friendly NPC R14 spawned (or will spawn), and where.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnedFriendly{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FGuid npcId;
    UPROPERTY(SaveGame) FS_SpawnUnit unit;
    UPROPERTY(SaveGame) FTransform targetTransform;
    TWeakObjectPtr<ABaseAICharacter> actor;   // never saved
};

// PROPOSED (guide, problem 19): one placed friendly NPC of the world.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_FriendlyNPCRosterRow{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGuid npcId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FS_SpawnUnit unit;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FTransform placedTransform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Progression.Discovery")) FGameplayTag discoveryTag;
};

// PROPOSED (guide, problem 15): one spawn point of the world, loaded or not.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnPointIndexRow{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGuid spawnPointId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName zoneId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_SpawnPointKind kind = E_SpawnPointKind::Ambient;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTagContainer allowedSourceTags;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag populationGroupTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FTransform transform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 guardPointIndex = INDEX_NONE;
};

// 3.8: one row of DT_PlayerCountScaling (problem 29).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PlayerCountScalingRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1", ClampMax = "8")) int32 playerCount = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1")) float multiplier = 1.0f;
};

// §9: the World snapshot, key Spawn.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) TArray<FS_RegarrisonTimer> regarrisonTimers;
    UPROPERTY(SaveGame) TArray<FS_NPCRespawnRecord> respawnRecords;
    UPROPERTY(SaveGame) TMap<FGuid, FTransform> foundPlaces;
    UPROPERTY(SaveGame) TArray<FS_SpawnedResident> residents;
    UPROPERTY(SaveGame) TArray<FS_SpawnedFriendly> friendlies;
    UPROPERTY(SaveGame) TSet<FGuid> spawnedFriendlyIds;
    UPROPERTY(SaveGame) bool peacefulStartDone = false;
};

// Spawn.ActorSpawned, Spawn.ActorDespawned (problem 43). Server only.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnActorMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> actor = nullptr;
    UPROPERTY(BlueprintReadOnly) FGameplayTag sourceTag;
    UPROPERTY(BlueprintReadOnly) FGameplayTag populationGroupTag;
    UPROPERTY(BlueprintReadOnly) FGuid npcId;
    UPROPERTY(BlueprintReadOnly) E_SpawnDespawnReason reason = E_SpawnDespawnReason::Requested;
};

// Spawn.BudgetExhausted (problem 43). Server only.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnBudgetMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag populationGroupTag;
    UPROPERTY(BlueprintReadOnly) int32 alive = 0;
    UPROPERTY(BlueprintReadOnly) int32 budget = 0;
};

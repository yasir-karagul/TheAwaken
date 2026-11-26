#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "DifficultyFramework/00Enums/E_DifficultyFramework.h"
#include "DifficultyFramework/01Structs/S_DifficultyFramework.h"
#include "GameFlowSaveSlotFramework/00Enums/E_GameFlowSaveSlotFramework.h"
#include "S_GameFlowSaveSlotFramework.generated.h"   // always the last include

// Doc B06 6. The slot this session is working on.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ActiveSlotInfo{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "GameFlow") FString slotName;
    UPROPERTY(BlueprintReadOnly, Category = "GameFlow") bool isNewGame = false;   // true: the level's default state stands, no restore (3.4 step 6)
};

// What the New Game screen hands over (decision D3). Doc B13 owns the values; B06 only carries them to applyChosenDifficulty.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NewGameSettings{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") E_Difficulty difficulty = E_Difficulty::Normal;
    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FS_PeacefulOptions peacefulOptions;
};

// The answer of every B06 command. A refusal carries a tag: GameFlow.FailReason.* or, forwarded unchanged, Save.FailReason.*.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "GameFlow") bool success = false;
    UPROPERTY(BlueprintReadOnly, Category = "GameFlow") FGameplayTag failReasonTag;

    static FS_GameFlowResult ok(){
        FS_GameFlowResult result;
        result.success = true;
        return result;
    }
    static FS_GameFlowResult fail(const FGameplayTag& reason){
        FS_GameFlowResult result;
        result.failReasonTag = reason;
        return result;
    }
};

// The payloads of the GameFlow.* messages (Doc B06 7). One struct per channel (decision D10): a listener uses the struct of its channel.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowLoadStartedMessage{   // GameFlow.LoadStarted
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FString slotName;
    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") bool isReload = false;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowLoadCompletedMessage{   // GameFlow.LoadCompleted
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FString slotName;
    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") bool usedBackup = false;   // PROPOSED (D11): B16 3.6 shows a one-time "previous save loaded" notice
};

// GameFlow.ReadyForGameplay and GameFlow.WorldRestored carry no payload ("---" in spec section 7). A message still needs a struct type.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowEmptyMessage{
    GENERATED_BODY()
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowLoadFailedMessage{   // GameFlow.LoadFailed (PROPOSED)
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FString slotName;
    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FGameplayTag failReasonTag;
};

// Character-scope snapshot of the player's position (Doc R13 3.4 row "Position and rotation", owner B06).
// Yaw only: a capsule must never be spawned tilted, and the camera pitch is not part of "where the player stands".
USTRUCT()
struct THEAWAKEN_API FS_GameFlowPositionRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FVector location = FVector::ZeroVector;
    UPROPERTY(SaveGame) float yaw = 0.0f;
};

// ---- plain structs (not reflected) ----

// One row of a restore order table (Step 9).
struct FS_GameFlowRestoreStep{
    FString number;   // as written in Doc B06 3.6: "3", "2b", "P5"
    FString label;
    FName saveKey;   // the participant to restore. NAME_None = nothing built yet (a TODO_ row) or a special step
    bool isWorldBags = false;   // World step 11 calls restoreWorldBags instead of a participant
    bool skipWhenBagless = false;   // player step: skipped when the world bag won (Doc R13 3.6)
};

// A Save Point as the nearest-spot search sees it (Step 11).
struct FS_GameFlowSpotCandidate{
    FVector location = FVector::ZeroVector;
    int64 placementOrder = 0;   // the earliest-placed wins a tie (Doc R13 3.11, S1-F25)
};

struct FS_GameFlowSpotResult{
    FVector location = FVector::ZeroVector;
    E_GameFlowSpotRung rung = E_GameFlowSpotRung::Unusable;
    bool found = false;   // false: no rung was usable; location is the game start and the caller logs an error
};

// What the last load cost, in milliseconds (B22 Index A100 asks for the hitch to be measured). Shown by Awaken.GameFlow.Dump and the debug view.
struct FS_GameFlowTimings{
    double loadSlotMs = 0.0;   // the blocking read of the slot (Continue and Reload only)
    double levelOpenMs = 0.0;   // OpenLevel to the GameMode's StartPlay
    double worldRestoreMs = 0.0;   // the World restore, or the new-world setup
    double playerRestoreMs = 0.0;   // the Player restore of every player, added up
    double totalMs = 0.0;   // LoadStarted to LoadCompleted
};

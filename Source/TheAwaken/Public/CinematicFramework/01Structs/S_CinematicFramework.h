#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "S_CinematicFramework.generated.h"

class AActor;
class APlayerState;

// What playScene returns (Doc R17 4). A refusal is always explained by a tag (Doc02 6).
USTRUCT(BlueprintType)
struct FS_CinematicResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    bool success = false;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failReason;
};

// Payload of Cinematic.SceneStarted and Cinematic.SceneEnded.
// player is the player the scene plays for. A listener that acts on the local player only (Camera, HUD, Audio) ignores a message whose player is not its own local player. A host-side listener picks its target from player (decision 4).
USTRUCT(BlueprintType)
struct FS_CinematicSceneMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag sceneTag;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag sourceTag;

    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<APlayerState> player;

    // The actors the sequence uses, for the NPC hand-off of Doc R17 3.4. Empty on SceneEnded is allowed.
    UPROPERTY(BlueprintReadOnly)
    TArray<TObjectPtr<AActor>> actors;
};

// Payload of Cinematic.CuePointReached. Local to the player's machine.
USTRUCT(BlueprintType)
struct FS_CinematicCuePointMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag cueTag;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag sceneTag;

    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<APlayerState> player;
};

// Host only, never saved, never replicated (Doc R17 2 and 3.2). One per player in a scene.
struct FS_CinematicSceneRecord{
    FGameplayTag sceneTag;
    FGameplayTag sourceTag;
    double startRealSeconds = 0.0;
    TArray<TWeakObjectPtr<AActor>> actors;
    // One handle for both host clocks: first the start limit, then, after the confirmation, the safety clock (decision 21).
    FTimerHandle safetyTimer;
    // The scene's data values, copied when the record opens so the end checks do not need the asset again.
    float lengthSeconds = 0.0f;
    float limitSeconds = 0.0f;
    bool skippable = false;
    // True once the player's machine confirmed it is playing. playingRealSeconds is the time of that confirmation.
    bool playingConfirmed = false;
    double playingRealSeconds = 0.0;
    // True when openRecord added the counted protection tag, so closeRecord removes it exactly once.
    bool protectionGranted = false;
};

// Host only. The one transient request kept per player when a start check refused (Doc R17 4, Index A108 S6-F05).
struct FS_CinematicPendingRequest{
    FGameplayTag sceneTag;
    FGameplayTag sourceTag;
};

// The Character-save record of this framework (Doc R17 section 6, Doc R13 3.10). Written by UCinematicSaveParticipant (Step 9d).
// Only properties flagged SaveGame are saved, and saved fields are never renamed or reordered (Doc02 19.3).
USTRUCT(BlueprintType)
struct FS_CinematicSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    int32 version = 1;

    UPROPERTY(SaveGame)
    bool openingSceneDone = false;
};

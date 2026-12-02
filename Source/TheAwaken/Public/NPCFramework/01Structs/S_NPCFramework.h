// Public/NPCFramework/01Structs/S_NPCFramework.h
// Doc R16 guide Step 2 item 2. Both are runtime only: never saved, never replicated.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "S_NPCFramework.generated.h"

class APlayerState;

// One ambient bark this machine started (local only, problem 16).
USTRUCT()
struct THEAWAKEN_API FS_BarkRecord{
    GENERATED_BODY()

    FVector location = FVector::ZeroVector;
    double startTime = 0.0;            // world seconds on this machine
    FS_SoundHandle handle;             // "still playing" for the area limit is UAudioSubsystem::isSoundActive(handle)
    TWeakObjectPtr<AActor> speaker;
};

// One scene that holds the NPC (host only, Step 6). Matched on SceneEnded by sceneTag and player, never by the actor list.
USTRUCT()
struct THEAWAKEN_API FS_SceneControlRecord{
    GENERATED_BODY()

    FGameplayTag sceneTag;
    TWeakObjectPtr<APlayerState> player;
};

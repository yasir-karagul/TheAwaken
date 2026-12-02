// Public/NPCFramework/UNPCSettings.h
// Doc R16 guide Step 2 item 3: Project Settings -> Game -> Awaken NPC. The per-area bark limit is R09's (UDA_AudioTuning, problem 16).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UNPCSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken NPC"))
class THEAWAKEN_API UNPCSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    static const UNPCSettings* get(){
        return GetDefault<UNPCSettings>();
    }

    virtual FName GetCategoryName() const override{
        return TEXT("Game");
    }

    // 3.5 "about 2 seconds, data": no ambient bark within gateRadiusCm of another one that started less than this ago.
    UPROPERTY(Config, EditAnywhere, Category = "Barks", meta = (ClampMin = "0", Units = "s")) float gateSeconds = 2.0f;
    // Problem 16: the size of "the area" of the shared gate. PLACEHOLDER (grey-box).
    UPROPERTY(Config, EditAnywhere, Category = "Barks", meta = (ClampMin = "0", Units = "cm")) float gateRadiusCm = 2000.0f;
    // How soon an NPC tries again after a gated or ineligible attempt. PLACEHOLDER (grey-box).
    UPROPERTY(Config, EditAnywhere, Category = "Barks", meta = (ClampMin = "0.1", Units = "s")) float barkRetrySeconds = 3.0f;
    // Problem 19: the NPC turns its head and upper body to the player it talks to.
    UPROPERTY(Config, EditAnywhere, Category = "Talk") bool faceTalker = true;
    // Problem 22: the verb text key of the Talk prompt (R10 3.3).
    UPROPERTY(Config, EditAnywhere, Category = "Talk") FName talkPromptVerbKey = TEXT("NPC.Prompt.Talk");
};

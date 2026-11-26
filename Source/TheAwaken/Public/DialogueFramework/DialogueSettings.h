// Public/DialogueFramework/DialogueSettings.h
// Project Settings -> Game -> Awaken Dialogue. Same pattern as UCarrySettings. GUIDE CHOICE G5: all values are TEST VALUES, not design values.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DialogueSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Dialogue"))
class THEAWAKEN_API UDialogueSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UDialogueSettings();

    static const UDialogueSettings* get(){
        return GetDefault<UDialogueSettings>();
    }

    // R11 3.5: no choice and no advance press within this time ends the conversation (Idle). The single-player pause freezes it.
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "1.0", Units = "s"))
    float idleSeconds = 120.0f;

    // R11 3.5: MaxConversationTime, recommended start 10 minutes. Ends the conversation (TimedOut), so a hub cannot give endless protection.
    // Must stay above idleSeconds, or Idle can never fire (PostEditChangeProperty below keeps it so in the editor).
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "1.0", Units = "s"))
    float maxConversationSeconds = 600.0f;

    // R11 3.3a: a Talk is refused for this long after the last conversation ended, for every end cause (Q-01). Real time.
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0.0", Units = "s"))
    float cooldownSeconds = 5.0f;

    // R11 8: the number of nodes a tree may have is data. The validator fails a tree above it.
    UPROPERTY(Config, EditAnywhere, Category = "Validator", meta = (ClampMin = "1"))
    int32 maxNodesPerTree = 200;

#if WITH_EDITOR
    // Keeps idleSeconds below maxConversationSeconds when either is edited, so Idle can always fire.
    virtual void PostEditChangeProperty(FPropertyChangedEvent& propertyChangedEvent) override;
#endif
};

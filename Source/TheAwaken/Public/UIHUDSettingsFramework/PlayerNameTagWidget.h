#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "PlayerNameTagWidget.generated.h"

// The small widget above another player (B17 3.4, Step 8.2). Blueprint child WBP_PlayerNameTag draws the text.
UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UPlayerNameTagWidget : public UCommonUserWidget{
    GENERATED_BODY()

public:
    // The platform name, shown as received (B17 rule 7).
    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onNameChanged(const FString& playerName);
};

// Public/DialogueFramework/DialogueScreenWidget.h
// The C++ parent of W_Dialogue (Doc B17 owns the look). It draws nothing itself. It listens for Dialogue.NodeReached, tells the Blueprint
// what to show, and sends the player's press, choice and Back to UDialogueComponent. The screen closes only when Dialogue.Completed arrives.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UIHUDSettingsFramework/ScreenBaseWidget.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"
#include "DialogueScreenWidget.generated.h"

class UDialogueComponent;

UCLASS(Abstract, Blueprintable)
class THEAWAKEN_API UDialogueScreenWidget : public UScreenBaseWidget{
    GENERATED_BODY()

public:
    UDialogueScreenWidget(const FObjectInitializer& objectInitializer);

    // Blueprint draws the node: resolve presentation.textKey with the Localization service, list the responses, show the "press to continue" hint when hasLastPress or no responses.
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
    void onPresentation(const FS_DialoguePresentation& presentation);

    // One press to continue (a node with no responses). The host decides; the next node arrives as a new presentation.
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void advance();

    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void chooseResponse(FName responseId);

protected:
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;
    // Back asks the host to close with ClosedByPlayer. The screen itself closes when Completed arrives (B17 3.3).
    virtual bool NativeOnHandleBackAction() override;

private:
    UDialogueComponent* findComponent() const;
    void onNodeReached(FGameplayTag channel, const FS_DialogueNodeReachedMessage& message);

    FGameplayMessageListenerHandle nodeHandle;
};

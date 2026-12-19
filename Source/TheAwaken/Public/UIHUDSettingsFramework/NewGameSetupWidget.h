#pragma once

#include "CoreMinimal.h"
#include "UIHUDSettingsFramework/ScreenBaseWidget.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "NewGameSetupWidget.generated.h"

class UEditableText;
class UWidget;

// UI.Screen.NewGameSetup (Step 12.2.4). GUIDE CHOICE, PROPOSED (designer, 2026-12-15): the screen's logic is C++, the
// Blueprint child only feeds it values. The three rows are W_OptionCycle (a Blueprint), so the rows are not bound here:
// the Blueprint passes each row's SelectedIndex.
//   Mode        index 0 = Offline, 1 = Co-op.
//   Difficulty  index = E_Difficulty (Normal, Hard, Survival, Peaceful). The row's list MUST keep this order.
//   Visibility  index = E_SessionVisibility (Open, Locked, Hidden). The row's list MUST keep this order.
// The player limit is not chosen on this screen: createServer takes it from UAwakenSessionSettings (designer: fixed at 8).
UCLASS(Abstract)
class THEAWAKEN_API UNewGameSetupWidget : public UScreenBaseWidget{
    GENERATED_BODY()

public:
    // The row texts, resolved through ULocalUIManager::resolveText, in the list order above.
    UFUNCTION(BlueprintPure, Category="NewGameSetup")
    TArray<FText> getModeLabels() const;

    UFUNCTION(BlueprintPure, Category="NewGameSetup")
    TArray<FText> getDifficultyLabels() const;

    UFUNCTION(BlueprintPure, Category="NewGameSetup")
    TArray<FText> getVisibilityLabels() const;

    // Shows VB_Coop only for Co-op and VB_Peaceful only for Peaceful. Call it from Construct and from the
    // OnOptionChanged of Opt_Mode and Opt_Difficulty, passing both rows' SelectedIndex.
    UFUNCTION(BlueprintCallable, Category="NewGameSetup")
    void applyChoices(int32 modeIndex, int32 difficultyIndex);

    // The Start button. The slot of the new game is chosen here (D-131): the first free "Slot N", selected before anything starts.
    // Offline: startNewGame on that slot. Co-op: keeps the choices for the lobby,
    // calls createServer (password read from Et_Password), and opens UI.Screen.ServerLobby when the server exists.
    // A refusal is shown with showRefusal. Returns false when nothing was started.
    UFUNCTION(BlueprintCallable, Category="NewGameSetup")
    bool startFromSetup(int32 modeIndex, int32 difficultyIndex, int32 visibilityIndex, bool hunger, bool thirst, bool tiredness, bool illness);

    // D-131 (PROPOSED, D-122): the first "Slot N" (N = 1, 2, ...) that is not in takenNames, compared without regard to case (Windows folders).
    // Pure, so a test needs no disk. Empty only if "Slot 1" to "Slot 999" are all taken.
    static FString findFreeSlotName(const TArray<FString>& takenNames);

protected:
    virtual void NativeDestruct() override;

    // Bound by name to the widgets of the same name in the Designer (Is Variable on). Optional: a missing one is skipped.
    UPROPERTY(BlueprintReadOnly, Category="NewGameSetup", meta=(BindWidgetOptional))
    TObjectPtr<UWidget> VB_Coop;

    UPROPERTY(BlueprintReadOnly, Category="NewGameSetup", meta=(BindWidgetOptional))
    TObjectPtr<UWidget> VB_Peaceful;

    UPROPERTY(BlueprintReadOnly, Category="NewGameSetup", meta=(BindWidgetOptional))
    TObjectPtr<UEditableText> Et_Password;

private:
    UFUNCTION()
    void onServerCreated(FS_SessionResult result);

    void stopWaitingForServer();
    void showFailure(const FGameplayTag& reasonTag) const;

    // True from a successful createServer call until onServerCreated: a second press is ignored.
    bool waitingForServer = false;
};
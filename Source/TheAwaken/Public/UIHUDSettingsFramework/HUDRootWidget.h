#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "HUDRootWidget.generated.h"

struct FS_HPChangedMessage;
struct FS_StaminaChangedMessage;
struct FS_ArmorChangedMessage;
struct FS_InteractionFocusMessage;
struct FS_InteractionHoldMessage;
class UPanelWidget;
class UHUDElementWidget;
class UDA_HUDElement;
class UPlayerNameTagWidget;
struct FS_SessionChatMessage;
struct FS_SessionPlayerMessage;

// The HUD layer's one widget (B17 3.14). It creates the elements from the DA_HUDElement assets, applies the
// visibility rules and the two hide switches, and carries the contextual items (prompt, chat box, names).
// It never takes input focus. Blueprint child WBP_HUDRoot: an Overlay named elementPanel inside a Size Box (240 x 200)
// that sits at the bottom right (slot Right/Bottom, Padding 0, 0, 48, 40); visibility Self Hit Test Invisible.
// The code sets no slot: each element keeps the Overlay default (Left/Top) and draws from the top-left of that box.
UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UHUDRootWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    // ---- Feeds. Public so the console commands (Awaken.UI.Feed) can drive the HUD before the owners exist ----
    void feedNumbers(const FGameplayTag& elementTag, float current, float maximum);
    void feedTier(const FGameplayTag& elementTag, int32 tier);
    void feedArmor(bool equipped, float wearFraction);

    // ---- Visibility ----
    void setElementActive(const FGameplayTag& elementTag, bool active);
    void setMeterOff(const FGameplayTag& meterTag, bool isOff);
    void setHiddenBySetting(bool hidden);
    void setHiddenByContext(bool hidden);
    void setPromptSuppressed(bool suppressed);
    UHUDElementWidget* findElement(const FGameplayTag& elementTag) const;

    // ---- The interaction prompt (Step 8.1). Text arrives already resolved: the caller (the owner's listener) ----
    // ---- resolves the keys. Public adapters instead of owner payload structs. ----
    void showPrompt(const FText& verbText, const FText& objectName, const FText& keyText, bool isHold);
    void clearPrompt();
    void startHold(float durationSeconds);
    void cancelHold(const FText& reasonText);

    // ---- The chat box (Step 8.3): display only, shown as received ----
    void appendChatLine(const FString& senderName, const FString& messageText);
    void setChatEntryOpen(bool open);

    // ---- Names above other players (Step 8.2) ----
    // Call from the Session.PlayerJoined / PlayerLeft listeners (Doc B20). It also runs once when the HUD activates.
    void updateNameTracking();

protected:
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;
    virtual void NativeDestruct() override;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UPanelWidget> elementPanel;

private:
    void buildElements();

    // The owners' messages that exist in this project (Step 7.5, 8.1).
    void registerMessageListeners();
    void unregisterMessageListeners();
    void handleHPChanged(FGameplayTag channel, const FS_HPChangedMessage& message);
    void handleStaminaChanged(FGameplayTag channel, const FS_StaminaChangedMessage& message);
    void handleArmorChanged(FGameplayTag channel, const FS_ArmorChangedMessage& message);
    void handleInteractionFocus(FGameplayTag channel, const FS_InteractionFocusMessage& message);
    void handleHoldCancelled(FGameplayTag channel, const FS_InteractionHoldMessage& message);
    // Doc B20 Step 20: Session.Chat.Message shows a line, Session.PlayerJoined and Session.PlayerLeft refresh the names above other players.
    void handleChatMessage(FGameplayTag channel, const FS_SessionChatMessage& message);
    void handlePlayerListChanged(FGameplayTag channel, const FS_SessionPlayerMessage& message);
    void refreshArmor();
    void refreshElement(const FGameplayTag& elementTag);
    void refreshAll();
    void updateWarning(const FGameplayTag& elementTag, bool warning);
    void trackNames();
    void clearNameTags();
    void hideChatBox();
    float getChatFadeSeconds() const;
    float getSurvivalPollSeconds() const;
    void pollSurvival();

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UHUDElementWidget>> elements;

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UDA_HUDElement>> definitions;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UPlayerNameTagWidget>> nameTags;

    TMap<int32, FString> shownNames;
    TMap<FGameplayTag, bool> ruleStateByElement;
    TSet<FGameplayTag> metersOff;
    TMap<FGameplayTag, bool> warningState;
    TMap<FGameplayTag, float> lastMeterValue;
    TMap<FGameplayTag, int32> lastMeterTier;
    bool hiddenBySetting = false;
    bool hiddenByContext = false;
    bool promptSuppressed = false;
    bool chatEntryOpen = false;

    TArray<FGameplayMessageListenerHandle> listenerHandles;

    FTimerHandle nameTrackerHandle;
    FTimerHandle chatFadeHandle;
    FTimerHandle survivalPollHandle;
};

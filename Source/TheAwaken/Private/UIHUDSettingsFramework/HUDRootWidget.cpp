#include "UIHUDSettingsFramework/HUDRootWidget.h"
#include "UIHUDSettingsFramework/HUDElementWidget.h"
#include "UIHUDSettingsFramework/PlayerNameTagWidget.h"
#include "UIHUDSettingsFramework/DA_HUDElement.h"
#include "UIHUDSettingsFramework/DA_UIConfig.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "Components/PanelWidget.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/LocalPlayer.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"
#include "StatsFramework/01Structs/S_StatsFramework.h"
#include "StatsFramework/02Tags/T_StatsFramework.h"
#include "EquipmentFramework/01Structs/S_EquipmentFramework.h"
#include "EquipmentFramework/02Tags/T_EquipmentFramework.h"
#include "EquipmentFramework/UEquipmentComponent.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "InteractionCoreFramework/01Structs/S_InteractionCoreFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/SurvivalServices.h"
#include "SurvivalTickFramework/DA_SurvivalMeterDefinition.h"

static const UDA_UIConfig* loadUIConfig(){
    const UAwakenUISettings* settings = GetDefault<UAwakenUISettings>();
    return (settings != nullptr) ? settings->config.LoadSynchronous() : nullptr;
}

void UHUDRootWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    if(elements.Num() == 0){
        buildElements();
    }
    refreshAll();

    // Wired: Stats.HPChanged / StaminaChanged, Equipment.Armor*, Interaction.FocusChanged / HoldCancelled.
    // STILL OWNER WIRING (no tag or message struct exists in the project yet):
    //   (Hunger and Thirst: wired by pollSurvival below. The survival code announces only tier changes.)
    //   Interaction.HoldStarted                  -> startHold(durationSeconds): FS_InteractionHoldMessage carries
    //                                               no duration yet; ask Doc B18 for one before wiring it
    //   (Session.Chat.Message and Session.PlayerJoined / PlayerLeft are wired now, by Doc B20.)
    registerMessageListeners();
    refreshArmor();
    updateNameTracking();

    lastMeterValue.Reset();
    lastMeterTier.Reset();
    UGameInstance* pollInstance = getUIGameInstance(this);
    if(pollInstance != nullptr){
        pollInstance->GetTimerManager().SetTimer(survivalPollHandle, this, &UHUDRootWidget::pollSurvival, getSurvivalPollSeconds(), true);
    }
    pollSurvival();
}

void UHUDRootWidget::NativeOnDeactivated(){
    UGameInstance* gameInstance = getUIGameInstance(this);
    if(gameInstance != nullptr){
        gameInstance->GetTimerManager().ClearTimer(survivalPollHandle);
        gameInstance->GetTimerManager().ClearTimer(chatFadeHandle);
    }
    unregisterMessageListeners();
    clearNameTags();
    Super::NativeOnDeactivated();
}

void UHUDRootWidget::NativeDestruct(){
    unregisterMessageListeners();
    clearNameTags();
    Super::NativeDestruct();
}

// ---------------------------------------------------------------------------
// The owners' messages (Step 7.5, 8.1)
// ---------------------------------------------------------------------------

void UHUDRootWidget::registerMessageListeners(){
    unregisterMessageListeners();
    UGameInstance* gameInstance = getUIGameInstance(this);
    UGameplayMessageSubsystem* router = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    if(router == nullptr){
        return;
    }
    listenerHandles.Add(router->RegisterListener(T_Stats_HPChanged, this, &UHUDRootWidget::handleHPChanged));
    listenerHandles.Add(router->RegisterListener(T_Stats_StaminaChanged, this, &UHUDRootWidget::handleStaminaChanged));
    listenerHandles.Add(router->RegisterListener(T_Equipment_ArmorEquipped, this, &UHUDRootWidget::handleArmorChanged));
    listenerHandles.Add(router->RegisterListener(T_Equipment_ArmorUnequipped, this, &UHUDRootWidget::handleArmorChanged));
    listenerHandles.Add(router->RegisterListener(T_Interaction_FocusChanged, this, &UHUDRootWidget::handleInteractionFocus));
    listenerHandles.Add(router->RegisterListener(T_Interaction_HoldCancelled, this, &UHUDRootWidget::handleHoldCancelled));
    listenerHandles.Add(router->RegisterListener(T_Session_Chat_Message, this, &UHUDRootWidget::handleChatMessage));
    listenerHandles.Add(router->RegisterListener(T_Session_PlayerJoined, this, &UHUDRootWidget::handlePlayerListChanged));
    listenerHandles.Add(router->RegisterListener(T_Session_PlayerLeft, this, &UHUDRootWidget::handlePlayerListChanged));
}

void UHUDRootWidget::unregisterMessageListeners(){
    for(int32 index = 0; index < listenerHandles.Num(); index++){
        listenerHandles[index].Unregister();
    }
    listenerHandles.Reset();
}

void UHUDRootWidget::handleChatMessage(FGameplayTag channel, const FS_SessionChatMessage& message){
    appendChatLine(message.senderName, message.text);   // display only: the host already cleaned and rate-limited it
}

void UHUDRootWidget::handlePlayerListChanged(FGameplayTag channel, const FS_SessionPlayerMessage& message){
    updateNameTracking();
}

// Stats messages are raised on the owner's machine for the owner's own player only (UAS_CoreVitals::isLocalPlayerTarget).
void UHUDRootWidget::handleHPChanged(FGameplayTag channel, const FS_HPChangedMessage& message){
    feedNumbers(T_UI_HUD_Health, message.newValue, message.maxValue);
}

void UHUDRootWidget::handleStaminaChanged(FGameplayTag channel, const FS_StaminaChangedMessage& message){
    feedNumbers(T_UI_HUD_Stamina, message.newValue, message.maxValue);
}

void UHUDRootWidget::handleArmorChanged(FGameplayTag channel, const FS_ArmorChangedMessage& message){
    const APlayerController* controller = GetOwningPlayer();
    if(controller != nullptr && message.player == controller->PlayerState){
        refreshArmor();
    }
}

// The wear display is the remaining durability of the whole stack over its maximum (Doc R05 "for the HUD's wear display").
void UHUDRootWidget::refreshArmor(){
    const APlayerController* controller = GetOwningPlayer();
    const UEquipmentComponent* equipment = controller != nullptr ? UEquipmentComponent::findFor(controller->PlayerState) : nullptr;
    if(equipment == nullptr){
        feedArmor(false, 1.0f);
        return;
    }
    const TArray<FS_EquippedArmorState>& stack = equipment->getArmorStack();
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    float remaining = 0.0f;
    float maximum = 0.0f;
    for(int32 index = 0; index < stack.Num(); index++){
        const UDA_ItemDefinition* definition = catalog != nullptr ? catalog->getDefinition(stack[index].itemId) : nullptr;
        if(definition != nullptr && definition->hasDurability() && !definition->isUnbreakable()){
            remaining += stack[index].remainingDurability;
            maximum += definition->durabilityMax;
        }
    }
    feedArmor(stack.Num() > 0, maximum > 0.0f ? FMath::Clamp(remaining / maximum, 0.0f, 1.0f) : 1.0f);
}

// B18 raises Interaction.FocusChanged on the owner's machine, and again when only the prompt changed.
// The message names the actors, so the prompt is read from the player's interaction component.
void UHUDRootWidget::handleInteractionFocus(FGameplayTag channel, const FS_InteractionFocusMessage& message){
    const APawn* pawn = Cast<APawn>(message.player);
    if(pawn == nullptr || !pawn->IsLocallyControlled()){
        return;
    }
    const UInteractionComponent* interaction = pawn->FindComponentByClass<UInteractionComponent>();
    if(message.target == nullptr || interaction == nullptr){
        clearPrompt();
        return;
    }
    const FS_InteractionPrompt prompt = interaction->getFocusedPrompt();
    // The UI shows the prompt only when no reason blocks it (B18 3.3).
    if(prompt.verbText.IsNone() || prompt.blockedReason.IsValid()){
        clearPrompt();
        return;
    }
    const ULocalPlayer* localPlayer = GetOwningLocalPlayer();
    const ULocalUIManager* manager = localPlayer != nullptr ? localPlayer->GetSubsystem<ULocalUIManager>() : nullptr;
    const FText verb = manager != nullptr ? manager->resolveText(prompt.verbText) : FText::FromName(prompt.verbText);
    const FText object = prompt.objectName.IsNone() ? FText::GetEmpty() : (manager != nullptr ? manager->resolveText(prompt.objectName) : FText::FromName(prompt.objectName));
    showPrompt(verb, object, prompt.key.GetDisplayName(), prompt.isHold);
}

void UHUDRootWidget::handleHoldCancelled(FGameplayTag channel, const FS_InteractionHoldMessage& message){
    const APawn* pawn = Cast<APawn>(message.player);
    if(pawn == nullptr || !pawn->IsLocallyControlled()){
        return;
    }
    cancelHold(FText::GetEmpty());
}

float UHUDRootWidget::getChatFadeSeconds() const{
    const UDA_UIConfig* config = loadUIConfig();
    return (config != nullptr) ? config->chatBoxFadeSeconds : 6.0f;
}

float UHUDRootWidget::getSurvivalPollSeconds() const{
    const UDA_UIConfig* config = loadUIConfig();
    return (config != nullptr) ? config->survivalPollSeconds : 0.5f;
}

// Hunger and Thirst (Step 7.11). The survival code announces only tier changes, but the two meter rings follow the value
// one point at a time, so the HUD reads the two values on a short timer. A feed is made only when the value or the
// tier changed, so the Blueprint is not called twice a second for nothing.
void UHUDRootWidget::pollSurvival(){
    const APlayerController* controller = GetOwningPlayer();
    const APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
    const USurvivalMeterComponent* meters = playerState != nullptr ? playerState->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
    const USurvivalServices* services = USurvivalServices::get(this);
    if(meters == nullptr || services == nullptr){
        return;
    }

    const E_SurvivalMeterType types[2] = { E_SurvivalMeterType::Hunger, E_SurvivalMeterType::Thirst };
    const FGameplayTag tags[2] = { T_UI_HUD_Hunger.GetTag(), T_UI_HUD_Thirst.GetTag() };
    for(int32 index = 0; index < 2; index++){
        const UDA_SurvivalMeterDefinition* definition = services->findDefinition(types[index]);
        if(definition == nullptr){
            continue;
        }
        const FS_SurvivalMeterState state = meters->getMeterState(types[index]);

        const float* lastValue = lastMeterValue.Find(tags[index]);
        if(lastValue == nullptr || !FMath::IsNearlyEqual(*lastValue, state.currentValue)){
            lastMeterValue.Add(tags[index], state.currentValue);
            feedNumbers(tags[index], state.currentValue, definition->maxValue);
        }
        const int32* lastTier = lastMeterTier.Find(tags[index]);
        if(lastTier == nullptr || *lastTier != state.currentTierIndex){
            lastMeterTier.Add(tags[index], state.currentTierIndex);
            feedTier(tags[index], state.currentTierIndex);
        }
    }
}

// An element warns by one rule: a fraction (health, stamina, armor wear) or, when it has only a tier limit, a tier (hunger, thirst).
// Each feed drives only its own rule, so the other feed cannot switch the warning off again. The survival poll feeds the value
// every time it changes but the tier only when it changes, so without this the hunger and thirst warning went out at the next drop.
static bool warnsByTier(const UDA_HUDElement* definition){
    return definition->warningTier >= 0 && definition->warningFraction <= 0.0f;
}

// ---------------------------------------------------------------------------
// Elements (Step 7.2)
// ---------------------------------------------------------------------------

void UHUDRootWidget::buildElements(){
    if(elementPanel == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] WBP_HUDRoot has no panel named elementPanel"), *getUIRoleName(GetWorld()));
        return;
    }

    UAssetManager& manager = UAssetManager::Get();
    TArray<FPrimaryAssetId> ids;
    manager.GetPrimaryAssetIdList(FPrimaryAssetType("UIHUDElement"), ids);

    TArray<UDA_HUDElement*> sorted;
    for(int32 index = 0; index < ids.Num(); index++){
        UDA_HUDElement* definition = Cast<UDA_HUDElement>(manager.GetPrimaryAssetPath(ids[index]).TryLoad());
        if(definition == nullptr){
            continue;
        }
        int32 insertAt = sorted.Num();
        for(int32 position = 0; position < sorted.Num(); position++){
            if(definition->priority < sorted[position]->priority){
                insertAt = position;
                break;
            }
        }
        sorted.Insert(definition, insertAt);
    }

    for(int32 index = 0; index < sorted.Num(); index++){
        UDA_HUDElement* definition = sorted[index];
        TSubclassOf<UHUDElementWidget> widgetClass = definition->widgetClass.LoadSynchronous();
        if(widgetClass == nullptr){
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] HUD element %s has no widget class"), *getUIRoleName(GetWorld()), *definition->elementTag.ToString());
            continue;
        }
        UHUDElementWidget* element = CreateWidget<UHUDElementWidget>(GetOwningPlayer(), widgetClass);
        if(element == nullptr){
            continue;
        }
        element->elementTag = definition->elementTag;
        elementPanel->AddChild(element);
        elements.Add(definition->elementTag, element);
        definitions.Add(definition->elementTag, definition);
        ruleStateByElement.Add(definition->elementTag, definition->visibilityRule == E_HUDVisibilityRule::WhileActive ? false : true);
        if(definition->visibilityRule == E_HUDVisibilityRule::WhenChanged){
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] HUD element %s uses WhenChanged, which is not implemented (all five launch elements use Always)"), *getUIRoleName(GetWorld()), *definition->elementTag.ToString());
        }
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] HUD built with %d elements"), *getUIRoleName(GetWorld()), elements.Num());
}

UHUDElementWidget* UHUDRootWidget::findElement(const FGameplayTag& elementTag) const{
    const TObjectPtr<UHUDElementWidget>* found = elements.Find(elementTag);
    return (found != nullptr) ? found->Get() : nullptr;
}

void UHUDRootWidget::feedNumbers(const FGameplayTag& elementTag, float current, float maximum){
    UHUDElementWidget* element = findElement(elementTag);
    if(element == nullptr){
        return;
    }
    element->onNumbersChanged(current, maximum);

    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(elementTag);
    if(definition != nullptr && definition->Get()->visibilityRule == E_HUDVisibilityRule::WhenBelowFull){
        ruleStateByElement.Add(elementTag, current < maximum);
    }
    if(definition != nullptr && !warnsByTier(definition->Get())){
        updateWarning(elementTag, definition->Get()->warnsAtFraction(current, maximum));
    }
    refreshElement(elementTag);
}

void UHUDRootWidget::feedTier(const FGameplayTag& elementTag, int32 tier){
    UHUDElementWidget* element = findElement(elementTag);
    if(element == nullptr){
        return;
    }
    element->onTierChanged(tier);

    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(elementTag);
    if(definition != nullptr && warnsByTier(definition->Get())){
        updateWarning(elementTag, definition->Get()->warnsAtTier(tier));
    }
}

void UHUDRootWidget::feedArmor(bool equipped, float wearFraction){
    UHUDElementWidget* element = findElement(T_UI_HUD_ExternalArmor);
    if(element == nullptr){
        return;
    }
    element->onArmorChanged(equipped, wearFraction);

    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(T_UI_HUD_ExternalArmor);
    if(definition != nullptr){
        updateWarning(T_UI_HUD_ExternalArmor, equipped && definition->Get()->warnsAtFraction(wearFraction, 1.0f));
    }
}

// Tells an element only when its warning state changes, so the Blueprint is not called on every message.
void UHUDRootWidget::updateWarning(const FGameplayTag& elementTag, bool warning){
    const bool* known = warningState.Find(elementTag);
    if(known != nullptr && *known == warning){
        return;
    }
    warningState.Add(elementTag, warning);
    UHUDElementWidget* element = findElement(elementTag);
    if(element != nullptr){
        element->onWarningChanged(warning);
    }
}

void UHUDRootWidget::setElementActive(const FGameplayTag& elementTag, bool active){
    ruleStateByElement.Add(elementTag, active);
    refreshElement(elementTag);
}

void UHUDRootWidget::setMeterOff(const FGameplayTag& meterTag, bool isOff){
    if(isOff){
        metersOff.Add(meterTag);
    }else{
        metersOff.Remove(meterTag);
    }
    refreshAll();
}

void UHUDRootWidget::setHiddenBySetting(bool hidden){
    hiddenBySetting = hidden;
    refreshAll();
}

void UHUDRootWidget::setHiddenByContext(bool hidden){
    hiddenByContext = hidden;
    SetVisibility(hidden ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
    trackNames();
}

void UHUDRootWidget::setPromptSuppressed(bool suppressed){
    if(promptSuppressed == suppressed){
        return;
    }
    promptSuppressed = suppressed;
    refreshElement(T_UI_HUD_InteractionPrompt);
}

void UHUDRootWidget::refreshElement(const FGameplayTag& elementTag){
    UHUDElementWidget* element = findElement(elementTag);
    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(elementTag);
    if(element == nullptr || definition == nullptr){
        return;
    }

    bool show = true;
    if(definition->Get()->hiddenByHideHudSetting && hiddenBySetting){
        show = false;
    }
    if(definition->Get()->hideWhenMeterOffTag.IsValid() && metersOff.Contains(definition->Get()->hideWhenMeterOffTag)){
        show = false;
    }
    const bool* ruleState = ruleStateByElement.Find(elementTag);
    if(ruleState != nullptr && !*ruleState){
        show = false;
    }
    // A screen or a scene hides the prompt and the ring without touching any other element (Step 8.1, point 5).
    if(elementTag == T_UI_HUD_InteractionPrompt && promptSuppressed){
        show = false;
    }
    element->SetVisibility(show ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UHUDRootWidget::refreshAll(){
    for(const TPair<FGameplayTag, TObjectPtr<UHUDElementWidget>>& pair : elements){
        refreshElement(pair.Key);
    }
}

// ---------------------------------------------------------------------------
// The interaction prompt (Step 8.1)
// ---------------------------------------------------------------------------

void UHUDRootWidget::showPrompt(const FText& verbText, const FText& objectName, const FText& keyText, bool isHold){
    UHUDElementWidget* element = findElement(T_UI_HUD_InteractionPrompt);
    if(element == nullptr){
        return;
    }
    element->onPromptChanged(verbText, objectName, keyText, isHold);
    setElementActive(T_UI_HUD_InteractionPrompt, true);
}

void UHUDRootWidget::clearPrompt(){
    UHUDElementWidget* element = findElement(T_UI_HUD_InteractionPrompt);
    if(element == nullptr){
        return;
    }
    setElementActive(T_UI_HUD_InteractionPrompt, false);
    element->onPromptCleared();
}

void UHUDRootWidget::startHold(float durationSeconds){
    UHUDElementWidget* element = findElement(T_UI_HUD_InteractionPrompt);
    if(element != nullptr){
        element->onHoldStarted(durationSeconds);
    }
}

void UHUDRootWidget::cancelHold(const FText& reasonText){
    UHUDElementWidget* element = findElement(T_UI_HUD_InteractionPrompt);
    if(element != nullptr){
        element->onHoldCancelled(reasonText);
    }
}

// ---------------------------------------------------------------------------
// The chat box (Step 8.3)
// ---------------------------------------------------------------------------

void UHUDRootWidget::appendChatLine(const FString& senderName, const FString& messageText){
    UHUDElementWidget* element = findElement(T_UI_HUD_ChatBox);
    if(element == nullptr){
        return;
    }
    element->onChatLine(senderName, messageText);
    setElementActive(T_UI_HUD_ChatBox, true);

    UGameInstance* gameInstance = getUIGameInstance(this);
    if(gameInstance != nullptr && !chatEntryOpen){
        gameInstance->GetTimerManager().SetTimer(chatFadeHandle, this, &UHUDRootWidget::hideChatBox, getChatFadeSeconds(), false);
    }
}

void UHUDRootWidget::setChatEntryOpen(bool open){
    if(chatEntryOpen == open){
        return;
    }
    chatEntryOpen = open;
    UGameInstance* gameInstance = getUIGameInstance(this);
    if(gameInstance == nullptr){
        return;
    }

    // Opening the chat entry also shows the box; closing it starts the fade.
    if(open){
        gameInstance->GetTimerManager().ClearTimer(chatFadeHandle);
        setElementActive(T_UI_HUD_ChatBox, true);
    }else{
        gameInstance->GetTimerManager().SetTimer(chatFadeHandle, this, &UHUDRootWidget::hideChatBox, getChatFadeSeconds(), false);
    }
}

void UHUDRootWidget::hideChatBox(){
    if(!chatEntryOpen){
        setElementActive(T_UI_HUD_ChatBox, false);
    }
}

// ---------------------------------------------------------------------------
// Names above other players (Step 8.2). Local presentation, no replication.
// A short repeating timer that exists only while other players exist (Doc02 5).
// ---------------------------------------------------------------------------

void UHUDRootWidget::updateNameTracking(){
    UGameInstance* gameInstance = getUIGameInstance(this);
    UWorld* world = GetWorld();
    if(gameInstance == nullptr || world == nullptr){
        return;
    }

    // Offline there are no names.
    if(world->GetNetMode() == NM_Standalone){
        gameInstance->GetTimerManager().ClearTimer(nameTrackerHandle);
        clearNameTags();
        return;
    }

    if(!gameInstance->GetTimerManager().IsTimerActive(nameTrackerHandle)){
        const UDA_UIConfig* config = loadUIConfig();
        const float interval = (config != nullptr) ? config->nameTrackerIntervalSeconds : 0.1f;
        gameInstance->GetTimerManager().SetTimer(nameTrackerHandle, this, &UHUDRootWidget::trackNames, interval, true);
    }
    trackNames();
}

void UHUDRootWidget::trackNames(){
    UWorld* world = GetWorld();
    APlayerController* controller = GetOwningPlayer();
    AGameStateBase* gameState = (world != nullptr) ? world->GetGameState() : nullptr;
    UGameInstance* gameInstance = getUIGameInstance(this);
    if(world == nullptr || controller == nullptr || gameState == nullptr || gameInstance == nullptr){
        return;
    }

    const UDA_UIConfig* config = loadUIConfig();
    if(config == nullptr){
        return;
    }
    TSubclassOf<UPlayerNameTagWidget> tagClass = config->nameTagClass.LoadSynchronous();
    if(tagClass == nullptr){
        return;
    }

    const FVector cameraLocation = (controller->PlayerCameraManager != nullptr) ? controller->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;

    TSet<int32> seen;
    for(int32 index = 0; index < gameState->PlayerArray.Num(); index++){
        APlayerState* playerState = gameState->PlayerArray[index];
        if(playerState == nullptr || playerState == controller->PlayerState){
            continue;
        }
        const int32 playerId = playerState->GetPlayerId();
        seen.Add(playerId);

        TObjectPtr<UPlayerNameTagWidget>* found = nameTags.Find(playerId);
        UPlayerNameTagWidget* tag = (found != nullptr) ? found->Get() : nullptr;
        if(tag == nullptr){
            tag = CreateWidget<UPlayerNameTagWidget>(controller, tagClass);
            if(tag == nullptr){
                continue;
            }
            tag->AddToPlayerScreen(0);
            tag->SetAlignmentInViewport(FVector2D(0.5, 1.0));
            tag->SetVisibility(ESlateVisibility::Collapsed);
            nameTags.Add(playerId, tag);
        }

        // The platform name written at join, shown as received. OWNER WIRING (Doc B20): when two names are
        // identical, add the short identity suffix B20 describes before calling onNameChanged.
        const FString playerName = playerState->GetPlayerName();
        const FString* shown = shownNames.Find(playerId);
        if(shown == nullptr || *shown != playerName){
            tag->onNameChanged(playerName);
            shownNames.Add(playerId, playerName);
        }

        APawn* pawn = playerState->GetPawn();
        bool visible = false;
        if(pawn != nullptr && !hiddenByContext){
            const FVector anchor = pawn->GetActorLocation() + FVector(0.0f, 0.0f, config->nameTagHeightCentimeters);
            if(FVector::Dist(cameraLocation, anchor) <= config->nameVisibleDistanceCentimeters){
                FVector2D screenPosition;
                // False when the point is behind the camera.
                if(UGameplayStatics::ProjectWorldToScreen(controller, anchor, screenPosition, false)){
                    tag->SetPositionInViewport(screenPosition, true);
                    visible = true;
                }
            }
        }
        tag->SetVisibility(visible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    // Remove the tags of players that left.
    TArray<int32> toRemove;
    for(const TPair<int32, TObjectPtr<UPlayerNameTagWidget>>& pair : nameTags){
        if(!seen.Contains(pair.Key)){
            toRemove.Add(pair.Key);
        }
    }
    for(int32 index = 0; index < toRemove.Num(); index++){
        UPlayerNameTagWidget* tag = nameTags[toRemove[index]];
        if(tag != nullptr){
            tag->RemoveFromParent();
        }
        nameTags.Remove(toRemove[index]);
        shownNames.Remove(toRemove[index]);
    }

    // The timer is cleared when no other player remains.
    if(seen.Num() == 0){
        gameInstance->GetTimerManager().ClearTimer(nameTrackerHandle);
    }
}

void UHUDRootWidget::clearNameTags(){
    UGameInstance* gameInstance = getUIGameInstance(this);
    if(gameInstance != nullptr){
        gameInstance->GetTimerManager().ClearTimer(nameTrackerHandle);
    }
    for(const TPair<int32, TObjectPtr<UPlayerNameTagWidget>>& pair : nameTags){
        if(pair.Value != nullptr){
            pair.Value->RemoveFromParent();
        }
    }
    nameTags.Reset();
    shownNames.Reset();
}

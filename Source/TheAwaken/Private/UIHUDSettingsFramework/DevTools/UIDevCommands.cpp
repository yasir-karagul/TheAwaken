#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "UIHUDSettingsFramework/HUDRootWidget.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"

// Every command here is Local (Doc B22 3.2): it reads, draws, or changes only this machine's presentation.
// Each writes one line to LogAwakenUI with its result. None writes a save.

static ULocalUIManager* getLocalManager(UWorld* world){
    if(world == nullptr){
        return nullptr;
    }
    ULocalPlayer* localPlayer = world->GetFirstLocalPlayerFromController();
    if(localPlayer == nullptr){
        return nullptr;
    }
    return localPlayer->GetSubsystem<ULocalUIManager>();
}

static void runOpenScreen(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.OpenScreen <tag>: no manager or no tag"), *getUIRoleName(world));
        return;
    }
    FGameplayTag tag = FGameplayTag::RequestGameplayTag(FName(*args[0]), false);
    FGameplayTag refusal;
    const bool opened = manager->openScreen(tag, FGuid(), refusal);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.OpenScreen %s -> %d, refusal %s"), *getUIRoleName(world), *args[0], opened ? 1 : 0, *refusal.ToString());
}

static void runCloseScreen(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.CloseScreen <tag>: no manager or no tag"), *getUIRoleName(world));
        return;
    }
    manager->closeScreen(FGameplayTag::RequestGameplayTag(FName(*args[0]), false));
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.CloseScreen %s -> %d screens open"), *getUIRoleName(world), *args[0], manager->getOpenScreenCount());
}

static void runCloseAll(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.CloseAll: no manager"), *getUIRoleName(world));
        return;
    }
    manager->closeAllScreensForScene();
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.CloseAll -> %d screens open"), *getUIRoleName(world), manager->getOpenScreenCount());
}

// Sets the matching owner-state flag and clears the others, so each owner-set mode can be tested before its
// owner exists. Screen and Menu modes come from an open screen (use Awaken.UI.OpenScreen).
static void runMode(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Mode <Gameplay|Build|Dialogue|Scene|Loading>: no manager or no mode"), *getUIRoleName(world));
        return;
    }
    manager->setSceneActive(args[0] == TEXT("Scene"));
    manager->setLoadingActive(args[0] == TEXT("Loading"));
    manager->setDialogueActive(args[0] == TEXT("Dialogue"));
    manager->setBuildToolActive(args[0] == TEXT("Build"));
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Mode %s -> mode %d"), *getUIRoleName(world), *args[0], static_cast<int32>(manager->getInputMode()));
}

// Healthy, Downed, Restrained, Arriving, Dead: calls setIncapacitated and opens or closes the matching overlay.
static void runLife(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Life <Healthy|Downed|Restrained|Arriving|Dead>: no manager or no state"), *getUIRoleName(world));
        return;
    }

    manager->closeScreen(T_UI_Screen_DownedOverlay);
    manager->closeScreen(T_UI_Screen_RestrainedPrompt);
    manager->closeScreen(T_UI_Screen_DeathScreen);

    const FString& state = args[0];
    FGameplayTag refusal;
    if(state == TEXT("Healthy")){
        manager->setIncapacitated(false);
    }else if(state == TEXT("Downed")){
        manager->setIncapacitated(true);
        manager->openScreen(T_UI_Screen_DownedOverlay, FGuid(), refusal);
    }else if(state == TEXT("Restrained")){
        manager->setIncapacitated(true);
        manager->openScreen(T_UI_Screen_RestrainedPrompt, FGuid(), refusal);
    }else if(state == TEXT("Arriving")){
        manager->setIncapacitated(true);
    }else if(state == TEXT("Dead")){
        manager->setIncapacitated(true);
        manager->openScreen(T_UI_Screen_DeathScreen, FGuid(), refusal);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Life: unknown state %s"), *getUIRoleName(world), *state);
        return;
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Life %s -> %d screens open"), *getUIRoleName(world), *state, manager->getOpenScreenCount());
}

// health 70 100, stamina 20 100, hunger 38 2 (value, tier), thirst 62, armor 1 0.5
static void runFeed(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    UHUDRootWidget* hud = (manager != nullptr) ? manager->getHudRoot() : nullptr;
    if(hud == nullptr || args.Num() < 2){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Feed <element> <a> [b]: no HUD or no value (the HUD appears on ReadyForGameplay, or use Awaken.UI.ShowHud)"), *getUIRoleName(world));
        return;
    }
    const FString& element = args[0];
    const float first = FCString::Atof(*args[1]);
    const float second = (args.Num() > 2) ? FCString::Atof(*args[2]) : 100.0f;

    if(element == TEXT("health")){
        hud->feedNumbers(T_UI_HUD_Health, first, second);
    }else if(element == TEXT("stamina")){
        hud->feedNumbers(T_UI_HUD_Stamina, first, second);
    }else if(element == TEXT("hunger")){
        hud->feedNumbers(T_UI_HUD_Hunger, first, 100.0f);
        hud->feedTier(T_UI_HUD_Hunger, (args.Num() > 2) ? FMath::RoundToInt(second) : 0);
    }else if(element == TEXT("thirst")){
        hud->feedNumbers(T_UI_HUD_Thirst, first, 100.0f);
        hud->feedTier(T_UI_HUD_Thirst, (args.Num() > 2) ? FMath::RoundToInt(second) : 0);
    }else if(element == TEXT("armor")){
        hud->feedArmor(first > 0.5f, second);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Feed: unknown element %s"), *getUIRoleName(world), *element);
        return;
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Feed %s %f %f"), *getUIRoleName(world), *element, first, second);
}

// A dev helper beside the table of Step 14.2: shows the HUD without a game flow, so Awaken.UI.Feed can be tried.
static void runShowHud(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr){
        return;
    }
    manager->showHud();
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.ShowHud -> HUD %d"), *getUIRoleName(world), manager->getHudRoot() != nullptr ? 1 : 0);
}

static bool parseNoticeKind(const FString& text, E_UINoticeKind& outKind){
    if(text == TEXT("SaveFailed")){ outKind = E_UINoticeKind::SaveFailed; return true; }
    if(text == TEXT("Refusal")){ outKind = E_UINoticeKind::Refusal; return true; }
    if(text == TEXT("WorldOlderThanCharacter")){ outKind = E_UINoticeKind::WorldOlderThanCharacter; return true; }
    if(text == TEXT("ItemDidNotFit")){ outKind = E_UINoticeKind::ItemDidNotFit; return true; }
    if(text == TEXT("Unlocked")){ outKind = E_UINoticeKind::Unlocked; return true; }
    if(text == TEXT("SaveSucceeded")){ outKind = E_UINoticeKind::SaveSucceeded; return true; }
    return false;
}

static void runNotice(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    E_UINoticeKind kind = E_UINoticeKind::Refusal;
    if(manager == nullptr || args.Num() < 1 || !parseNoticeKind(args[0], kind)){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Notice <SaveFailed|Refusal|WorldOlderThanCharacter|ItemDidNotFit|Unlocked|SaveSucceeded> [count]"), *getUIRoleName(world));
        return;
    }
    FS_UINoticeRequest request;
    request.kind = kind;
    request.textKey = FName(*(TEXT("UI.Notice.") + args[0]));
    request.count = (args.Num() > 1) ? FMath::Max(1, FCString::Atoi(*args[1])) : 1;
    manager->queueNotice(request);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Notice %s x%d queued"), *getUIRoleName(world), *args[0], request.count);
}

static void runRefusal(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Refusal <reasonTag>: no manager or no tag"), *getUIRoleName(world));
        return;
    }
    manager->showRefusal(FGameplayTag::RequestGameplayTag(FName(*args[0]), false));
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Refusal %s"), *getUIRoleName(world), *args[0]);
}

static void runPrompt(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    UHUDRootWidget* hud = (manager != nullptr) ? manager->getHudRoot() : nullptr;
    if(hud == nullptr || args.Num() < 1){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Prompt <on|off>: no HUD or no argument"), *getUIRoleName(world));
        return;
    }
    if(args[0] == TEXT("on")){
        // Test text only: the verb and the object are keys; the key text is the bound key of the dev machine.
        hud->showPrompt(manager->resolveText(FName("UI.Test.PromptVerb")), manager->resolveText(FName("UI.Test.PromptObject")), FText::FromString(TEXT("E")), true);
        hud->startHold(2.0f);
    }else{
        hud->cancelHold(FText());
        hud->clearPrompt();
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Prompt %s"), *getUIRoleName(world), *args[0]);
}

static void runSettingsChanged(const TArray<FString>& args, UWorld* world){
    UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Settings: the Game User Settings Class is not AwakenGameUserSettings"), *getUIRoleName(world));
        return;
    }
    settings->broadcastChanged();
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Settings: Settings.Changed raised"), *getUIRoleName(world));
}

// The situation most likely to break (Step 14.2): the stack bookkeeping, the incapacitation close rule,
// the notice queue limit, and a layout that is destroyed and created again. It must finish with no
// screens open, no incapacitated flag left and no crash.
static void runBreak(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    APlayerController* controller = (world != nullptr) ? world->GetFirstPlayerController() : nullptr;
    if(manager == nullptr || controller == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.Break: no manager or no controller"), *getUIRoleName(world));
        return;
    }

    FGameplayTag refusal;
    manager->openTabletPage(E_TabletPage::Settings);
    manager->openScreen(T_UI_Screen_Bag, FGuid(), refusal);
    manager->openScreen(T_UI_Screen_ChatEntry, FGuid(), refusal);
    manager->setIncapacitated(true);

    const E_UINoticeKind kinds[] = {
        E_UINoticeKind::SaveSucceeded, E_UINoticeKind::Unlocked, E_UINoticeKind::ItemDidNotFit,
        E_UINoticeKind::Refusal, E_UINoticeKind::SaveFailed, E_UINoticeKind::WorldOlderThanCharacter,
        E_UINoticeKind::Unlocked, E_UINoticeKind::ItemDidNotFit, E_UINoticeKind::SaveSucceeded };
    for(int32 index = 0; index < 9; index++){
        FS_UINoticeRequest request;
        request.kind = kinds[index];
        request.textKey = FName(*FString::Printf(TEXT("UI.Notice.Break%d"), index));
        manager->queueNotice(request);
    }

    manager->setSceneActive(true);
    const int32 screensDuringScene = manager->getOpenScreenCount();
    manager->setSceneActive(false);

    // The layout is destroyed and created again (a level change does the same).
    manager->attachToController(controller);
    manager->setIncapacitated(false);

    const bool clean = (screensDuringScene == 0) && (manager->getOpenScreenCount() == 0);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Break %s: screens during the scene %d, screens now %d, mode %d, notices waiting %d"),
        *getUIRoleName(world), clean ? TEXT("PASSED") : TEXT("FAILED"), screensDuringScene, manager->getOpenScreenCount(),
        static_cast<int32>(manager->getInputMode()), manager->getWaitingNoticeKinds().Num());
}

static FAutoConsoleCommandWithWorldAndArgs openScreenCommand(
    TEXT("Awaken.UI.OpenScreen"),
    TEXT("Opens a screen by tag. Example: Awaken.UI.OpenScreen UI.Screen.Tablet (opens on the page last shown; the B, M and Esc keys choose the page)"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runOpenScreen));

static FAutoConsoleCommandWithWorldAndArgs closeScreenCommand(
    TEXT("Awaken.UI.CloseScreen"),
    TEXT("Closes a screen by tag."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runCloseScreen));

static FAutoConsoleCommandWithWorldAndArgs closeAllCommand(
    TEXT("Awaken.UI.CloseAll"),
    TEXT("Closes every Screen and Menu entry."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runCloseAll));

static FAutoConsoleCommandWithWorldAndArgs modeCommand(
    TEXT("Awaken.UI.Mode"),
    TEXT("Sets a test input mode: Gameplay, Build, Dialogue, Scene, Loading."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runMode));

static FAutoConsoleCommandWithWorldAndArgs lifeCommand(
    TEXT("Awaken.UI.Life"),
    TEXT("Sets a test life state: Healthy, Downed, Restrained, Arriving, Dead."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runLife));

static FAutoConsoleCommandWithWorldAndArgs feedCommand(
    TEXT("Awaken.UI.Feed"),
    TEXT("Feeds a HUD element: health 70 100, stamina 20 100, hunger 38 2 (value, then tier), thirst 62, armor 1 0.5."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runFeed));

static FAutoConsoleCommandWithWorldAndArgs showHudCommand(
    TEXT("Awaken.UI.ShowHud"),
    TEXT("Shows the HUD root without the game flow (dev helper)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runShowHud));

static FAutoConsoleCommandWithWorldAndArgs noticeCommand(
    TEXT("Awaken.UI.Notice"),
    TEXT("Queues a notice of a kind: SaveFailed, Refusal, WorldOlderThanCharacter, ItemDidNotFit, Unlocked, SaveSucceeded [count]."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runNotice));

static FAutoConsoleCommandWithWorldAndArgs refusalCommand(
    TEXT("Awaken.UI.Refusal"),
    TEXT("Shows a refusal line for a reason tag."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runRefusal));

static FAutoConsoleCommandWithWorldAndArgs promptCommand(
    TEXT("Awaken.UI.Prompt"),
    TEXT("Shows (on) or clears (off) a test interaction prompt with a hold ring."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runPrompt));

static FAutoConsoleCommandWithWorldAndArgs settingsChangedCommand(
    TEXT("Awaken.UI.Settings"),
    TEXT("Raises Settings.Changed."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runSettingsChanged));

static FAutoConsoleCommandWithWorldAndArgs breakCommand(
    TEXT("Awaken.UI.Break"),
    TEXT("Stress sequence: open screens, go Downed, flood notices, run a scene, rebuild the layout. Logs PASSED or FAILED."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runBreak));

#endif

#include "UIHUDSettingsFramework/NewGameSetupWidget.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "SaveFramework/SaveSlotStore.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "Components/EditableText.h"
#include "Components/Widget.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"

namespace{
    constexpr int32 modeCoop = 1;   // mode 0 is Offline: every other index starts offline
    constexpr int32 difficultyCount = 4;   // E_Difficulty: Normal, Hard, Survival, Peaceful
    constexpr int32 visibilityCount = 3;   // E_SessionVisibility: Open, Locked, Hidden

    // GUIDE CHOICE, PROPOSED: the text keys of the three rows. NOT ADDED to ST_UI yet (Step 12.2.4).
    const TArray<FName>& modeKeys(){
        static const TArray<FName> keys = {TEXT("UI.NewGame.Mode.Offline"), TEXT("UI.NewGame.Mode.Coop")};
        return keys;
    }
    const TArray<FName>& difficultyKeys(){   // the keys of the slot screen's difficulty labels
        static const TArray<FName> keys = {TEXT("Difficulty.Normal"), TEXT("Difficulty.Hard"), TEXT("Difficulty.Survival"), TEXT("Difficulty.Peaceful")};
        return keys;
    }
    const TArray<FName>& visibilityKeys(){
        static const TArray<FName> keys = {TEXT("UI.NewGame.Visibility.Open"), TEXT("UI.NewGame.Visibility.Locked"), TEXT("UI.NewGame.Visibility.Hidden")};
        return keys;
    }

    ULocalUIManager* newGameManager(const UUserWidget* widget){
        ULocalPlayer* localPlayer = widget->GetOwningLocalPlayer();
        return (localPlayer != nullptr) ? localPlayer->GetSubsystem<ULocalUIManager>() : nullptr;
    }

    TArray<FText> resolveAll(const UUserWidget* widget, const TArray<FName>& keys){
        ULocalUIManager* manager = newGameManager(widget);
        TArray<FText> texts;
        for(const FName& key : keys){
            // Same fallback as ResolveKey in the Blueprints: a missing manager shows [key].
            texts.Add((manager != nullptr) ? manager->resolveText(key) : FText::FromString(FString::Printf(TEXT("[%s]"), *key.ToString())));
        }
        return texts;
    }
}

TArray<FText> UNewGameSetupWidget::getModeLabels() const{
    return resolveAll(this, modeKeys());
}

TArray<FText> UNewGameSetupWidget::getDifficultyLabels() const{
    return resolveAll(this, difficultyKeys());
}

TArray<FText> UNewGameSetupWidget::getVisibilityLabels() const{
    return resolveAll(this, visibilityKeys());
}

void UNewGameSetupWidget::applyChoices(int32 modeIndex, int32 difficultyIndex){
    // SelfHitTestInvisible is the default of a panel; Collapsed removes it from the layout.
    if(VB_Coop != nullptr){
        VB_Coop->SetVisibility(modeIndex == modeCoop ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }
    if(VB_Peaceful != nullptr){
        const bool peaceful = difficultyIndex == static_cast<int32>(E_Difficulty::Peaceful);
        VB_Peaceful->SetVisibility(peaceful ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }
}

FString UNewGameSetupWidget::findFreeSlotName(const TArray<FString>& takenNames){
    for(int32 number = 1; number < 1000; ++number){
        const FString candidate = FString::Printf(TEXT("Slot %d"), number);
        if(!takenNames.Contains(candidate)){   // FString equality ignores case
            return candidate;
        }
    }
    return FString();
}

bool UNewGameSetupWidget::startFromSetup(int32 modeIndex, int32 difficultyIndex, int32 visibilityIndex, bool hunger, bool thirst, bool tiredness, bool illness){
    if(waitingForServer){
        return false;   // a createServer is already running
    }
    UGameInstance* gameInstance = getUIGameInstance(this);
    UGameFlowSubsystem* gameFlow = (gameInstance != nullptr) ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
    if(gameFlow == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] New game setup: no GameFlowSubsystem"), *getUIRoleName(GetWorld()));
        return false;
    }

    FS_NewGameSettings settings;
    settings.difficulty = static_cast<E_Difficulty>(FMath::Clamp(difficultyIndex, 0, difficultyCount - 1));
    if(settings.difficulty == E_Difficulty::Peaceful){
        // The four meters only count for Peaceful; every other difficulty keeps the neutral defaults (all on).
        settings.peacefulOptions.hunger = hunger;
        settings.peacefulOptions.thirst = thirst;
        settings.peacefulOptions.tiredness = tiredness;
        settings.peacefulOptions.illness = illness;
    }

    // D-131: the slot is chosen here, at Start. The main menu opens this screen without the slot screen, so a name left over from an
    // earlier screen (empty, or a slot that has files) must not be used. A folder with no readable save still counts as taken
    // (listSlotNames lists it), so an unreadable slot is never reused. Co-op reads the same name later, when the host starts the world.
    TArray<FString> takenNames;
    FSaveSlotStore::listSlotNames(takenNames);
    const FString slotName = findFreeSlotName(takenNames);
    if(slotName.IsEmpty()){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] New game setup: no free slot name (Slot 1 to Slot 999 are all taken)"), *getUIRoleName(GetWorld()));
        return false;
    }
    gameFlow->selectSaveSlot(slotName);

    if(modeIndex != modeCoop){
        const FS_GameFlowResult result = gameFlow->startNewGame(gameFlow->getSelectedSlotName(), settings);
        if(!result.success){
            showFailure(result.failReasonTag);
        }
        return result.success;
    }

    USessionSubsystem* session = gameInstance->GetSubsystem<USessionSubsystem>();
    if(session == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] New game setup: no SessionSubsystem"), *getUIRoleName(GetWorld()));
        return false;
    }

    // The world starts later, from the lobby (SessionSubsystem::startServer needs these choices).
    gameFlow->setPendingNewGameSettings(settings);

    FS_SessionSettings requested;
    requested.visibility = static_cast<E_SessionVisibility>(FMath::Clamp(visibilityIndex, 0, visibilityCount - 1));
    // maxPlayers is not set: createServer takes it from UAwakenSessionSettings (designer: fixed at 8).

    const FString password = (Et_Password != nullptr) ? Et_Password->GetText().ToString() : FString();

    session->onServerCreated.AddUniqueDynamic(this, &UNewGameSetupWidget::onServerCreated);
    waitingForServer = true;
    // clearSavedPassword = false: UNVERIFIED that this is the right value for a new world; check against Doc B20 Step 8.
    const FS_SessionResult result = session->createServer(requested, password, false);
    if(Et_Password != nullptr){
        Et_Password->SetText(FText::GetEmpty());   // createServer has hashed it already; do not keep it in the widget
    }
    if(!result.success){
        stopWaitingForServer();
        showFailure(result.failReasonTag);
        return false;
    }
    return true;
}

void UNewGameSetupWidget::onServerCreated(FS_SessionResult result){
    if(!waitingForServer){
        return;
    }
    stopWaitingForServer();
    if(!result.success){
        showFailure(result.failReasonTag);
        return;
    }
    ULocalUIManager* manager = newGameManager(this);
    if(manager == nullptr){
        return;
    }
    FGameplayTag refusal;
    if(!manager->openScreen(T_UI_Screen_ServerLobby, FGuid(), refusal)){
        showFailure(refusal);
    }
}

void UNewGameSetupWidget::stopWaitingForServer(){
    waitingForServer = false;
    UGameInstance* gameInstance = getUIGameInstance(this);
    USessionSubsystem* session = (gameInstance != nullptr) ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
    if(session != nullptr){
        session->onServerCreated.RemoveDynamic(this, &UNewGameSetupWidget::onServerCreated);
    }
}

void UNewGameSetupWidget::showFailure(const FGameplayTag& reasonTag) const{
    ULocalUIManager* manager = newGameManager(this);
    if(manager != nullptr && reasonTag.IsValid()){
        manager->showRefusal(reasonTag);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] New game setup refused: %s"), *getUIRoleName(GetWorld()), *reasonTag.ToString());
    }
}

void UNewGameSetupWidget::NativeDestruct(){
    stopWaitingForServer();
    Super::NativeDestruct();
}
// Game Flow Framework (Doc B06): dev commands. Compiled only when the build is not Shipping (Doc B22 3.1).
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "GameFlowSaveSlotFramework/GameFlowRestoreOrder.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/00Enums/E_DifficultyFramework.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "TimeFramework/TimeSubsystem.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"

// Named so that a unity build never merges these helpers with another file's anonymous namespace (integration fix, see INTEGRATION_CHANGES_Mohamed.md).
namespace GameFlowDevCommands{
namespace{

    UGameFlowSubsystem* findGameFlow(UWorld* world){
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
    }

    void logResult(const TCHAR* command, const FS_GameFlowResult& result){
        if(result.success){
            UE_LOG(LogAwakenGameFlow, Log, TEXT("%s: accepted."), command);
        }else{
            UE_LOG(LogAwakenGameFlow, Warning, TEXT("%s: refused: %s"), command, *result.failReasonTag.ToString());
        }
    }

    bool parseDifficulty(const FString& text, E_Difficulty& parsedDifficulty){
        const UEnum* enumType = StaticEnum<E_Difficulty>();
        // NumEnums() counts the hidden _MAX entry, so stop one short.
        for(int32 index = 0; index < enumType->NumEnums() - 1; index++){
            if(enumType->GetNameStringByIndex(index).Equals(text, ESearchCase::IgnoreCase)){
                parsedDifficulty = static_cast<E_Difficulty>(enumType->GetValueByIndex(index));
                return true;
            }
        }
        return false;
    }

    // ---- Awaken.Save.RoundTrip: what is compared before and after (B22 3.4) ----
    struct FRoundTripSummary{
        bool hasPawn = false;
        FVector location = FVector::ZeroVector;
        E_Difficulty difficulty = E_Difficulty::Normal;
        int64 daysPassed = 0;
    };

    FRoundTripSummary roundTripBefore;
    FGameplayMessageListenerHandle roundTripSavedHandle;
    FGameplayMessageListenerHandle roundTripReadyHandle;

    FRoundTripSummary captureSummary(UWorld* world){
        FRoundTripSummary summary;
        const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
        const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
        if(pawn != nullptr){
            summary.hasPawn = true;
            summary.location = pawn->GetActorLocation();
        }
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        if(const UDifficultySubsystem* difficulty = gameInstance != nullptr ? gameInstance->GetSubsystem<UDifficultySubsystem>() : nullptr){
            summary.difficulty = difficulty->getDifficulty();
        }
        if(const UTimeSubsystem* time = UTimeSubsystem::get(world)){
            summary.daysPassed = time->getDaysPassed();
        }
        return summary;
    }

    void compareSummaries(const FRoundTripSummary& before, const FRoundTripSummary& after){
        // The restored pawn is placed a few centimetres above the ground (spotClearance), so the position is compared with a tolerance.
        const bool sameLocation = before.hasPawn && after.hasPawn && FVector::Dist(before.location, after.location) < 15.0;
        const bool sameDifficulty = before.difficulty == after.difficulty;
        const bool sameDay = before.daysPassed == after.daysPassed;
        UE_LOG(LogAwakenGameFlow, Log, TEXT("RoundTrip: position %s, difficulty %s, day %s -> %s"),
            sameLocation ? TEXT("PASS") : TEXT("FAIL"), sameDifficulty ? TEXT("PASS") : TEXT("FAIL"), sameDay ? TEXT("PASS") : TEXT("FAIL"),
            sameLocation && sameDifficulty && sameDay ? TEXT("PASS") : TEXT("FAIL"));
        UE_LOG(LogAwakenGameFlow, Log, TEXT("RoundTrip: the bag is compared by hand (manual test 4): carry one item, run RoundTrip, check it is still there."));
    }

    void collectKeys(const AActor* actor, TSet<FName>& keys){
        if(actor == nullptr){
            return;
        }
        TInlineComponentArray<UActorComponent*> components;
        actor->GetComponents(components);
        for(UActorComponent* component : components){
            if(component != nullptr && component->Implements<UBPI_SaveParticipant>()){
                keys.Add(IBPI_SaveParticipant::Execute_getSaveKey(component));
            }
        }
    }

    // Awaken.GameFlow.StartNew <slot> [Normal|Hard|Survival|Peaceful]
    FAutoConsoleCommandWithWorldAndArgs startNewCommand(
        TEXT("Awaken.GameFlow.StartNew"),
        TEXT("Awaken.GameFlow.StartNew <slot> [Normal|Hard|Survival|Peaceful]: the New Game button."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.StartNew <slot> [difficulty]"));
                return;
            }
            FS_NewGameSettings settings;   // Normal, all four meters on
            if(args.Num() >= 2 && !parseDifficulty(args[1], settings.difficulty)){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Unknown difficulty '%s'."), *args[1]);
                return;
            }
            logResult(TEXT("StartNew"), gameFlow->startNewGame(args[0], settings));
        }));

    // Awaken.GameFlow.Continue <slot>
    FAutoConsoleCommandWithWorldAndArgs continueCommand(
        TEXT("Awaken.GameFlow.Continue"),
        TEXT("Awaken.GameFlow.Continue <slot>: the Continue button."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.Continue <slot>"));
                return;
            }
            logResult(TEXT("Continue"), gameFlow->continueGame(args[0]));
        }));

    // Awaken.GameFlow.ContinueAsNewCharacter <slot>: the host's choice for a refused Character file (D7)
    FAutoConsoleCommandWithWorldAndArgs continueAsNewCharacterCommand(
        TEXT("Awaken.GameFlow.ContinueAsNewCharacter"),
        TEXT("Awaken.GameFlow.ContinueAsNewCharacter <slot>: continue, and start a player whose Character file was refused as a new character."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.ContinueAsNewCharacter <slot>"));
                return;
            }
            gameFlow->chooseNewCharacterForRefusedFile();
            logResult(TEXT("ContinueAsNewCharacter"), gameFlow->continueGame(args[0]));
        }));

    // Awaken.GameFlow.Reload: stands in for Doc B02's single-player death (TODO_B02)
    FAutoConsoleCommandWithWorldAndArgs reloadCommand(
        TEXT("Awaken.GameFlow.Reload"),
        TEXT("Awaken.GameFlow.Reload: what Doc B02 calls on a single-player death."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(UGameFlowSubsystem* gameFlow = findGameFlow(world)){
                logResult(TEXT("Reload"), gameFlow->requestReloadCurrentSlot());
            }
        }));

    // Awaken.GameFlow.DeleteSlot <slot>: no confirmation here. The real widget asks first (3.1).
    FAutoConsoleCommandWithWorldAndArgs deleteSlotCommand(
        TEXT("Awaken.GameFlow.DeleteSlot"),
        TEXT("Awaken.GameFlow.DeleteSlot <slot>: deletes the slot at once (dev only: the real widget confirms first)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.DeleteSlot <slot>"));
                return;
            }
            logResult(TEXT("DeleteSlot"), gameFlow->deleteSlot(args[0]));
        }));

    // Awaken.GameFlow.ToMenu: the pause menu's Quit to Main Menu. No save, no warning (3.9).
    FAutoConsoleCommandWithWorldAndArgs toMenuCommand(
        TEXT("Awaken.GameFlow.ToMenu"),
        TEXT("Awaken.GameFlow.ToMenu: quit to the Main Menu without saving."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(UGameFlowSubsystem* gameFlow = findGameFlow(world)){
                logResult(TEXT("ToMenu"), gameFlow->returnToMainMenu());
            }
        }));

    // Awaken.GameFlow.FailStep <number|off>: break the next restore on purpose
    FAutoConsoleCommandWithWorldAndArgs failStepCommand(
        TEXT("Awaken.GameFlow.FailStep"),
        TEXT("Awaken.GameFlow.FailStep <number|off>: the next restore fails at that step (\"6\" a World step, \"P5c\" a player step)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.FailStep <number|off>"));
                return;
            }
            gameFlow->setDevFailStep(args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase) ? FString() : args[0]);
        }));

    // Awaken.Save.WriteNow (B22 3.4 name): stands in for the hold-to-save at a Save Point (B01 is not built). TODO_B22: move to B22's dev subsystem.
    FAutoConsoleCommandWithWorldAndArgs writeNowCommand(
        TEXT("Awaken.Save.WriteNow"),
        TEXT("Awaken.Save.WriteNow: requestSaveSession for the first local player (stands in for a Save Point)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
            USaveSubsystem* save = gameInstance != nullptr ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
            const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
            APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
            if(save == nullptr || playerState == nullptr){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("WriteNow: no Save subsystem or no player."));
                return;
            }
            const FS_SaveResult result = save->requestSaveSession(playerState);
            UE_LOG(LogAwakenGameFlow, Log, TEXT("WriteNow: %s %s"), result.success ? TEXT("accepted") : TEXT("refused:"), *result.failReasonTag.ToString());
        }));

    // Awaken.Save.RoundTrip (B22 3.4 name, B06 co-owner): write, reload, compare. TODO_B22: move to B22's dev subsystem.
    FAutoConsoleCommandWithWorldAndArgs roundTripCommand(
        TEXT("Awaken.Save.RoundTrip"),
        TEXT("Awaken.Save.RoundTrip: write now, reload the slot, and compare day, difficulty and position."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
            USaveSubsystem* save = gameInstance != nullptr ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            UGameplayMessageSubsystem* messages = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
            const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
            APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
            if(save == nullptr || gameFlow == nullptr || messages == nullptr || playerState == nullptr){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("RoundTrip: needs the game level with a player."));
                return;
            }
            roundTripBefore = captureSummary(world);
            roundTripSavedHandle.Unregister();
            roundTripReadyHandle.Unregister();

            // 1. wait for the write to finish, 2. reload, 3. when the game is ready again, compare.
            roundTripSavedHandle = messages->RegisterListener<FS_SaveMessage>(T_Save_Completed,
                TFunction<void(FGameplayTag, const FS_SaveMessage&)>([gameInstance, gameFlow, messages](FGameplayTag, const FS_SaveMessage&){
                    roundTripSavedHandle.Unregister();
                    roundTripReadyHandle = messages->RegisterListener<FS_GameFlowEmptyMessage>(T_GameFlow_ReadyForGameplay,
                        TFunction<void(FGameplayTag, const FS_GameFlowEmptyMessage&)>([gameInstance](FGameplayTag, const FS_GameFlowEmptyMessage&){
                            roundTripReadyHandle.Unregister();
                            compareSummaries(roundTripBefore, captureSummary(gameInstance->GetWorld()));
                        }));
                    logResult(TEXT("RoundTrip reload"), gameFlow->requestReloadCurrentSlot());
                }));
            const FS_SaveResult written = save->requestSaveSession(playerState);
            if(!written.success){
                roundTripSavedHandle.Unregister();
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("RoundTrip: the write was refused: %s"), *written.failReasonTag.ToString());
            }
        }));

    // Awaken.GameFlow.CheckParticipants: does a participant exist for every key the restore order expects? (Step 1, item 4)
    FAutoConsoleCommandWithWorldAndArgs checkParticipantsCommand(
        TEXT("Awaken.GameFlow.CheckParticipants"),
        TEXT("Awaken.GameFlow.CheckParticipants: lists every save key the restore order expects and whether a participant exists for it."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(world == nullptr){
                return;
            }
            TSet<FName> worldKeys;
            collectKeys(world->GetGameState(), worldKeys);
            for(const FS_GameFlowRestoreStep& step : FGameFlowRestoreOrder::world()){
                if(step.saveKey.IsNone()){
                    continue;
                }
                // Container contents are saved by the inventory registry, a world subsystem, not by a component on the GameState.
                const bool isRegistryKey = step.saveKey == FName(TEXT("Inventory.World"));
                const bool exists = isRegistryKey ? world->GetSubsystem<UInventoryRegistrySubsystem>() != nullptr : worldKeys.Contains(step.saveKey);
                if(exists){
                    UE_LOG(LogAwakenGameFlow, Log, TEXT("World key %s: OK"), *step.saveKey.ToString());
                }else{
                    UE_LOG(LogAwakenGameFlow, Error, TEXT("World key %s: MISSING. Step %s (%s) would restore nothing."), *step.saveKey.ToString(), *step.number, *step.label);
                }
            }

            const APlayerController* controller = world->GetFirstPlayerController();
            const APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
            if(playerState == nullptr){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("No player yet: the Character keys were not checked."));
                return;
            }
            TSet<FName> playerKeys;
            collectKeys(playerState, playerKeys);
            TArray<FName> expected;
            expected.Add(FName(TEXT("Position.Character")));   // UGameFlowPositionSaveParticipant (Step 11)
            for(const FS_GameFlowRestoreStep& step : FGameFlowRestoreOrder::player()){
                if(!step.saveKey.IsNone()){
                    expected.Add(step.saveKey);
                }
            }
            for(const FName& key : expected){
                if(playerKeys.Contains(key)){
                    UE_LOG(LogAwakenGameFlow, Log, TEXT("Character key %s: OK"), *key.ToString());
                }else if(key == FName(TEXT("Inventory.Character"))){
                    UE_LOG(LogAwakenGameFlow, Error, TEXT("Character key %s: MISSING. The PlayerState has no UPlayerInventoryComponent (Step 1, item 4): step P5c would restore nothing and still log done."), *key.ToString());
                }else{
                    UE_LOG(LogAwakenGameFlow, Error, TEXT("Character key %s: MISSING."), *key.ToString());
                }
            }
        }));

    // Awaken.GameFlow.CheckLoadOrder
    FAutoConsoleCommandWithWorldAndArgs checkLoadOrderCommand(
        TEXT("Awaken.GameFlow.CheckLoadOrder"),
        TEXT("Awaken.GameFlow.CheckLoadOrder: checks the last load against B22's \"B06 Load order\": the world first, then each character, then the cover."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr){
                return;
            }
            FString problem;
            if(FGameFlowRestoreOrder::isLoadTraceInOrder(gameFlow->getLoadTrace(), problem)){
                UE_LOG(LogAwakenGameFlow, Log, TEXT("CheckLoadOrder: PASS (%d events)."), gameFlow->getLoadTrace().Num());
            }else{
                UE_LOG(LogAwakenGameFlow, Error, TEXT("CheckLoadOrder: FAIL: %s"), *problem);
            }
        }));

    // Awaken.GameFlow.Trace
    FAutoConsoleCommandWithWorldAndArgs traceCommand(
        TEXT("Awaken.GameFlow.Trace"),
        TEXT("Awaken.GameFlow.Trace: prints the ordered events of the last load."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(const UGameFlowSubsystem* gameFlow = findGameFlow(world)){
                for(int32 index = 0; index < gameFlow->getLoadTrace().Num(); index++){
                    UE_LOG(LogAwakenGameFlow, Log, TEXT("  %02d  %s"), index, *gameFlow->getLoadTrace()[index]);
                }
            }
        }));

    // Awaken.GameFlow.Dump
    FAutoConsoleCommandWithWorldAndArgs dumpCommand(
        TEXT("Awaken.GameFlow.Dump"),
        TEXT("Awaken.GameFlow.Dump: the state, the slots, what Save has loaded, and the last load's timings."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            USaveSubsystem* save = gameInstance != nullptr ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
            if(gameFlow == nullptr || save == nullptr){
                return;
            }
            const FS_ActiveSlotInfo active = gameFlow->getActiveSlot();
            const FS_GameFlowTimings& timings = gameFlow->getLastTimings();
            UE_LOG(LogAwakenGameFlow, Log, TEXT("State=%s  Selected='%s'  Active='%s' (isNewGame=%d)"),
                *UEnum::GetValueAsString(gameFlow->getState()), *gameFlow->getSelectedSlotName(), *active.slotName, active.isNewGame ? 1 : 0);
            UE_LOG(LogAwakenGameFlow, Log, TEXT("Save: slot='%s'  worldID=%s  counter=%d  usedBackup=%d"),
                *save->getActiveSlotName(), *save->getActiveWorldID().ToString(), save->getWorldSaveCounter(), save->didLastLoadUseBackup() ? 1 : 0);
            UE_LOG(LogAwakenGameFlow, Log, TEXT("Last load: read %.1f ms, level open %.1f ms, world restore %.1f ms, player restore %.1f ms, total %.1f ms"),
                timings.loadSlotMs, timings.levelOpenMs, timings.worldRestoreMs, timings.playerRestoreMs, timings.totalMs);
        }));
}
}

#endif

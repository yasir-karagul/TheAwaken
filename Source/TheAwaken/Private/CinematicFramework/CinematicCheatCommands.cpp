// Non-shipping dev commands (Doc B22: Awaken.Scene.*).
// They register straight with the console, like TimeCheatCommands.cpp. When B22 exists, move the registration there and keep the dev* functions.
// Delete this file to remove them.
#include "CinematicFramework/CinematicSubsystem.h"

#if !UE_BUILD_SHIPPING

#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "CinematicFramework/03Interfaces/BPI_OpeningSceneState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"

FS_CinematicResult UCinematicSubsystem::devPlayScene(const FGameplayTag& sceneTag, APlayerState* player, const FGameplayTag& sourceTag){
    return playScene(sceneTag, player, sourceTag);
}

FString UCinematicSubsystem::devDescribe(const APlayerState* player) const{
    const bool done = player != nullptr && player->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass()) && IBPI_OpeningSceneState::Execute_getOpeningSceneDone(player);
    const bool waiting = pending.Contains(TWeakObjectPtr<APlayerState>(const_cast<APlayerState*>(player)));
    return FString::Printf(TEXT("[%s] inScene=%d openingSceneDone=%d localScenePlaying=%d requestWaiting=%d"), *roleName(), isPlayerInScene(player) ? 1 : 0, done ? 1 : 0, localActive ? 1 : 0, waiting ? 1 : 0);
}

// Named so that a unity build never merges these helpers with another file's anonymous namespace (integration fix, see INTEGRATION_CHANGES_Mohamed.md).
namespace CinematicCheatCommands{
namespace{
    UCinematicSubsystem* cinematicOf(UWorld* world){
        return world != nullptr ? world->GetSubsystem<UCinematicSubsystem>() : nullptr;
    }

    // Doc B22 3.2: a Host command typed on a client is refused with a log line. The cheat manager of B22 3.3 will forward it instead.
    bool refusedOnClient(const UWorld* world, const TCHAR* command){
        if(world != nullptr && world->GetNetMode() == NM_Client){
            UE_LOG(LogAwakenCinematic, Warning, TEXT("%s is a host command: refused on a client"), command);
            return true;
        }
        return false;
    }

    // player=<name or number>. A number is the position in the player list. No argument means the host's own player.
    APlayerState* playerFromArgs(UWorld* world, const TArray<FString>& args){
        FString value;
        for(const FString& arg : args){
            if(arg.StartsWith(TEXT("player="), ESearchCase::IgnoreCase)){
                value = arg.Mid(7);
            }
        }
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        if(gameState == nullptr){
            return nullptr;
        }
        if(value.IsEmpty()){
            const APlayerController* local = world->GetFirstPlayerController();
            return local != nullptr ? local->PlayerState.Get() : nullptr;
        }
        if(value.IsNumeric()){
            const int32 index = FCString::Atoi(*value);
            return gameState->PlayerArray.IsValidIndex(index) ? gameState->PlayerArray[index].Get() : nullptr;
        }
        for(APlayerState* candidate : gameState->PlayerArray){
            if(candidate != nullptr && candidate->GetPlayerName().Equals(value, ESearchCase::IgnoreCase)){
                return candidate;
            }
        }
        return nullptr;
    }

    // The arguments that are not player=..., in order.
    TArray<FString> scenePlainArgs(const TArray<FString>& args){
        TArray<FString> plain;
        for(const FString& arg : args){
            if(!arg.StartsWith(TEXT("player="), ESearchCase::IgnoreCase)){
                plain.Add(arg);
            }
        }
        return plain;
    }

    FAutoConsoleCommandWithWorldAndArgs cmdPlay(TEXT("Awaken.Scene.Play"), TEXT("Awaken.Scene.Play <sceneTag> [player=<name or number>] [start]. Host only. 'start' uses the source Cinematic.Source.Start, which sets OpeningSceneDone."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Scene.Play"))){
                return;
            }
            UCinematicSubsystem* cinematic = cinematicOf(world);
            const TArray<FString> plain = scenePlainArgs(args);
            if(cinematic == nullptr || plain.Num() < 1){
                UE_LOG(LogAwakenCinematic, Warning, TEXT("Usage: Awaken.Scene.Play <sceneTag> [player=<name or number>] [start]"));
                return;
            }
            const FGameplayTag sceneTag = UGameplayTagsManager::Get().RequestGameplayTag(FName(*plain[0]), false);
            const bool asStart = plain.Num() > 1 && plain[1].Equals(TEXT("start"), ESearchCase::IgnoreCase);
            APlayerState* player = playerFromArgs(world, args);
            if(!sceneTag.IsValid() || player == nullptr){
                UE_LOG(LogAwakenCinematic, Warning, TEXT("Awaken.Scene.Play: the tag does not exist or the player was not found"));
                return;
            }
            const FGameplayTag source = asStart ? T_Cinematic_Source_Start.GetTag() : T_Cinematic_Source_Volume.GetTag();
            const FS_CinematicResult result = cinematic->devPlayScene(sceneTag, player, source);
            UE_LOG(LogAwakenCinematic, Log, TEXT("Awaken.Scene.Play: %s %s"), result.success ? TEXT("started") : TEXT("refused"), *result.failReason.ToString());
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdStop(TEXT("Awaken.Scene.Stop"), TEXT("Awaken.Scene.Stop [player=<name or number>]. Host only. Ends the player's scene as the host."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Scene.Stop"))){
                return;
            }
            UCinematicSubsystem* cinematic = cinematicOf(world);
            APlayerState* player = playerFromArgs(world, args);
            if(cinematic == nullptr || player == nullptr){
                UE_LOG(LogAwakenCinematic, Warning, TEXT("Awaken.Scene.Stop: the player was not found"));
                return;
            }
            const bool wasInScene = cinematic->isPlayerInScene(player);
            cinematic->stopScene(player);
            UE_LOG(LogAwakenCinematic, Log, TEXT("Awaken.Scene.Stop: %s"), wasInScene ? TEXT("the scene was stopped") : TEXT("nothing to stop, the player is not in a scene"));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdStatus(TEXT("Awaken.Scene.Status"), TEXT("Awaken.Scene.Status [player=<name or number>]. Local. Prints the record, the opening-scene flag, the waiting request and the local playback state."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UCinematicSubsystem* cinematic = cinematicOf(world);
            const APlayerState* player = playerFromArgs(world, args);
            if(cinematic != nullptr){
                UE_LOG(LogAwakenCinematic, Log, TEXT("%s"), *cinematic->devDescribe(player));
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdResetOpening(TEXT("Awaken.Scene.ResetOpening"), TEXT("Awaken.Scene.ResetOpening [player=<name or number>]. Host only. Sets OpeningSceneDone back to false, as a new character does."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Scene.ResetOpening"))){
                return;
            }
            APlayerState* player = playerFromArgs(world, args);
            if(player == nullptr || !player->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass())){
                UE_LOG(LogAwakenCinematic, Warning, TEXT("Awaken.Scene.ResetOpening: the player was not found or has no opening-scene flag"));
                return;
            }
            IBPI_OpeningSceneState::Execute_setOpeningSceneDone(player, false);
            UE_LOG(LogAwakenCinematic, Log, TEXT("Awaken.Scene.ResetOpening: OpeningSceneDone is false for %s"), *player->GetPlayerName());
        }));
}
}

#endif

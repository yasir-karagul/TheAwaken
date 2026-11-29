// Doc B02 guide CP10.1: the Awaken.Death.Force and Awaken.Checkpoint.* dev commands (Doc B22 3.2, 3.4).
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "CheckpointRespawnFramework/BFL_CheckpointValidation.h"
#include "CheckpointRespawnFramework/CheckpointActor.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DA_CheckpointList.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "CheckpointRespawnFramework/DownedComponent.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/UCheckpointSettings.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

namespace CheckpointDevCommands{
namespace{
    bool isPlayerArgument(const FString& argument){
        return argument.Len() > 1 && argument.StartsWith(TEXT("p"), ESearchCase::CaseSensitive) && argument.Mid(1).IsNumeric();
    }

    APlayerState* resolvePlayer(UWorld* world, const TArray<FString>& arguments){
        if(world == nullptr || !UBFL_Inventory::isServerWorld(world)){
            CHECKPOINT_LOG(Warning, world, "Host command: refused on a client");
            return nullptr;
        }
        int32 playerIndex = 0;
        for(const FString& argument : arguments){
            if(isPlayerArgument(argument)){
                playerIndex = FCString::Atoi(*argument.Mid(1));
            }
        }
        const AGameStateBase* gameState = world->GetGameState();
        if(gameState == nullptr || !gameState->PlayerArray.IsValidIndex(playerIndex)){
            CHECKPOINT_LOG(Warning, world, "No player %d", playerIndex);
            return nullptr;
        }
        return gameState->PlayerArray[playerIndex];
    }

    TArray<FString> plainArguments(const TArray<FString>& arguments){
        TArray<FString> plain;
        for(const FString& argument : arguments){
            if(!isPlayerArgument(argument)){
                plain.Add(argument);
            }
        }
        return plain;
    }

    void cmdForceDeath(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(player == nullptr || checkpoints == nullptr || plain.Num() == 0){
            CHECKPOINT_LOG(Warning, world, "Usage: Awaken.Death.Force enemy|friendly|dungeon [dungeonId] [pN]");
            return;
        }
        const FString kind = plain[0].ToLower();
        if(kind == TEXT("dungeon")){
            const FName dungeonId = plain.Num() > 1 ? FName(*plain[1]) : NAME_None;
            checkpoints->forceRespawn(player, E_CheckpointType::Enemy, dungeonId);
        }else{
            checkpoints->forceRespawn(player, kind == TEXT("enemy") ? E_CheckpointType::Enemy : E_CheckpointType::Friendly, NAME_None);
        }
        CHECKPOINT_LOG(Log, world, "Death.Force %s started for %s", *kind, *GetNameSafe(player));
    }

    void cmdDown(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UDownedComponent* downed = player != nullptr ? UDownedComponent::findOn(player->GetPawn()) : nullptr;
        if(downed != nullptr){
            downed->enterDownedState(nullptr, FGameplayTag());
        }
    }

    void cmdRevive(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UDownedComponent* downed = player != nullptr ? UDownedComponent::findOn(player->GetPawn()) : nullptr;
        // A dev revive needs a reviver that is not the player: the world settings actor stands in.
        if(downed != nullptr && !downed->reviveFromDowned(world->GetWorldSettings())){
            CHECKPOINT_LOG(Warning, world, "Revive refused (not Downed, or the bleed-out ended)");
        }
    }

    void cmdEscape(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
        if(life != nullptr && life->getLifeState() == E_PlayerLifeState::Restrained){
            life->setLifeState(E_PlayerLifeState::Healthy);
        }
    }

    void cmdList(const TArray<FString>& arguments, UWorld* world){
        const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(world);
        const UDeathBagSubsystem* bags = UDeathBagSubsystem::get(world);
        if(checkpoints == nullptr || resolvePlayer(world, arguments) == nullptr){
            return;
        }
        for(const FS_CheckpointRecord& record : checkpoints->getRecords()){
            CHECKPOINT_LOG(Log, world, "   %s %s %s zone %s%s order %d %s", *record.checkpointId.ToString(), *UEnum::GetValueAsString(record.checkpointType),
                record.dungeonId.IsNone() ? TEXT("main world") : *record.dungeonId.ToString(), *record.zoneId.ToString(),
                record.isGameStartCheckpoint ? TEXT(" GAME START") : TEXT(""), record.placementOrder,
                checkpoints->findCheckpointActor(record.checkpointId) != nullptr ? TEXT("loaded") : TEXT("unloaded"));
        }
        if(bags != nullptr){
            for(const TPair<FGuid, FS_BagInfo>& bag : bags->getBags()){
                CHECKPOINT_LOG(Log, world, "   bag %s of %s at %s", *bag.Key.ToString(), *bag.Value.ownerCharacterId.ToString(), *bag.Value.location.ToCompactString());
            }
        }
    }

    void cmdValidate(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> errors;
        CHECKPOINT_LOG(Log, world, "Checkpoint data check: %d error(s)", UBFL_CheckpointValidation::validateWorld(world, errors));
    }

#if WITH_EDITOR
    void cmdBuildList(const TArray<FString>& arguments){
        UWorld* world = GEditor != nullptr ? GEditor->GetEditorWorldContext().World() : nullptr;
        if(world == nullptr){
            return;
        }
        const FString mapName = world->GetOutermost()->GetName();
        for(const TSoftObjectPtr<UDA_CheckpointList>& pointer : UCheckpointSettings::get()->checkpointLists){
            UDA_CheckpointList* list = pointer.LoadSynchronous();
            if(list == nullptr || list->map.ToSoftObjectPath().GetLongPackageName() != mapName){
                continue;
            }
            list->records.Reset();
            for(TActorIterator<ACheckpointActor> iterator(world); iterator; ++iterator){
                list->records.Add(iterator->makeRecord());
            }
            list->MarkPackageDirty();   // save the asset to keep it
            UE_LOG(LogAwakenCheckpoint, Log, TEXT("BuildList: %d checkpoint(s) written into %s. Save the asset."), list->records.Num(), *list->GetName());
            return;
        }
        UE_LOG(LogAwakenCheckpoint, Warning, TEXT("BuildList: no DA_CheckpointList for %s in Project Settings -> Awaken Checkpoint"), *mapName);
    }
    FAutoConsoleCommand buildListCommand(TEXT("Awaken.Checkpoint.BuildList"), TEXT("Editor: fill the open map's DA_CheckpointList from its placed checkpoints"), FConsoleCommandWithArgsDelegate::CreateStatic(&cmdBuildList));
#endif

    FAutoConsoleCommandWithWorldAndArgs forceCommand(TEXT("Awaken.Death.Force"), TEXT("enemy|friendly|dungeon [dungeonId] [pN]: a respawn of that kind without a real death"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdForceDeath));
    FAutoConsoleCommandWithWorldAndArgs downCommand(TEXT("Awaken.Checkpoint.Down"), TEXT("[pN]: put the player Downed"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdDown));
    FAutoConsoleCommandWithWorldAndArgs reviveCommand(TEXT("Awaken.Checkpoint.Revive"), TEXT("[pN]: revive a Downed player"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdRevive));
    FAutoConsoleCommandWithWorldAndArgs escapeCommand(TEXT("Awaken.Checkpoint.Escape"), TEXT("[pN]: free a Restrained player"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdEscape));
    FAutoConsoleCommandWithWorldAndArgs listCommand(TEXT("Awaken.Checkpoint.List"), TEXT("every checkpoint record and every bag"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdList));
    FAutoConsoleCommandWithWorldAndArgs validateCommand(TEXT("Awaken.Checkpoint.Validate"), TEXT("the Checkpoint data checks"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdValidate));
}
}

#endif

// K62, Doc B22 guide phase 3 (command core) and 7.3 (Awaken.Net.Emulate). Non-shipping only: a Shipping build has none of these names.
#include "DevToolsTestingFramework/AwakenDevCommands.h"

#if !UE_BUILD_SHIPPING

#include "DevToolsTestingFramework/AwakenDevSubsystem.h"
#include "DevToolsTestingFramework/02Tags/T_DevToolsTestingFramework.h"
#include "GameFrameworkClassTable/AwakenPlayerController.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogAwakenDev, Log, All);

namespace AwakenDevCommandsPrivate{
    struct FS_DevCommandRecord{
        E_DevCommandScope scope = E_DevCommandScope::Local;
        FString help;
        FAwakenDevCommands::FDevCommandBody body;
    };
    TMap<FString, FS_DevCommandRecord>& records(){
        static TMap<FString, FS_DevCommandRecord> table;
        return table;
    }
    APlayerController* findLocalController(UWorld* world){
        if(world == nullptr){
            return nullptr;
        }
        for(FConstPlayerControllerIterator iterator = world->GetPlayerControllerIterator(); iterator; ++iterator){
            APlayerController* controller = iterator->Get();
            if(controller != nullptr && controller->IsLocalController()){
                return controller;
            }
        }
        return nullptr;
    }
}

using namespace AwakenDevCommandsPrivate;

void FAwakenDevCommands::registerCommand(const TCHAR* name, E_DevCommandScope scope, const TCHAR* help, FDevCommandBody body){
    FS_DevCommandRecord record;
    record.scope = scope;
    record.help = help;
    record.body = MoveTemp(body);
    records().Add(name, MoveTemp(record));
    const FString commandName(name);
    IConsoleManager::Get().RegisterConsoleCommand(name, help,
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([commandName](const TArray<FString>& arguments, UWorld* world){
            FAwakenDevCommands::dispatch(commandName, arguments, world);
        }), ECVF_Cheat);
}

bool FAwakenDevCommands::findScope(const FString& name, E_DevCommandScope& outScope){
    const FS_DevCommandRecord* record = records().Find(name);
    if(record == nullptr){
        return false;
    }
    outScope = record->scope;
    return true;
}

FString FAwakenDevCommands::refuse(const FString& name, const FGameplayTag& reason, const FString& detail){
    const FString line = FString::Printf(TEXT("%s refused: %s (%s)"), *name, *reason.ToString(), *detail);
    UE_LOG(LogAwakenDev, Warning, TEXT("%s"), *line);
    return line;
}

bool FAwakenDevCommands::isSenderAllowed(const APlayerController* sender){
    // B22 3.4 (question 101): only the host's own player, and only in a build that has dev tools (this file is non-shipping).
    return sender != nullptr && sender->IsLocalController() && sender->GetNetMode() != NM_Client;
}

void FAwakenDevCommands::dispatch(const FString& name, const TArray<FString>& arguments, UWorld* world){
    const FS_DevCommandRecord* record = records().Find(name);
    if(record == nullptr || world == nullptr){
        return;
    }
    APlayerController* local = findLocalController(world);
    if(record->scope == E_DevCommandScope::Local){
        FS_DevCommandContext context;
        context.world = world;
        context.sender = local;
        context.arguments = arguments;
        record->body(context);   // this machine only
        return;
    }
    if(world->GetNetMode() == NM_Client){
        // On a client a Host command is one reliable call to the host. The host refuses it (only its own player may run it), so the
        // client prints its own local line (B22 guide 3.4: the way back to the client is not specified).
        AAwakenPlayerController* controller = Cast<AAwakenPlayerController>(local);
        if(controller == nullptr){
            refuse(name, T_Dev_FailReason_NotAuthority, TEXT("no local player controller to forward through"));
            return;
        }
        controller->serverRunDevCommand(name, arguments);
        UE_LOG(LogAwakenDev, Log, TEXT("%s forwarded to the host; the host runs Host commands only for its own player (see the host log)"), *name);
        return;
    }
    runChecked(name, arguments, world, local);   // offline, or typed on the host
}

void FAwakenDevCommands::receiveFromClient(APlayerController* sender, const FString& name, const TArray<FString>& arguments){
    if(sender == nullptr){
        return;
    }
    E_DevCommandScope scope = E_DevCommandScope::Local;
    if(!findScope(name, scope)){
        refuse(name, T_Dev_FailReason_UnknownCommand, TEXT("not a registered dev command"));
        return;
    }
    if(scope == E_DevCommandScope::Local){
        refuse(name, T_Dev_FailReason_BadArgument, TEXT("a Local command is never sent to the host"));
        return;
    }
    runChecked(name, arguments, sender->GetWorld(), sender);
}

void FAwakenDevCommands::runChecked(const FString& name, const TArray<FString>& arguments, UWorld* world, APlayerController* sender){
    const FS_DevCommandRecord* record = records().Find(name);
    if(record == nullptr){
        return;
    }
    // Step 3, the check: offline and on the host the sender is the local player; a forwarded call comes from a remote one.
    if(!isSenderAllowed(sender)){
        const APlayerState* player = sender != nullptr ? sender->PlayerState : nullptr;
        refuse(name, T_Dev_FailReason_NotAuthority, FString::Printf(TEXT("sent by %s, not the host's own player"), player != nullptr ? *player->GetPlayerName() : TEXT("nobody")));
        return;
    }
    FS_DevCommandContext context;
    context.world = world;
    context.sender = sender;
    // B22 3.5: HostWithTarget reads an optional player=<name or number>; no argument = the sender.
    for(const FString& argument : arguments){
        if(record->scope == E_DevCommandScope::HostWithTarget && argument.StartsWith(TEXT("player="), ESearchCase::IgnoreCase)){
            const FString wanted = argument.Mid(7);
            const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
            if(gameState != nullptr){
                for(int32 index = 0; index < gameState->PlayerArray.Num(); index++){
                    APlayerState* player = gameState->PlayerArray[index];
                    if(player != nullptr && (player->GetPlayerName().Equals(wanted, ESearchCase::IgnoreCase) || (wanted.IsNumeric() && FCString::Atoi(*wanted) == index))){
                        context.target = player->GetPlayerController();
                        break;
                    }
                }
            }
            if(context.target == nullptr){
                refuse(name, T_Dev_FailReason_UnknownPlayer, wanted);
                return;
            }
        }else{
            context.arguments.Add(argument);
        }
    }
    if(record->scope == E_DevCommandScope::HostWithTarget && context.target == nullptr){
        context.target = sender;
    }
    record->body(context);
}

// ---------------------------------------------------------------- the commands of this step

namespace AwakenDevCommandsPrivate{
    // B22 guide 3.8: the smoke test of the router, one Host command that only writes a line.
    FAwakenDevCommandRegistration devPing(TEXT("Awaken.Dev.Ping"), E_DevCommandScope::Host,
        TEXT("Awaken.Dev.Ping. Host. Writes one line on the host. On a client it is forwarded and refused (B22 3.4)."),
        [](const FS_DevCommandContext& context){
            UE_LOG(LogAwakenDev, Log, TEXT("Awaken.Dev.Ping: pong on the host, sent by %s"), context.sender != nullptr && context.sender->PlayerState != nullptr ? *context.sender->PlayerState->GetPlayerName() : TEXT("?"));
        });

    // B22 guide 7.3, K62: network emulation on THIS machine only (scope Local).
    FAwakenDevCommandRegistration netEmulate(TEXT("Awaken.Net.Emulate"), E_DevCommandScope::Local,
        TEXT("Awaken.Net.Emulate <Off | Good | Typical | Bad | lag=ms variance=ms loss=% order=% dup=%>. Local: this machine only. Rows come from DT_DevNetProfiles."),
        [](const FS_DevCommandContext& context){
            const UAwakenDevSettings* settings = UAwakenDevSettings::get();
            const UDataTable* table = settings != nullptr ? settings->netProfiles.LoadSynchronous() : nullptr;
            FName profileName;
            FS_DevNetProfile values;
            FString problem;
            if(!UAwakenDevSubsystem::parseNetArguments(context.arguments, table, profileName, values, problem)){
                FAwakenDevCommands::refuse(TEXT("Awaken.Net.Emulate"), T_Dev_FailReason_BadArgument, problem);
                return;
            }
            UAwakenDevSubsystem* dev = UAwakenDevSubsystem::get(context.world);
            if(dev == nullptr || !dev->applyNetProfile(context.world, profileName, values)){
                FAwakenDevCommands::refuse(TEXT("Awaken.Net.Emulate"), T_Dev_FailReason_NotAuthority, TEXT("this build has no packet simulation (DO_ENABLE_NET_TEST)"));
            }
        });
}

#endif

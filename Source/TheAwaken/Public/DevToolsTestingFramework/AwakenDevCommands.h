// K62 (PROBLEMS_AND_ACTIONS row 35), Doc B22 guide phase 3: the dev command core. Non-shipping only.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class APlayerController;
class UWorld;

// B22 3.3: where a command runs. The dev menu (phase 8) reads it too.
enum class E_DevCommandScope : uint8{
    Local,            // reads, drawing, Language.Set, Net.Emulate: this machine only, never sent
    Host,             // changes the world: runs on the host (offline: here)
    HostWithTarget    // as Host, with an optional player=<name or number>; no argument = the sender
};

// What a command's body receives. On the host `sender` is the player who typed it (offline and on the host: the local player).
struct FS_DevCommandContext{
    UWorld* world = nullptr;
    APlayerController* sender = nullptr;
    APlayerController* target = nullptr;   // HostWithTarget only
    TArray<FString> arguments;             // without the player= argument
};

#if !UE_BUILD_SHIPPING

// B22 3.2: every command is registered once, at module start, as an engine console command named Awaken.<Domain>.<Verb>. The
// console command receives the world of the console that typed it, then the router follows the five steps of 3.3:
// type, route (Local here; Host here offline and on the host, else one reliable call to the host), check, run, report.
class THEAWAKEN_API FAwakenDevCommands{
public:
    using FDevCommandBody = TFunction<void(const FS_DevCommandContext& context)>;

    // Registers the console command and the record. Static objects of FAwakenDevCommandRegistration call it at module load.
    static void registerCommand(const TCHAR* name, E_DevCommandScope scope, const TCHAR* help, FDevCommandBody body);
    // Typed in `world`'s console (or run by a scenario through the same path, B22 8.2).
    static void dispatch(const FString& name, const TArray<FString>& arguments, UWorld* world);
    // The host side of a forwarded command (AAwakenPlayerController::serverRunDevCommand).
    static void receiveFromClient(APlayerController* sender, const FString& name, const TArray<FString>& arguments);

    static bool findScope(const FString& name, E_DevCommandScope& outScope);
    // The refusal line of B22 3.6 (and the host log line of a refused forwarded command). Returns the line (tests read it).
    static FString refuse(const FString& name, const FGameplayTag& reason, const FString& detail);

    // Tests: host check of 3.4 without a network. True when this sender may run a Host command on this world.
    static bool isSenderAllowed(const APlayerController* sender);

private:
    static void runChecked(const FString& name, const TArray<FString>& arguments, UWorld* world, APlayerController* sender);
};

// One static object per command, so registration happens once at module load (B22 3.2).
struct THEAWAKEN_API FAwakenDevCommandRegistration{
    FAwakenDevCommandRegistration(const TCHAR* name, E_DevCommandScope scope, const TCHAR* help, FAwakenDevCommands::FDevCommandBody body){
        FAwakenDevCommands::registerCommand(name, scope, help, MoveTemp(body));
    }
};

#endif
